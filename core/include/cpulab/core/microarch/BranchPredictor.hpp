// SPDX-License-Identifier: GPL-2.0-only
// Branch predictors, from the simplest guess to gshare (F-UA5..F-UA7).
#pragma once

#include "cpulab/core/microarch/MicroOp.hpp"

#include <cstdint>
#include <vector>

namespace cpulab::microarch {

enum class PredictorKind { AlwaysNotTaken, AlwaysTaken, OneBit, TwoBit, Gshare };

/// Where a branch guessed "taken" jumps to (F-UA6). Fetch needs the target address at once; a
/// branch target buffer (BTB) remembers it from the last time the branch was taken.
enum class TargetBuffer {
    Perfect, ///< not modelled: the target is always known in time
    Buffer,  ///< a small BTB; a branch not in it yet waits for decode to find the target
    None,    ///< no BTB: every branch guessed taken waits for decode to find the target
};

struct PredictorConfig {
    PredictorKind kind = PredictorKind::TwoBit;
    unsigned tableBits = 4;   ///< the table has 2^tableBits entries
    unsigned historyBits = 4; ///< gshare only: how many past outcomes it remembers
    TargetBuffer target = TargetBuffer::Perfect;
    unsigned targetBits = 4; ///< the BTB has 2^targetBits entries
};

struct Prediction {
    Address pc = 0;
    bool predicted = false;
    bool actual = false;
    unsigned index = 0;       ///< table entry used
    unsigned stateBefore = 0; ///< counter value before the update
    unsigned stateAfter = 0;
    unsigned history = 0;    ///< gshare: global history before the update
    bool targetKnown = true; ///< guessed taken: fetch knew where to go without waiting
    [[nodiscard]] bool correct() const noexcept { return predicted == actual; }
    /// Cycles lost: `wrongCost` for a wrong guess, 1 for a right "taken" guess whose target
    /// was not known (decode finds it one cycle later), otherwise 0.
    [[nodiscard]] int cyclesLost(int wrongCost) const noexcept {
        if (!correct()) {
            return wrongCost;
        }
        return predicted && !targetKnown ? 1 : 0;
    }
};

/// Plain-language name of a counter state, e.g. "weakly taken".
[[nodiscard]] std::string_view stateName(PredictorKind kind, unsigned state) noexcept;

class BranchPredictor {
  public:
    explicit BranchPredictor(PredictorConfig config);
    /// Guesses, learns the real outcome, and reports both. `target` is where a taken branch
    /// went; only the branch target buffer uses it.
    Prediction predictAndUpdate(Address pc, bool taken, Address target = 0);
    [[nodiscard]] const std::vector<std::uint8_t>& table() const noexcept { return table_; }
    [[nodiscard]] unsigned history() const noexcept { return history_; }

  private:
    [[nodiscard]] unsigned indexFor(Address pc) const noexcept;
    struct TargetEntry {
        bool valid = false;
        Address pc = 0;
        Address target = 0;
    };
    PredictorConfig config_;
    std::vector<std::uint8_t> table_;
    std::vector<TargetEntry> targets_;
    unsigned history_ = 0;
};

/// Runs a predictor over every branch in a trace (non-branches are skipped).
[[nodiscard]] std::vector<Prediction> predictTrace(const std::vector<MicroOp>& trace,
                                                   PredictorConfig config);
/// For simulatePipeline: true where the predictor guessed a branch wrongly.
[[nodiscard]] std::vector<bool> mispredictionMask(const std::vector<MicroOp>& trace,
                                                  PredictorConfig config);

} // namespace cpulab::microarch
