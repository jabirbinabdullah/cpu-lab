// SPDX-License-Identifier: GPL-2.0-only
// The classic 5-stage pipeline: fetch, decode, execute, memory, write-back (F-UA1..F-UA4).
#pragma once

#include "cpulab/core/microarch/MicroOp.hpp"

#include <array>
#include <optional>

namespace cpulab::microarch {

enum class Stage { Fetch = 0, Decode = 1, Execute = 2, Memory = 3, WriteBack = 4 };
inline constexpr std::array<std::string_view, 5> kStageNames = {"IF", "ID", "EX", "MEM", "WB"};

struct PipelineConfig {
    /// Forwarding (bypassing) sends a result straight to the next instruction
    /// instead of waiting for it to be written to the register file.
    bool forwarding = true;
};

struct PipelineRow {
    MicroOp op;
    std::array<int, 5> cycle{};        ///< the cycle this instruction enters each stage (from 1)
    int stallCycles = 0;               ///< bubbles inserted just before this instruction finishes
    bool flushedBefore = false;        ///< wrong-path instructions were thrown away before this one
    std::string reason;                ///< why it waited, in plain words
    std::vector<std::string> forwards; ///< e.g. "r1 from EX/MEM"
};

struct PipelineResult {
    std::vector<PipelineRow> rows;
    int totalCycles = 0;
    int dataStallCycles = 0;
    int flushCycles = 0;
    [[nodiscard]] double cpi() const {
        return rows.empty()
                   ? 0.0
                   : static_cast<double>(totalCycles - 4) / static_cast<double>(rows.size());
    }
};

/// Times a trace through the pipeline. `mispredicted[i]` says the branch at i was guessed
/// wrongly; when it is not given, every taken branch counts as a misprediction (the
/// simplest "predict not taken" design). Branches are resolved in the execute stage.
[[nodiscard]] PipelineResult simulatePipeline(const std::vector<MicroOp>& trace,
                                              const PipelineConfig& config,
                                              const std::vector<bool>* mispredicted = nullptr);

} // namespace cpulab::microarch
