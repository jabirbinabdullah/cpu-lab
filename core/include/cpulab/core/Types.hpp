// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace cpulab {

using Bytes = std::vector<std::uint8_t>;
using Address = std::uint64_t;

/// The processor modes the sandbox can run (requirements M1 to M6).
enum class Mode {
    X86_16, ///< 8086-style real mode, segment:offset addresses, like DEBUG.COM
    X86_32, ///< 32-bit protected mode with a flat memory model
    X86_64, ///< 64-bit long mode
    Arm32,  ///< ARM A32 instruction set
    Thumb,  ///< ARM Thumb (T32) instruction set
    Arm64,  ///< ARMv8-A AArch64
};

[[nodiscard]] constexpr bool isX86(Mode m) noexcept {
    return m == Mode::X86_16 || m == Mode::X86_32 || m == Mode::X86_64;
}
[[nodiscard]] constexpr bool isArm(Mode m) noexcept {
    return !isX86(m);
}

[[nodiscard]] constexpr std::string_view modeName(Mode m) noexcept {
    switch (m) {
    case Mode::X86_16:
        return "x86-16";
    case Mode::X86_32:
        return "x86-32";
    case Mode::X86_64:
        return "x86-64";
    case Mode::Arm32:
        return "ARM32";
    case Mode::Thumb:
        return "Thumb";
    case Mode::Arm64:
        return "ARM64";
    }
    return "?";
}

/// Width in bytes of a general-purpose register and of an address in this mode.
[[nodiscard]] constexpr unsigned wordSize(Mode m) noexcept {
    switch (m) {
    case Mode::X86_16:
        return 2;
    case Mode::X86_64:
    case Mode::Arm64:
        return 8;
    default:
        return 4;
    }
}

} // namespace cpulab
