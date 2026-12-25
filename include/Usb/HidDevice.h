#pragma once
#include <QByteArray>
#include <QObject>
#include <QtQml/QQmlModuleRegistration>
#include <libusb.h>
#include <memory>
#include <qqmlintegration.h>

namespace Usb::Hid {

Q_NAMESPACE

struct HostProperty;
struct HostReport;

/*!
 * \brief USB HID device talking over interrupt endpoints (falls back to SET_REPORT
 * on the control endpoint if the interface has no interrupt OUT endpoint).
 */
class Device : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool Connected READ Connected NOTIFY connectedChanged)    
    Q_PROPERTY(QString getLastError READ getLastError NOTIFY lastErrorChanged)
    Q_PROPERTY(int pid READ getPid WRITE setPid NOTIFY pidChanged)
    Q_PROPERTY(int vid READ getVid WRITE setVid NOTIFY vidChanged)
    QML_ELEMENT
    QML_UNCREATABLE("Instantiated in C++ layer")

    const size_t ErrorCount = 5;
    const std::chrono::milliseconds TransferTimeoutMs{600}; // waiting up to TransferTimeoutMs for a HostReport packet

  public:
    explicit Device(int vid, int pid, QObject *parent = nullptr);
    ~Device() override;

    bool Connected() const;
    // double Frequency() const;
    QString getLastError() const;

    void setPid(int pid);

    void setVid(int vid);

    int getPid();

    int getVid();

    // By JavaScript and QML convention, any function or constructor name that begins with an uppercase letter is
    // treated as a constructor function
    Q_INVOKABLE bool open();
    Q_INVOKABLE void close();
    Q_INVOKABLE bool devSetFrequency(double mhz); // 87.5 .. 108.0
    Q_INVOKABLE bool devSeekStation(int direction); // +1 Up / -1 Down
    Q_INVOKABLE bool devPowerUp();
    Q_INVOKABLE bool devPowerDown();
    Q_INVOKABLE bool devReset();
    Q_INVOKABLE bool devSetProperty(quint16 property, quint16 value);
    Q_INVOKABLE bool devUpdateSignalQualityInfo();
    Q_INVOKABLE bool devRequestTelemetry();
    Q_INVOKABLE bool devSeekCancel();
    Q_INVOKABLE bool devSetDigitalOutSampleRate48Bps();
    Q_INVOKABLE bool devSetRxHardMute(bool);//AN332 p.171
    Q_INVOKABLE bool devSetRxVolume(int);

    void Flush();

  signals:
    void isSwitchedOn(bool);
    void frequencyChanged(double);
    void singnalQualityUpdated(); // AN332 p.75
    void telemetryUpdated(bool, bool, double, quint8, quint8); // AN332 p.75
    void volumeChanged(uint8_t);
    void seekFinished(double);
    void resetDone();
    void connectedChanged();
    void lastErrorChanged();
    void reportReceived(const QByteArray &data); // raw 7-byte input report
    void propertySet(quint16 property);
    void seekCanceled();
    void pidChanged();
    void vidChanged();

  private:
    auto MakeTelemetryRequest() -> HostReport;
    auto MakeReport(const uint8_t id, const quint16 value) -> HostReport;
    auto MakeHostReportFromProperty(HostProperty &&property)  -> HostReport;
    bool SendReport(const uint8_t* data, const std::size_t size);
    void ReportHanlerLoop();
    void Fail(const QString &msg);
    void FailAsync(const QString &msg);

    class DataImpl;
    using DataImplPointer = std::unique_ptr<DataImpl, void(*)(DataImpl *)>;
    DataImplPointer m_data;
};
} // namespace Usb::Hid
