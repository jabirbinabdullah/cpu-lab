// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/RegisterSet.hpp"

#include <algorithm>
#include <array>

namespace cpulab {

namespace {
struct FlagDef {
    const char* symbol;
    const char* name;
    unsigned bit;
    const char* debugClear;
    const char* debugSet;
    const char* meaning;
};

// Listed in the order DEBUG.COM prints them.
constexpr std::array<FlagDef, 9> kX86Flags{{
    {"OF", "Overflow", 11, "NV", "OV", "The signed result did not fit."},
    {"DF", "Direction", 10, "UP", "DN", "String instructions move down through memory."},
    {"IF", "Interrupt", 9, "DI", "EI", "Hardware interrupts are allowed."},
    {"SF", "Sign", 7, "PL", "NG", "The result is negative (top bit is 1)."},
    {"ZF", "Zero", 6, "NZ", "ZR", "The result is zero."},
    {"AF", "Auxiliary carry", 4, "NA", "AC", "A carry out of the low 4 bits (used for BCD)."},
    {"PF", "Parity", 2, "PO", "PE", "The low byte of the result has an even number of 1 bits."},
    {"CF", "Carry", 0, "NC", "CY", "The unsigned result did not fit, or a borrow happened."},
    {"TF", "Trap", 8, "", "", "The CPU stops after every instruction (single-step)."},
}};

constexpr std::array<FlagDef, 4> kArmFlags{{
    {"N", "Negative", 31, "", "", "The result is negative (top bit is 1)."},
    {"Z", "Zero", 30, "", "", "The result is zero."},
    {"C", "Carry", 29, "", "", "Unsigned carry out; for subtraction, 1 means no borrow."},
    {"V", "Overflow", 28, "", "", "The signed result did not fit."},
}};

Flag makeFlag(const FlagDef& d, std::uint64_t value) {
    Flag f;
    f.symbol = d.symbol;
    f.name = d.name;
    f.bit = d.bit;
    f.set = ((value >> d.bit) & 1U) != 0;
    f.debugText = f.set ? d.debugSet : d.debugClear;
    f.meaning = d.meaning;
    return f;
}
} // namespace

std::vector<Flag> decodeFlags(Mode mode, std::uint64_t flagsValue) {
    std::vector<Flag> flags;
    if (isX86(mode)) {
        for (const auto& d : kX86Flags) {
            flags.push_back(makeFlag(d, flagsValue));
        }
    } else {
        for (const auto& d : kArmFlags) {
            flags.push_back(makeFlag(d, flagsValue));
        }
        if (mode != Mode::Arm64) {
            flags.push_back(makeFlag(
                {"T", "Thumb", 5, "", "", "The CPU is running Thumb instructions."}, flagsValue));
        }
    }
    return flags;
}

std::optional<DebugFlagText> debugFlagText(std::string_view symbol) {
    for (const auto& d : kX86Flags) {
        if (symbol == d.symbol && *d.debugSet != '\0') {
            return DebugFlagText{d.debugClear, d.debugSet};
        }
    }
    return std::nullopt;
}

std::optional<std::uint64_t> RegisterSet::value(std::string_view name) const {
    const auto it = std::find_if(registers.begin(), registers.end(), [&](const Register& r) {
        return std::equal(r.name.begin(), r.name.end(), name.begin(), name.end(),
                          [](char a, char b) { return (a | 0x20) == (b | 0x20); });
    });
    if (it == registers.end()) {
        return std::nullopt;
    }
    return it->value;
}

std::optional<bool> RegisterSet::flag(std::string_view symbol) const {
    const auto it =
        std::find_if(flags.begin(), flags.end(), [&](const Flag& f) { return f.symbol == symbol; });
    if (it == flags.end()) {
        return std::nullopt;
    }
    return it->set;
}

std::string RegisterSet::debugFlagLine() const {
    std::string line;
    for (const auto& f : flags) {
        if (f.debugText.empty()) {
            continue;
        }
        if (!line.empty()) {
            line.push_back(' ');
        }
        line += f.debugText;
    }
    return line;
}

} // namespace cpulab
