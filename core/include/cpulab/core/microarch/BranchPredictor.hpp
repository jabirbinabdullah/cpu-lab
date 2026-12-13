// SPDX-License-Identifier: GPL-2.0-only
// Branch predictors, from the simplest guess to gshare (F-UA5..F-UA7).
#pragma once

#include "cpulab/core/microarch/MicroOp.hpp"

#include <cstdint>
#include <vector>

namespace cpulab::microarch {

enum class PredictorKind { AlwaysNotTaken, AlwaysTaken, OneBit, TwoBit, Gshare };

struct PredictorConfig {
    PredictorKind kind = PredictorKind::TwoBit;
    unsigned tableBits = 4;   ///< the table has 2^tableBits entries
    unsigned historyBits = 4; ///< gshare only: how many past outcomes it remembers
};

struct Prediction {
    Address pc = 0;
    bool predicted = false;
    bool actual = false;
    unsigned index = 0;       ///< table entry used
    unsigned stateBefore = 0; ///< counter value before the update
    unsigned stateAfter = 0;
    unsigned history = 0; ///< gshare: global history before the update
    [[nodiscard]] bool correct() const noexcept { return predicted == actual; }
};

/// Plain-language name of a counter state, e.g. "weakly taken".
[[nodiscard]] std::string_view stateName(PredictorKind kind, unsigned state) noexcept;

class BranchPredictor {
  public:
    explicit BranchPredictor(PredictorConfig config);
    /// Guesses, learns the real outcome, and reports both.
    Prediction predictAndUpdate(Address pc, bool taken);
    [[nodiscard]] const std::vector<std::uint8_t>& table() const noexcept { return table_; }
    [[nodiscard]] unsigned history() const noexcept { return history_; }

  private:
    [[nodiscard]] unsigned indexFor(Address pc) const noexcept;
    PredictorConfig config_;
    std::vector<std::uint8_t> table_;
    unsigned history_ = 0;
};

/// Runs a predictor over every branch in a trace (non-branches are skipped).
[[nodiscard]] std::vector<Prediction> predictTrace(const std::vector<MicroOp>& trace,
                                                   PredictorConfig config);
/// For simulatePipeline: true where the predictor guessed a branch wrongly.
[[nodiscard]] std::vector<bool> mispredictionMask(const std::vector<MicroOp>& trace,
                                                  PredictorConfig config);

} // namespace cpulab::microarch
