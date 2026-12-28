#pragma once

#include <cstddef>
#include <cstring>
#include <stdint.h>

namespace Usb::Hid {

const uint8_t HOST_PROPERTY_REPORT_ID{4};
const uint8_t HOST_CMD_REPORT_ACK{3};
const uint8_t HOST_CMD_REPORT_ID{2};
const uint8_t HOST_TELEMETRY_REQUEST_ID{1};
const uint8_t HOST_REPORT_RETRANSMIT_FLAG{0x80};

// Equal to enum in the device firmware
enum class CommandId : uint8_t {
    Ping = 0x00,
    PowerUp = 0x01,
    PowerDown = 0x02,
    TuneFreq = 0x03,
    GetSignalQuality = 0x04,
    SetVolume = 0x05,
    SeekUp = 0x06,
    SeekDown = 0x07,
    Mute = 0x08,
    Reset = 0x09,
    SeekCancel = 0x0A,
    GetChipFwVersion = 0x0B,
    Unknown = 0xFF,
};
constexpr size_t CommandIdLen = 11;

#pragma pack(push, 1)
//clang-format off
/*
|8|7|6|5|4|3|2|1|0|
|*|-------ID------|
|-----SEQ_N-------|
|-----DATA 0------|
|-----DATA 1------|
|-----DATA 2------|
|-----DATA 3------|
|-----DATA 4------|
|-----DATA 5------|
(*) - retransmit flag
*/
//clang-format on
struct HostReport {
    HostReport() { std::memset(&Data[0], 0x00, sizeof(Data)); }
    uint8_t Id{0};
    uint8_t SeqId{0};
    uint8_t Data[6];

    bool hasRetransmitFlag() const{
        return (Id & HOST_REPORT_RETRANSMIT_FLAG) == HOST_REPORT_RETRANSMIT_FLAG;
    }

    void SetRetransmitFlag(){
        Id ^= HOST_REPORT_RETRANSMIT_FLAG;
    }

    void UnsetRetransmitFlag(){
        Id = (Id ^ HOST_REPORT_RETRANSMIT_FLAG) & 0xFF;
    }
};

struct HostProperty{
    uint16_t Id{0};
    uint16_t Value{0};
};

struct HostProperyReport {    
    HostProperty Property;
    uint8_t Reserved[2]{0,0};
};

struct HostCommandReport {    
    CommandId Command{0};
    uint16_t Value{0};
    uint8_t Reserved[3]{0, 0, 0};
};

struct DeviceTelemetryReport {
    uint16_t Freq{0};
    uint8_t Rssi{0};
    uint8_t Snr{0};
    uint8_t Flags{0};
    uint8_t Reserved[1]{0};

    auto IsValid() const { return (Flags & 1) == 1; }
    auto IsPilot() const { return (Flags & (1 << 7)) == (1 << 7); }
};

struct HostCommandReportAck {
    uint8_t Data[6]{0, 0, 0, 0, 0, 0};
};
#pragma pack(pop)

} // namespace Usb::Hid