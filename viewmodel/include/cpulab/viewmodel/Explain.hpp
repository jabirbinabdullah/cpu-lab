// SPDX-License-Identifier: GPL-2.0-only
// Explain the current instruction (requirement F-EXPL, extended in version 1.1): what the next
// instruction does in plain words, which memory address it uses, and why the last step set or
// cleared each flag. The screen text comes from the screen-text table (viewmodel/Text).
#pragma once

#include "cpulab/core/RegisterSet.hpp"
#include "cpulab/core/Types.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cpulab::viewmodel {

/// Everything the Explain tab shows. Empty parts are left off the screen.
struct Explanation {
    std::string next;                 ///< "Next instruction: add al, 1"
    std::string what;                 ///< what it does, in plain words
    std::vector<std::string> address; ///< how its memory address is worked out
    std::string last;                 ///< "Last step: add al, 1" (empty when there was none)
    std::vector<std::string> flags;   ///< why the last step left each flag as it is
};

/// One part of an address inside brackets: a register times a scale, or a plain number.
struct AddressTerm {
    std::string reg;         ///< lower case, as the disassembler writes it; empty for a number
    std::uint64_t scale = 1; ///< "ecx*4" or ARM "lsl #2" gives 4
    std::int64_t number = 0; ///< the displacement when `reg` is empty
    bool extendWord = false; ///< ARM "uxtw"/"sxtw": only the low 32 bits count
    bool signExtend = false; ///< ARM "sxtw"
};

/// One memory operand, such as "word ptr es:[bx + si + 4]" or ARM "[x1, #8]!".
struct MemoryOperand {
    std::string text;    ///< the operand as written
    std::string segment; ///< x86 segment override ("es"), empty when none
    unsigned size = 0;   ///< bytes, from "byte ptr" and similar (x86); 0 when not written
    std::vector<AddressTerm> terms;
    bool writeBack = false;     ///< ARM "[...]!": the base register is set to the address
    std::int64_t postIndex = 0; ///< ARM "[x1], #8": the base register grows by this after
    bool hasPostIndex = false;
};

/// Splits operands at top-level commas: "x0, [x1, #8]" gives "x0" and "[x1, #8]".
[[nodiscard]] std::vector<std::string> splitOperands(std::string_view operands);

/// Finds the memory operands in an instruction's operand text. An operand that CPU Lab cannot
/// read (an unknown shape) is left out, so the result may be empty.
[[nodiscard]] std::vector<MemoryOperand> memoryOperands(Mode mode, std::string_view operands);

/// What an instruction does, in plain words, from its mnemonic and operands.
[[nodiscard]] std::string describeInstruction(Mode mode, std::string_view mnemonic,
                                              std::string_view operands);

/// The value of a register as the disassembler names it ("al", "r8d", "w3", "fp"), read from
/// a register snapshot. Gives nothing for a name the snapshot cannot answer.
[[nodiscard]] std::optional<std::uint64_t> registerValue(Mode mode, const RegisterSet& registers,
                                                         std::string_view name);

/// The width in bits of a register named by the disassembler, or 0 when unknown.
[[nodiscard]] unsigned registerBits(Mode mode, std::string_view name);

} // namespace cpulab::viewmodel
