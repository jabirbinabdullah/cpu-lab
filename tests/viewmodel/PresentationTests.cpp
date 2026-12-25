// SPDX-License-Identifier: GPL-2.0-only
// F-CLS1 (presentation mode) and the screen-text table that later versions translate (F-CLS4).
#include "cpulab/viewmodel/Presentation.hpp"
#include "cpulab/viewmodel/Text.hpp"

#include <gtest/gtest.h>
#include <set>
#include <string>

namespace cpulab::viewmodel {
namespace {

TEST(Presentation, DefaultsToOffAt150Percent) {
    const auto options = readPresentation("", "");
    EXPECT_FALSE(options.on);
    EXPECT_EQ(options.percent, 150);
    EXPECT_DOUBLE_EQ(presentationScale(options), 1.0);
}

TEST(Presentation, ReadsSavedValues) {
    const auto options = readPresentation("on", "175");
    EXPECT_TRUE(options.on);
    EXPECT_EQ(options.percent, 175);
    EXPECT_DOUBLE_EQ(presentationScale(options), 1.75);
}

TEST(Presentation, OddPercentagesSnapToAChoice) {
    EXPECT_EQ(readPresentation("on", "160").percent, 150);
    EXPECT_EQ(readPresentation("on", "190").percent, 200);
    EXPECT_EQ(readPresentation("on", "400").percent, 200);
    EXPECT_EQ(readPresentation("on", "100").percent, 125);
}

TEST(Presentation, BadSettingsGiveTheDefaults) {
    EXPECT_FALSE(readPresentation("yes", "150").on);
    EXPECT_FALSE(readPresentation("ON ", "150").on);
    EXPECT_EQ(readPresentation("on", "big").percent, 150);
    EXPECT_EQ(readPresentation("on", "150%").percent, 150);
    EXPECT_EQ(readPresentation("on", "-150").percent, 150);
    EXPECT_EQ(readPresentation("on", "99999999999999999999").percent, 150);
    EXPECT_EQ(readPresentation("on", "50").percent, 150);
}

TEST(Presentation, SavedTextReadsBack) {
    for (const int size : kPresentationSizes) {
        for (const bool on : {false, true}) {
            const auto options =
                readPresentation(presentationOnText(on), presentationPercentText(size));
            EXPECT_EQ(options.on, on);
            EXPECT_EQ(options.percent, size);
        }
    }
}

TEST(Presentation, OffAlwaysMeansNormalSize) {
    EXPECT_DOUBLE_EQ(presentationScale({false, 200}), 1.0);
    EXPECT_DOUBLE_EQ(presentationScale({true, 125}), 1.25);
}

TEST(ScreenText, EveryKeyIsUniqueAndHasEnglishText) {
    std::set<std::string> seen;
    for (const auto key : textKeys()) {
        EXPECT_TRUE(seen.insert(std::string(key)).second) << "duplicate key " << key;
        EXPECT_FALSE(text(key).empty()) << key;
        EXPECT_NE(text(key), key) << key;
    }
}

TEST(ScreenText, MissingIndonesianFallsBackToEnglish) {
    EXPECT_EQ(text("presentation.title", Language::Indonesian), text("presentation.title"));
}

TEST(ScreenText, UnknownKeyShowsTheKey) {
    EXPECT_EQ(text("no.such.key"), "no.such.key");
}

TEST(ScreenText, KeysTheAppUsesExist) {
    // The Windows app cannot be built here, so the keys it asks for are listed in this test.
    for (const auto* key :
         {"presentation.title", "presentation.on", "presentation.off", "presentation.tooltip",
          "presentation.size", "presentation.help", "predict.tab", "predict.help", "predict.target",
          "predict.guess", "predict.guessHint", "predict.button", "predict.resetScore",
          "session.save", "session.saveTooltip", "session.export", "session.exportTooltip",
          "session.fileType", "session.textType", "session.saved", "session.exported",
          "session.saveFailed", "session.exportFailed", "session.openFailed", "explain.tab",
          "explain.noNext", "explain.heading.address", "explain.heading.flags", "explain.noLast",
          // Inside the CPU page (F-UA4, F-UA6, F-UA8, F-UA11, F-UA12)
          "inside.runAKept", "inside.presetNow", "inside.compare.howTo", "inside.keepRunA",
          "inside.comparePresets", "inside.compare.intro", "inside.runA", "inside.runB",
          "inside.runBShort"}) {
        EXPECT_NE(text(key), key) << key;
    }
}

} // namespace
} // namespace cpulab::viewmodel
