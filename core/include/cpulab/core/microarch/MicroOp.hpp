// SPDX-License-Identifier: GPL-2.0-only
// The "Inside the CPU" teaching model (requirements F-UA1..F-UA13).
// This is a simplified textbook model, not a cycle-exact model of a real processor.
#pragma once

#include "cpulab/core/Expected.hpp"
#include "cpulab/core/Types.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace cpulab::microarch {

enum class OpKind { Alu, Mul, Load, Store, Branch, Nop };

[[nodiscard]] std::string_view kindName(OpKind kind) noexcept;

/// One instruction as the teaching model sees it: what it is, which registers it
/// reads and writes, and (for a branch in a trace) whether it was taken.
struct MicroOp {
    std::string text;
    OpKind kind = OpKind::Alu;
    int dest = -1;            ///< register number written, or -1
    std::vector<int> sources; ///< register numbers read
    Address pc = 0;
    bool taken = false;        ///< branches only: the real outcome in this trace
    Address memoryAddress = 0; ///< loads and stores only
};

/// Runs a small RISC-style teaching program and returns the instructions in the order
/// they executed (loops unrolled), with branch outcomes and memory addresses filled in.
///
/// Syntax, one per line (registers r0..r31, r0 is always zero, numbers are decimal):
///   add/sub/and/or/xor/slt rd, rs, rt     addi rd, rs, imm     mul rd, rs, rt
///   lw rd, imm(rs)     sw rt, imm(rs)     beq/bne rs, rt, label     j label
///   nop     label:     # comment
[[nodiscard]] Expected<std::vector<MicroOp>> traceTeachingProgram(std::string_view source,
                                                                  std::size_t maxSteps = 10'000);

} // namespace cpulab::microarch
