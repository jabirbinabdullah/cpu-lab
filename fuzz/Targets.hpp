// SPDX-License-Identifier: GPL-2.0-only
// Robustness targets: each one feeds arbitrary bytes to one part of CPU Lab that reads untrusted
// input (files, typed code, typed commands). A target must never crash, hang or leak (Q-series
// quality requirements in docs/01-requirements.md). The same targets run under libFuzzer
// (CPULAB_FUZZ) and as a short, repeatable ctest (robustness_tests).
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace cpulab::fuzz {

using Input = std::span<const std::uint8_t>;

struct Target {
    std::string_view name;
    void (*run)(Input data);
    /// Valid inputs to start mutating from.
    std::vector<std::vector<std::uint8_t>> (*seeds)();
};

/// File Inspector: format detection, MZ/PE/ELF parsing, strings, search, entropy, hex rows.
void fuzzInspector(Input data);
/// Disassembler (all six modes) and the instruction anatomy view.
void fuzzDisassembler(Input data);
/// Assembler: first byte picks the mode, the rest is source text.
void fuzzAssembler(Input data);
/// DEBUG-style console: the input is typed line by line into an x86-16 machine.
void fuzzConsole(Input data);
/// Debugger page: random program bytes loaded and stepped in a mode picked by the first byte.
void fuzzDebugger(Input data);
/// Inside the CPU: teaching program text and memory reads, every tab and option.
void fuzzInsideCpu(Input data);
/// Small text parsers: hex numbers and byte patterns ("4D 5A ?? 00").
void fuzzParsers(Input data);

[[nodiscard]] const std::vector<Target>& allTargets();

} // namespace cpulab::fuzz
