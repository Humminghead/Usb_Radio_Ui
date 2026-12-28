#include "Usb/HidDevice.h"
#include "Receiver/Properties.h"
#include "Usb/Report.h"

#include <QMetaObject>
#include <QtMath>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <optional>
#include <qdebug.h>
#include <thread>
#include <vector>
#include <bit>

// valid, pilot, freq, rssi, snr
static std::tuple<bool, bool, double, uint8_t, uint8_t>
ExtractTelemetry(const Usb::Hid::HostReport *report) {
    auto telemertry =
        std::bit_cast<Usb::Hid::DeviceTelemetryReport>(report->Data);
    return {telemertry.IsValid(),                          //
            telemertry.IsPilot(),                          //
            static_cast<double>(telemertry.Freq) / 100.00, //
            telemertry.Rssi,                               //
            telemertry.Snr};
}

namespace Usb::Hid {

// handle is only mutated while m_reader is not running
struct DeviceConnection {
    libusb_context *context{nullptr};
    libusb_device_handle *handle{nullptr};
    int iface{-1};
    int vid{-1};
    int pid{-1};
    uint8_t outEp{0};
    uint8_t inEp{0};
};

template <class T> class ReportStorage {
  public:
    using value_type = T;

    template <typename... Args> auto EmplaceBack(Args &&...args) {
        std::lock_guard<std::mutex> g(m_Mutex);
        return m_Queue.emplace_back(std::forward<Args>(args)...);
    }

    template <typename Tp> auto TryFront() -> std::optional<Tp> {
        std::lock_guard<std::mutex> g(m_Mutex);
        if (m_Queue.empty()) {
            return std::nullopt;
        }
        return m_Queue.front();
    }

    auto SwapFront(T &e) {
        std::lock_guard<std::mutex> g(m_Mutex);
        if (m_Queue.empty())
            return;
        std::swap(m_Queue.front(), e);
    }

    auto CopyFront() -> std::optional<T> {
        std::lock_guard<std::mutex> g(m_Mutex);

        if (m_Queue.empty())
            return std::nullopt;

        return m_Queue.front();
    }

    [[nodiscard]] auto PopFtont() {
        std::lock_guard<std::mutex> g(m_Mutex);
        m_Queue.pop_front();
    }

    auto Clear() {
        std::lock_guard<std::mutex> g(m_Mutex);
        return m_Queue.clear();
    }

    auto Count() const {
        std::lock_guard<std::mutex> g(m_Mutex);
        return m_Queue.size();
    }

  private:
    mutable std::mutex m_Mutex{};
    std::deque<T> m_Queue{};
};

struct Device::DataImpl {
    DeviceConnection m_usb{};
    std::atomic<bool> m_running{false};
    std::thread m_reader;    
    QString m_error;
    uint8_t m_seqId{1};
    ReportStorage<HostReport> m_reports{};
    std::size_t m_consecutiveSendErrors{0};    
};

Device::Device(int vid, int pid, QObject *parent)
    : QObject(parent), m_data{new Device::DataImpl, [](auto *p) { delete p; }} {
    m_data->m_usb.vid = vid;
    m_data->m_usb.pid = pid;
    libusb_init(&m_data->m_usb.context);
}

Device::~Device() {
    m_data->m_running = false;

    if (m_data->m_reader.joinable())
        m_data->m_reader.join();

    close();

    if (m_data->m_usb.context)
        libusb_exit(m_data->m_usb.context);
}

bool Device::Connected() const {
    return m_data->m_usb.handle != nullptr;
}

QString Device::getLastError() const {
    return m_data->m_error;
}

void Device::setPid(int pid){
    m_data->m_usb.pid = pid;
}

void Device::setVid(int vid){
    m_data->m_usb.vid = vid;
}

auto Device::getPid() -> int{
    return m_data->m_usb.pid;
}

auto Device::getVid() -> int {
    return m_data->m_usb.vid;
}

void Device::Fail(const QString &msg) {
    if (m_data->m_error == msg)
        return;
    m_data->m_error = msg;
    emit lastErrorChanged();
}

void Device::FailAsync(const QString &msg) {
    QMetaObject::invokeMethod(this, [this, msg] { Fail(msg); }, Qt::QueuedConnection);
}

bool Device::open() {
    if (m_data->m_usb.handle) {
        Fail("Device already open");
        return false;
    }

    m_data->m_usb.handle = libusb_open_device_with_vid_pid(m_data->m_usb.context, m_data->m_usb.vid, m_data->m_usb.pid);

    if (!m_data->m_usb.handle) {
        Fail("Device not found");
        return false;
    }

    // Locate HID interface (class 0x03) and its interrupt endpoints
    libusb_config_descriptor *cfg = nullptr;
    libusb_get_active_config_descriptor(libusb_get_device(m_data->m_usb.handle), &cfg);
    m_data->m_usb.iface = -1;
    m_data->m_usb.outEp = m_data->m_usb.inEp = 0;
    if (cfg) {
        for (int i = 0; i < cfg->bNumInterfaces && m_data->m_usb.iface < 0; ++i) {
            const libusb_interface_descriptor &d = cfg->interface[i].altsetting[0];
            if (d.bInterfaceClass != LIBUSB_CLASS_HID)
                continue;
            m_data->m_usb.iface = d.bInterfaceNumber;
            for (int e = 0; e < d.bNumEndpoints; ++e) {
                const auto &ep = d.endpoint[e];
                if ((ep.bmAttributes & 3) != LIBUSB_TRANSFER_TYPE_INTERRUPT)
                    continue;

                {
                    auto epAddr = ep.bEndpointAddress;
                    if ((ep.bEndpointAddress & LIBUSB_ENDPOINT_IN) == LIBUSB_ENDPOINT_IN) {
                        m_data->m_usb.inEp = epAddr;
                    } else {
                        m_data->m_usb.outEp = epAddr;
                    }
                }
            }
        }
        libusb_free_config_descriptor(cfg);
    }
    if (m_data->m_usb.iface < 0) {
        Fail("HID interface not found");
        close();
        return false;
    }

    libusb_set_auto_detach_kernel_driver(m_data->m_usb.handle, 1); // = detach_kernel_driver
    if (libusb_claim_interface(m_data->m_usb.handle, m_data->m_usb.iface) != 0) {
        Fail("Cannot claim interface (permissions? udev rule?)");
        close();
        return false;
    }

    if (!m_data->m_error.isEmpty()) { // successful open: no stale error text
        m_data->m_error.clear();
        emit lastErrorChanged();
    }

    m_data->m_consecutiveSendErrors = 0;    
    m_data->m_running = true;

    if (m_data->m_reader.get_id() == std::thread::id{})
        m_data->m_reader = std::thread(&Device::ReportHanlerLoop, this);

    emit connectedChanged();
    return true;
}

void Device::close() {
    m_data->m_reports.Clear();
    m_data->m_seqId = 1;
    m_data->m_consecutiveSendErrors = 0;    

    if (m_data->m_usb.handle) {
        libusb_release_interface(m_data->m_usb.handle, m_data->m_usb.iface);
        libusb_close(m_data->m_usb.handle);
        m_data->m_usb.handle = nullptr;
        emit connectedChanged();
    }

    m_data->m_usb.context = nullptr;
    m_data->m_usb.handle = nullptr;
    m_data->m_usb.iface = -1;
    m_data->m_usb.outEp = 0;
    m_data->m_usb.inEp = 0;
}

bool Device::SendReport(const uint8_t *data, const std::size_t size) {
    if (!m_data->m_usb.handle) {
        FailAsync("Not connected");
        return false;
    }
    int rc{-1};
    if (m_data->m_usb.outEp) {
        int n = 0;
        rc = libusb_interrupt_transfer(
            m_data->m_usb.handle, m_data->m_usb.outEp, const_cast<uint8_t *>(data), size, &n, 1000);
    } else { // SET_REPORT, report type Output (0x02), report ID = data[0]
        rc = libusb_control_transfer(
            m_data->m_usb.handle,
            0x21,
            0x09,
            0x0200 | uint8_t(data[0]),
            m_data->m_usb.iface,
            const_cast<uint8_t *>(data),
            size,
            1000);
    }
    if (rc < 0) {
        FailAsync(QString("Write error: %1").arg(libusb_error_name(rc)));
        return false;
    }
    return true;
}

bool Device::devSetFrequency(double mhz) {
    if (!m_data->m_usb.handle) {
        FailAsync("Not connected");
        return false;
    }

    // Check that a given value stays in a given range
    mhz = qBound(87.5, qRound(mhz * 10) / 10.0, 108.0);    

    m_data->m_reports.EmplaceBack(MakeReport(
        static_cast<uint8_t>(CommandId::TuneFreq), quint16(qRound(mhz * 100))));

    return true;
}

bool Device::devSeekStation(int dir) {
    if (!m_data->m_usb.handle) {
        FailAsync("Not connected");
        return false;
    }

    m_data->m_reports.EmplaceBack(MakeReport(
        static_cast<uint8_t>(dir > 0 ? CommandId::SeekUp : CommandId::SeekDown),
        0));

    return true;
}

bool Device::devPowerUp() {
    if (!m_data->m_usb.handle) {
        FailAsync("Not connected");
        return false;
    }
    m_data->m_reports.EmplaceBack(MakeReport(static_cast<uint8_t>(CommandId::PowerUp), 875));
    return true;
}

bool Device::devPowerDown(){
    if (!m_data->m_usb.handle) {
        FailAsync("Not connected");
        return false;
    }
    m_data->m_reports.EmplaceBack(MakeReport(static_cast<uint8_t>(CommandId::PowerDown), 0));
    return true;
}

bool Device::devReset() {
    if (!m_data->m_usb.handle) {
        FailAsync("Not connected");
        return false;
    }
    m_data->m_reports.EmplaceBack(MakeReport(static_cast<uint8_t>(CommandId::Reset), 0));
    return true;
}

bool Device::devSetProperty(quint16 property, quint16 value) {
    if (!m_data->m_usb.handle) {
        FailAsync("Not connected");
        return false;
    }

    m_data->m_reports.EmplaceBack(MakeHostReportFromProperty(HostProperty{property, value}));

    return true;
}

bool Device::devUpdateSignalQualityInfo() {
    qDebug()<<"Device::devUpdateSignalQualityInfo()";
    if (!m_data->m_usb.handle) {
        FailAsync("Not connected");
        return false;
    }
    m_data->m_reports.EmplaceBack(MakeReport(static_cast<uint8_t>(CommandId::GetSignalQuality), 0));
    return true;
}

bool Device::devRequestTelemetry(){
    if (!m_data->m_usb.handle) {
        FailAsync("Not connected");
        return false;
    }
    m_data->m_reports.EmplaceBack(MakeTelemetryRequest());
    return true;
}

bool Device::devSeekCancel()
{
    if (!m_data->m_usb.handle) {
        FailAsync("Not connected");
        return false;
    }

    m_data->m_reports.EmplaceBack(MakeReport(static_cast<uint8_t>(CommandId::GetSignalQuality), 0));

    return true;
}

bool Device::devSetDigitalOutSampleRate48Bps() {
    return devSetProperty(
        static_cast<uint16_t>(Receiver::Properties::DigitalOutputSampleRate),
        static_cast<uint16_t>(48000));
}

bool Device::devSetRxHardMute(bool active) {
    return devSetProperty(static_cast<uint16_t>(Receiver::Properties::RxHardMute),
                          static_cast<uint16_t>(active ? 0 : 3));
}

bool Device::devSetRxVolume(int value)
{
    return devSetProperty(static_cast<uint16_t>(Receiver::Properties::RxVolume),
                          static_cast<uint16_t>(value));
}

void Device::Flush() {
    for (auto n = 0; n < m_data->m_reports.Count(); n++) {
        auto report = m_data->m_reports.CopyFront();
        SendReport(reinterpret_cast<const uint8_t *>(&*report), sizeof(HostReport));
    }
}

auto Device::MakeHostReportFromProperty(HostProperty &&property) -> HostReport {
    HostReport report;
    report.Id = HOST_PROPERTY_REPORT_ID;
    report.SeqId = m_data->m_seqId++;

    auto *p{reinterpret_cast<HostProperyReport *>(&(report.Data))};
    p->Property = std::forward<HostProperty>(property); // Si47xx property

    return report;
}


auto Device::MakeReport(const uint8_t id, const quint16 value) -> HostReport {
    HostReport report;
    report.Id = HOST_CMD_REPORT_ID;
    report.SeqId = m_data->m_seqId++;

    HostCommandReport *p{reinterpret_cast<HostCommandReport *>(&(report.Data))};    
    p->Command = static_cast<CommandId>(id);
    p->Value = value;

    return report;
}

auto Device::MakeTelemetryRequest() -> HostReport {
    HostReport report;
    report.Id = HOST_TELEMETRY_REQUEST_ID;
    report.SeqId = m_data->m_seqId++;
    return report;
}

void Device::ReportHanlerLoop() {
    static auto constexpr bufferSize = std::max(sizeof(DeviceTelemetryReport), sizeof(HostCommandReport));

    std::vector<uint8_t> buf(bufferSize);

    static_assert(sizeof(DeviceTelemetryReport) <= 64, "HID IN report exceeds 64-byte full-speed packet");
    static_assert(sizeof(HostCommandReport) <= 64, "HID OUT report exceeds 64-byte full-speed packet");

    while (m_data->m_running) {
        // Out (to device)
        if (auto report = m_data->m_reports.CopyFront(); report != std::nullopt) {
            if (!SendReport(reinterpret_cast<const uint8_t *>(&*report), sizeof(HostReport))) {
                // retransmit next iteration; clear the stall so we can make progress
                if (m_data->m_usb.outEp)
                    libusb_clear_halt(m_data->m_usb.handle, m_data->m_usb.outEp);

                if (++m_data->m_consecutiveSendErrors >= ErrorCount) {
                    this->close();
                    QMetaObject::invokeMethod(
                        this,
                        [this] {
                            Fail("Command timed out");
                            close();
                        },
                        Qt::QueuedConnection);                    
                }                
            } else {
                m_data->m_consecutiveSendErrors = 0;
            }
        }

        if (!m_data->m_usb.handle)
            continue;

        // In (from device)
        if (int n = 0,
            rc = libusb_interrupt_transfer(m_data->m_usb.handle, //
                                           m_data->m_usb.inEp,   //
                                           buf.data(),           //
                                           sizeof(HostReport),   //
                                           &n,                   //
                                           TransferTimeoutMs.count());
            rc == 0 && n > 0) {

            auto report = reinterpret_cast<const HostReport *>(buf.data());

            if (report && report->Id == HOST_TELEMETRY_REQUEST_ID) {
                auto [valid, pilot, freq, rssi, snr] = ExtractTelemetry(report);
                emit telemetryUpdated(valid, pilot, freq, rssi, snr);
                m_data->m_reports.PopFtont();
            } else if (report->Id == HOST_CMD_REPORT_ACK) {               
                    using Command = Usb::Hid::CommandId;

                    auto fr = m_data->m_reports.CopyFront();
                    m_data->m_reports.PopFtont();

                    if(!fr.has_value())
                        continue;

                    if (fr->SeqId != report->SeqId)
                        continue;

                    auto rp = reinterpret_cast<const HostCommandReport *>(fr->Data);

                    // Signal tree
                    if (auto cmd = rp->Command; cmd == Command::Ping) {
                        ///\todo
                    } else if (cmd == Command::PowerUp) {
                        emit isSwitchedOn(true);
                    } else if (cmd == Command::PowerDown) {
                        emit isSwitchedOn(false);
                    } else if (cmd == Command::TuneFreq) {
                        auto [valid, pilot, mhz, rss, snr] = ExtractTelemetry(report);
                        (void)valid;
                        (void)pilot;
                        (void)rss;
                        (void)snr;
                        emit frequencyChanged(mhz);
                    } else if (cmd == Command::GetSignalQuality) {
                        emit singnalQualityUpdated();
                    } else if (cmd == Command::SetVolume) {
                        ///\todo
                    } else if (cmd == Command::SeekUp || cmd == Command::SeekDown) {
                        auto [valid, pilot, mhz, rss, snr] =
                            ExtractTelemetry(report);
                        emit seekFinished(mhz);                        
                    } else if (cmd == Command::Mute) {
                        ///\todo
                    } else if (cmd == Command::Reset) {
                        emit resetDone();
                    } else if (cmd == Command::SeekCancel) {
                        emit seekCanceled();
                    } else {
                        ///\todo log unknown command
                    }                    
            } else {
                ///\todo do nothing. maybe print some error in UI
                QMetaObject::invokeMethod(
                    this,
                    [this, ba = QByteArray(reinterpret_cast<char *>(buf.data()),
                                           n)] { emit reportReceived(ba); },
                    Qt::QueuedConnection);
            }
        } else if (rc != 0 && rc != LIBUSB_ERROR_TIMEOUT &&
                   rc != LIBUSB_ERROR_NO_DEVICE) {
            std::this_thread::sleep_for(
                std::chrono::milliseconds(50)); // avoid busy-spin on errors
        } else if (rc == LIBUSB_ERROR_NO_DEVICE) {
            m_data->m_running = false;
            QMetaObject::invokeMethod(
                this,
                [this] {
                    Fail("Device unplugged");
                    close();
                },
                Qt::QueuedConnection);
        }
    }
}
} // namespace Usb::Hid
