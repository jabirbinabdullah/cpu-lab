// SPDX-License-Identifier: GPL-2.0-only
// "Predict, then step" (requirement F-CLS7): the student types what a register or flag will
// be after the next instruction, the Debugger steps, and the screen says whether it matched.
#pragma once

#include "cpulab/viewmodel/DebuggerViewModel.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace cpulab::viewmodel {

/// Something the student can predict: a register or a flag, as the Registers card names it.
struct PredictTarget {
    std::string name; ///< "AX", "CF", "X0", "Z"
    bool isFlag = false;
    unsigned bits = 0; ///< register width; 1 for a flag
};

/// Every register, then every flag, in the order the Registers card shows them.
[[nodiscard]] std::vector<PredictTarget> predictionTargets(const DebuggerViewModel& vm);

struct PredictOutcome {
    bool checked = false; ///< false when the guess was refused or the step failed
    bool matched = false;
    std::string message; ///< one plain sentence for the screen
};

/// Keeps the score while a class works through a program.
class PredictionQuiz {
  public:
    /// Checks the guess first, so a typing mistake runs nothing. Then steps once and compares.
    /// Register values are hex, as in DEBUG ("1F", "0x1F" or "1Fh"). Flags take 1/0, set/clear,
    /// on/off, yes/no, or DEBUG's words such as ZR and NZ.
    PredictOutcome stepAndCheck(DebuggerViewModel& vm, std::string_view target,
                                std::string_view guess);

    [[nodiscard]] int right() const noexcept { return right_; }
    [[nodiscard]] int tries() const noexcept { return tries_; }
    [[nodiscard]] std::string scoreText() const;
    /// Starts the count again, for example when a new program is loaded.
    void resetScore() noexcept { right_ = tries_ = 0; }

  private:
    int right_ = 0;
    int tries_ = 0;
};

} // namespace cpulab::viewmodel
