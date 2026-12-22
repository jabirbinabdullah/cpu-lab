// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/viewmodel/Predict.hpp"

#include "cpulab/core/NumberTools.hpp"
#include "cpulab/core/RegisterSet.hpp"
#include "cpulab/viewmodel/Text.hpp"

#include <algorithm>
#include <cctype>
#include <optional>

namespace cpulab::viewmodel {

namespace {

std::string upper(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return out;
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.remove_prefix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.remove_suffix(1);
    }
    return s;
}

std::optional<PredictTarget> findTarget(const DebuggerViewModel& vm, std::string_view name) {
    const std::string wanted = upper(trim(name));
    for (auto& t : predictionTargets(vm)) {
        if (upper(t.name) == wanted) {
            return t;
        }
    }
    return std::nullopt;
}

std::optional<bool> parseFlagGuess(std::string_view symbol, std::string_view guess) {
    const std::string g = upper(trim(guess));
    if (g == "1" || g == "SET" || g == "ON" || g == "YES") {
        return true;
    }
    if (g == "0" || g == "CLEAR" || g == "OFF" || g == "NO") {
        return false;
    }
    if (const auto words = debugFlagText(symbol)) {
        if (g == words->set) {
            return true;
        }
        if (g == words->clear) {
            return false;
        }
    }
    return std::nullopt;
}

std::string flagText(std::string_view symbol, bool set) {
    std::string out = set ? "1" : "0";
    if (const auto words = debugFlagText(symbol)) {
        out += " (";
        out += set ? words->set : words->clear;
        out += ")";
    }
    return out;
}

PredictOutcome refused(std::string message) {
    return {false, false, std::move(message)};
}

} // namespace

std::vector<PredictTarget> predictionTargets(const DebuggerViewModel& vm) {
    std::vector<PredictTarget> targets;
    for (const auto& r : vm.registers()) {
        targets.push_back({r.name, false, r.bits});
    }
    for (const auto& f : vm.flags()) {
        targets.push_back({f.symbol, true, 1});
    }
    return targets;
}

PredictOutcome PredictionQuiz::stepAndCheck(DebuggerViewModel& vm, std::string_view targetName,
                                            std::string_view guess) {
    if (trim(targetName).empty()) {
        return refused(std::string(text("predict.error.noTarget")));
    }
    const auto target = findTarget(vm, targetName);
    if (!target) {
        return refused(fill(text("predict.error.unknownTarget"), {trim(targetName)}));
    }
    if (trim(guess).empty()) {
        return refused(std::string(text("predict.error.empty")));
    }

    std::uint64_t expectedValue = 0;
    bool expectedFlag = false;
    if (target->isFlag) {
        const auto parsed = parseFlagGuess(target->name, guess);
        if (!parsed) {
            return refused(fill(text("predict.error.flag"), {target->name}));
        }
        expectedFlag = *parsed;
    } else {
        const auto parsed = parseHex(trim(guess));
        if (!parsed) {
            return refused(std::string(text("predict.error.hex")));
        }
        const unsigned digits = std::max(1U, target->bits / 4);
        if (target->bits < 64 && *parsed >> target->bits != 0) {
            return refused(
                fill(text("predict.error.tooBig"), {target->name, std::to_string(digits)}));
        }
        expectedValue = *parsed;
    }

    const auto before = vm.instructionsRun();
    const auto stepped = vm.step();
    if (!stepped.ok || vm.instructionsRun() == before) { // failed, or there was nothing to run
        return refused(stepped.message);
    }

    PredictOutcome out;
    out.checked = true;
    if (target->isFlag) {
        const auto flags = vm.flags();
        const auto it = std::find_if(flags.begin(), flags.end(),
                                     [&](const FlagRow& f) { return f.symbol == target->name; });
        const bool actual = it != flags.end() && it->set;
        out.matched = actual == expectedFlag;
        out.message =
            out.matched
                ? fill(text("predict.right"), {target->name, flagText(target->name, actual)})
                : fill(text("predict.wrong"), {flagText(target->name, expectedFlag), target->name,
                                               flagText(target->name, actual)});
    } else {
        const unsigned digits = std::max(1U, target->bits / 4);
        std::string actualText;
        for (const auto& r : vm.registers()) {
            if (r.name == target->name) {
                actualText = r.value;
            }
        }
        const auto actual = parseHex(actualText);
        out.matched = actual && *actual == expectedValue;
        out.message = out.matched ? fill(text("predict.right"), {target->name, actualText})
                                  : fill(text("predict.wrong"),
                                         {toHex(expectedValue, digits), target->name, actualText});
    }
    ++tries_;
    if (out.matched) {
        ++right_;
    }
    return out;
}

std::string PredictionQuiz::scoreText() const {
    if (tries_ == 0) {
        return std::string(text("predict.score.none"));
    }
    return fill(text("predict.score"), {std::to_string(right_), std::to_string(tries_)});
}

} // namespace cpulab::viewmodel
