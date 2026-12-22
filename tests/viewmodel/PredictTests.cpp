// SPDX-License-Identifier: GPL-2.0-only
// Tests for "predict, then step" (requirement F-CLS7, version 1.1).
#include "cpulab/viewmodel/DebuggerViewModel.hpp"
#include "cpulab/viewmodel/Predict.hpp"
#include "cpulab/viewmodel/Text.hpp"

#include <algorithm>
#include <gtest/gtest.h>

namespace cpulab::viewmodel {
namespace {

std::unique_ptr<DebuggerViewModel> load(Mode mode, std::string_view source) {
    auto vm = DebuggerViewModel::create(mode);
    EXPECT_TRUE(vm.ok());
    auto d = std::move(vm).value();
    const auto r = d->loadSource(source);
    EXPECT_TRUE(r.ok) << r.message;
    return d;
}

std::string regValue(const DebuggerViewModel& vm, std::string_view name) {
    for (const auto& r : vm.registers()) {
        if (r.name == name) {
            return r.value;
        }
    }
    return {};
}

// F-CLS7: the list offers every register, then every flag, as the screen shows them.
TEST(Predict, TargetsAreRegistersThenFlags) {
    auto vm = load(Mode::X86_16, "mov ax, 5\n");
    const auto targets = predictionTargets(*vm);
    ASSERT_FALSE(targets.empty());
    EXPECT_EQ(targets.front().name, "AX");
    EXPECT_FALSE(targets.front().isFlag);
    const auto cf =
        std::find_if(targets.begin(), targets.end(), [](const auto& t) { return t.name == "CF"; });
    ASSERT_NE(cf, targets.end());
    EXPECT_TRUE(cf->isFlag);
    EXPECT_TRUE(std::is_partitioned(targets.begin(), targets.end(),
                                    [](const auto& t) { return !t.isFlag; }));
}

TEST(Predict, RightRegisterGuessCounts) {
    auto vm = load(Mode::X86_16, "mov ax, 5\nint 0x20\n");
    PredictionQuiz quiz;
    const auto out = quiz.stepAndCheck(*vm, "AX", "5");
    EXPECT_TRUE(out.checked);
    EXPECT_TRUE(out.matched);
    EXPECT_NE(out.message.find("0005"), std::string::npos) << out.message;
    EXPECT_EQ(quiz.right(), 1);
    EXPECT_EQ(quiz.tries(), 1);
    EXPECT_EQ(regValue(*vm, "AX"), "0005"); // it really stepped
}

TEST(Predict, WrongRegisterGuessShowsBothValues) {
    auto vm = load(Mode::X86_16, "mov ax, 5\nint 0x20\n");
    PredictionQuiz quiz;
    const auto out = quiz.stepAndCheck(*vm, "ax", "0x0004");
    EXPECT_TRUE(out.checked);
    EXPECT_FALSE(out.matched);
    EXPECT_NE(out.message.find("0004"), std::string::npos) << out.message;
    EXPECT_NE(out.message.find("0005"), std::string::npos) << out.message;
    EXPECT_EQ(quiz.right(), 0);
    EXPECT_EQ(quiz.tries(), 1);
}

// Like DEBUG, values are hex; a trailing h and a 0x prefix are both fine.
TEST(Predict, HexWithSuffixIsAccepted) {
    auto vm = load(Mode::X86_16, "mov ax, 0x1F\nint 0x20\n");
    PredictionQuiz quiz;
    EXPECT_TRUE(quiz.stepAndCheck(*vm, "AX", " 1fh ").matched);
}

// A bad guess is refused before anything runs, so the student can fix it and try again.
TEST(Predict, BadInputRunsNothing) {
    auto vm = load(Mode::X86_16, "mov ax, 5\nint 0x20\n");
    PredictionQuiz quiz;
    for (const auto& [target, guess] :
         std::vector<std::pair<std::string, std::string>>{{"AX", ""},
                                                          {"AX", "hello"},
                                                          {"AX", "10000"}, // too big for 16 bits
                                                          {"", "5"},
                                                          {"QQ", "5"},
                                                          {"CF", "maybe"}}) {
        const auto out = quiz.stepAndCheck(*vm, target, guess);
        EXPECT_FALSE(out.checked) << target << "=" << guess;
        EXPECT_FALSE(out.message.empty());
    }
    EXPECT_EQ(quiz.tries(), 0);
    EXPECT_EQ(regValue(*vm, "AX"), "0000"); // nothing ran
}

TEST(Predict, FlagsTakeWordsDigitsAndDebugText) {
    // 1 - 1 = 0: ZF becomes set, CF stays clear.
    for (const auto* guess : {"1", "set", "ZR", "zr", "on", "yes"}) {
        auto vm = load(Mode::X86_16, "mov ax, 1\nsub ax, 1\nint 0x20\n");
        ASSERT_TRUE(vm->step().ok);
        PredictionQuiz quiz;
        EXPECT_TRUE(quiz.stepAndCheck(*vm, "ZF", guess).matched) << guess;
    }
    for (const auto* guess : {"0", "clear", "NC", "off", "no"}) {
        auto vm = load(Mode::X86_16, "mov ax, 1\nsub ax, 1\nint 0x20\n");
        ASSERT_TRUE(vm->step().ok);
        PredictionQuiz quiz;
        EXPECT_TRUE(quiz.stepAndCheck(*vm, "CF", guess).matched) << guess;
    }
}

// DEBUG text for another flag is a mistake, not a guess of 0 or 1.
TEST(Predict, DebugTextOfAnotherFlagIsRefused) {
    auto vm = load(Mode::X86_16, "mov ax, 1\nint 0x20\n");
    PredictionQuiz quiz;
    EXPECT_FALSE(quiz.stepAndCheck(*vm, "ZF", "CY").checked);
}

TEST(Predict, WorksOnArm) {
    auto vm = load(Mode::Arm64, "mov x0, #7\nmov x8, #93\nsvc #0\n");
    PredictionQuiz quiz;
    EXPECT_TRUE(quiz.stepAndCheck(*vm, "X0", "7").matched);
    EXPECT_TRUE(quiz.stepAndCheck(*vm, "Z", "0").matched);
    EXPECT_EQ(quiz.right(), 2);
}

// When the step itself fails, nothing is counted and the step's own message is shown.
TEST(Predict, FailedStepIsNotCounted) {
    auto vm = DebuggerViewModel::create(Mode::X86_16);
    ASSERT_TRUE(vm.ok());
    PredictionQuiz quiz;
    const auto out = quiz.stepAndCheck(*vm.value(), "AX", "0");
    EXPECT_FALSE(out.checked);
    EXPECT_FALSE(out.message.empty());
    EXPECT_EQ(quiz.tries(), 0);
}

TEST(Predict, ScoreTextAndReset) {
    PredictionQuiz quiz;
    EXPECT_EQ(quiz.scoreText(), text("predict.score.none"));
    auto vm = load(Mode::X86_16, "mov ax, 5\nmov bx, 6\nint 0x20\n");
    (void)quiz.stepAndCheck(*vm, "AX", "5");
    (void)quiz.stepAndCheck(*vm, "BX", "7");
    EXPECT_EQ(quiz.scoreText(), fill(text("predict.score"), {"1", "2"}));
    quiz.resetScore();
    EXPECT_EQ(quiz.tries(), 0);
}

TEST(ScreenText, FillPutsValuesInPlace) {
    EXPECT_EQ(fill("{1} of {2}, {1}", {"a", "b"}), "a of b, a");
    EXPECT_EQ(fill("no slots", {"a"}), "no slots");
    EXPECT_EQ(fill("{3}", {"a"}), "{3}");
}

} // namespace
} // namespace cpulab::viewmodel
