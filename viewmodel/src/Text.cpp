// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/viewmodel/Text.hpp"

#include <array>

namespace cpulab::viewmodel {

namespace {

struct Entry {
    std::string_view key;
    std::string_view english;
    std::string_view indonesian; // empty until version 1.4 translates it
};

// Keep one key per line, grouped by screen. The Indonesian column stays empty for now.
constexpr std::array kTable = {
    // Presentation mode (F-CLS1)
    Entry{"presentation.title", "Presentation mode", ""},
    Entry{"presentation.on", "Presentation mode: on", ""},
    Entry{"presentation.off", "Presentation mode: off", ""},
    Entry{"presentation.tooltip", "Large text and strong contrast for a projector (Ctrl+Shift+P)",
          ""},
    Entry{"presentation.size", "Presentation text size", ""},
    Entry{"presentation.help",
          "Makes every page bigger and its text darker, for the back of the room. Turn it on or "
          "off here, with the Presentation mode button at the bottom of the menu, or with "
          "Ctrl+Shift+P. Menus that pop up keep their normal size.",
          ""},

    // Predict, then step (F-CLS7)
    Entry{"predict.tab", "Predict, then step", ""},
    Entry{"predict.help",
          "Pick a register or flag, type what it will be after the next instruction, then press "
          "Step and check. Register values are hex, as in DEBUG. For a flag, type 1 or 0, or "
          "DEBUG's words such as ZR and NZ.",
          ""},
    Entry{"predict.target", "Register or flag", ""},
    Entry{"predict.guess", "I expect", ""},
    Entry{"predict.guessHint", "for example 0005, or 1 for a flag", ""},
    Entry{"predict.button", "Step and check", ""},
    Entry{"predict.resetScore", "Reset score", ""},
    Entry{"predict.right", "Right: {1} is now {2}.", ""},
    Entry{"predict.wrong", "Not quite: you expected {1}, but {2} is now {3}.", ""},
    Entry{"predict.score.none", "No predictions yet.", ""},
    Entry{"predict.score", "Score: {1} right out of {2}.", ""},
    Entry{"predict.error.noTarget", "Pick a register or flag first.", ""},
    Entry{"predict.error.unknownTarget", "There is no register or flag called {1}.", ""},
    Entry{"predict.error.empty", "Type what you expect first. Nothing was run.", ""},
    Entry{"predict.error.hex",
          "Type the value in hex, for example 1F, 0x1F or 1Fh. Nothing was run.", ""},
    Entry{"predict.error.tooBig",
          "That is more than {1} can hold ({2} hex digits). Nothing was run.", ""},
    Entry{"predict.error.flag",
          "For {1}, type 1 or 0 (set or clear), or DEBUG's word for it. Nothing was run.", ""},
};

} // namespace

std::string_view text(std::string_view key, Language language) {
    for (const auto& entry : kTable) {
        if (entry.key == key) {
            if (language == Language::Indonesian && !entry.indonesian.empty()) {
                return entry.indonesian;
            }
            return entry.english;
        }
    }
    return key;
}

std::string fill(std::string_view pattern, std::initializer_list<std::string_view> values) {
    std::string out;
    out.reserve(pattern.size());
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        const auto close = pattern.find('}', i);
        if (pattern[i] == '{' && close != std::string_view::npos && close > i + 1) {
            const auto digits = pattern.substr(i + 1, close - i - 1);
            std::size_t n = 0;
            bool number = digits.size() <= 3;
            for (const char c : digits) {
                number = number && c >= '0' && c <= '9';
                n = n * 10 + static_cast<std::size_t>(c - '0');
            }
            if (number && n >= 1 && n <= values.size()) {
                out += *(values.begin() + (n - 1));
                i = close;
                continue;
            }
        }
        out += pattern[i];
    }
    return out;
}

std::vector<std::string_view> textKeys() {
    std::vector<std::string_view> keys;
    keys.reserve(kTable.size());
    for (const auto& entry : kTable) {
        keys.push_back(entry.key);
    }
    return keys;
}

} // namespace cpulab::viewmodel
