#pragma once
#include <cstdint>
#include <type_traits>

namespace Receiver::Commands {

#include <cstdint>

// Generic bitflag operators template
template <typename Enum> constexpr Enum operator|(Enum lhs, Enum rhs) {
    return static_cast<Enum>(
        static_cast<std::underlying_type_t<Enum>>(lhs) | static_cast<std::underlying_type_t<Enum>>(rhs));
}

template <typename Enum> constexpr Enum operator&(Enum lhs, Enum rhs) {
    return static_cast<Enum>(
        static_cast<std::underlying_type_t<Enum>>(lhs) & static_cast<std::underlying_type_t<Enum>>(rhs));
}

template <typename Enum> constexpr Enum operator^(Enum lhs, Enum rhs) {
    return static_cast<Enum>(
        static_cast<std::underlying_type_t<Enum>>(lhs) ^ static_cast<std::underlying_type_t<Enum>>(rhs));
}

template <typename Enum> constexpr Enum operator~(Enum flags) {
    return static_cast<Enum>(~static_cast<std::underlying_type_t<Enum>>(flags));
}

template <typename Enum> constexpr bool operator!(Enum flags) {
    return static_cast<std::underlying_type_t<Enum>>(flags) == 0;
}

// Convenience function template to check if a flag is set
template <typename Enum> constexpr bool hasFlag(Enum flags, Enum flag) {
    return (flags & flag) == flag;
}

enum class GpoIen : uint16_t {
    StcIen = 0x0001,
    RdsIen = 0x0004,
    RsqIen = 0x0008,
    ErrIen = 0x0040,
    CtsIen = 0x0080,
    StcRep = 0x0100,
    RdsRep = 0x0400,
    RsqRep = 0x0800
};

enum class FmRsqIntSource : uint16_t {
    MultHiIen = 0x0001, // Multipath high interrupt
    MultLoIen = 0x0002, // Multipath low interrupt
    SnrHiIen = 0x0004,  // SNR high interrupt
    SnrLoIen = 0x0008,  // SNR low interrupt
    RssiHiIen = 0x0010, // RSSI high interrupt
    RssiLoIen = 0x0020, // RSSI low interrupt
    BlendIen = 0x0040   // Stereo/mono blend interrupt
};

} // namespace Device::Commands