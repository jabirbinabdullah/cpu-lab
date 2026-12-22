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
    Entry{"presentation.tooltip",
          "Large text and strong contrast for a projector (Ctrl+Shift+P)", ""},
    Entry{"presentation.size", "Presentation text size", ""},
    Entry{"presentation.help",
          "Makes every page bigger and its text darker, for the back of the room. Turn it on or "
          "off here, with the Presentation mode button at the bottom of the menu, or with "
          "Ctrl+Shift+P. Menus that pop up keep their normal size.",
          ""},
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

std::vector<std::string_view> textKeys() {
    std::vector<std::string_view> keys;
    keys.reserve(kTable.size());
    for (const auto& entry : kTable) {
        keys.push_back(entry.key);
    }
    return keys;
}

} // namespace cpulab::viewmodel
