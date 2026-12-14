#pragma once

#include <cstddef>
#include <cstring>
#include <stdint.h>

namespace Usb::Hid {

const uint8_t HOST_PROPERTY_REPORT_ID{4};
const uint8_t HOST_CMD_REPORT_ACK{3};
const uint8_t HOST_CMD_REPORT_ID{2};
const uint8_t DEVICE_TELEMETRY_REPORT_ID{1};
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
    Unknown = 0xFF,
};
constexpr size_t CommandIdLen = 11;

#pragma pack(push, 1)
//clang-format off
/*
|31|30|29|28|27|26|25|24|23|22|21|19|18|17|16|15|14|13|12|11|10|9|8|7|6|5|4|3|2|1|0|
|* |---------------------------RESERVED----------------------------|-------ID------|
|------------------------------BYTE 0----------------------------------------------|
|------------------------------BYTE 1----------------------------------------------|
|------------------------------BYTE 2----------------------------------------------|
|------------------------------BYTE 3----------------------------------------------|
|------------------------------BYTE 4----------------------------------------------|
|------------------------------BYTE 5----------------------------------------------|
|------------------------------BYTE 6----------------------------------------------|
(*) - retransmit flag
*/
//clang-format on
struct HostReport {
    HostReport() { std::memset(&Data[0], 0x00, sizeof(Data)); }
    uint8_t Id{0};
    uint8_t Data[7];
};

struct HostProperty{
    uint16_t Id{0};
    uint16_t Value{0};
};

struct HostProperyReport {
    uint8_t SeqId{0};    
    HostProperty Property;
    uint8_t Reserved[2]{0,0};
};

struct HostCommandReport {
    uint8_t SeqId{0};
    CommandId Command{0};
    uint16_t Value{0};
    uint8_t Reserved[3]{0, 0, 0};
};

struct DeviceTelemetryReport {
    uint8_t SeqId{0};
    uint16_t Freq{0};
    uint8_t Volume{0};
    uint8_t Mute{0};
    uint8_t Reserved[1]{0};
};

struct HostCommandReportAck {
    uint8_t SeqId{0};    
    uint8_t Reserved[6]{0, 0, 0, 0, 0};
};
#pragma pack(pop)

} // namespace Usb::Hid