// SPDX-License-Identifier: GPL-2.0-only
// A snapshot of the registers and flags, with plain-language names (requirements F-REG1..6).
#pragma once

#include "cpulab/core/Types.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cpulab {

struct Register {
    std::string name;
    std::uint64_t value = 0;
    unsigned bits = 0;
};

struct Flag {
    std::string symbol; ///< "ZF" on x86, "Z" on ARM
    std::string name;   ///< "Zero"
    unsigned bit = 0;   ///< bit number inside the flags register
    bool set = false;
    std::string debugText; ///< DEBUG.COM style text such as "ZR" or "NZ" (x86 only)
    std::string meaning;   ///< one-line explanation for students
};

struct RegisterSet {
    Mode mode = Mode::X86_16;
    std::vector<Register> registers;
    std::vector<Flag> flags;
    std::uint64_t flagsValue = 0;

    [[nodiscard]] std::optional<std::uint64_t> value(std::string_view name) const;
    [[nodiscard]] std::optional<bool> flag(std::string_view symbol) const;
    /// The DEBUG.COM flag line, for example "NV UP EI PL NZ NA PO NC" (x86 only).
    [[nodiscard]] std::string debugFlagLine() const;
};

/// Decodes a flags register value into named flags for the given mode.
[[nodiscard]] std::vector<Flag> decodeFlags(Mode mode, std::uint64_t flagsValue);

/// DEBUG.COM's two words for an x86 flag, such as "NC" and "CY" for "CF".
struct DebugFlagText {
    std::string_view clear;
    std::string_view set;
};
/// The DEBUG words for an x86 flag symbol; none for ARM flags and for TF, which DEBUG never shows.
[[nodiscard]] std::optional<DebugFlagText> debugFlagText(std::string_view symbol);

} // namespace cpulab
