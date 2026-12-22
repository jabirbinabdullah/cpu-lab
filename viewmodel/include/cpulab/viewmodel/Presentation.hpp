// SPDX-License-Identifier: GPL-2.0-only
// Presentation mode (F-CLS1): one switch that makes every page larger and its colours stronger,
// for a projector. This file holds the rules; the app only applies the result.
#pragma once

#include <array>
#include <string>
#include <string_view>

namespace cpulab::viewmodel {

/// The sizes a teacher can pick, in percent of the normal size.
inline constexpr std::array<int, 4> kPresentationSizes = {125, 150, 175, 200};
inline constexpr int kDefaultPresentationSize = 150;

struct PresentationOptions {
    bool on = false;
    int percent = kDefaultPresentationSize;
};

/// Reads the two saved settings ("on"/"off" and a percentage). Anything unexpected gives the
/// defaults: off, and 150 percent. A percentage between the choices snaps to the nearest one.
[[nodiscard]] PresentationOptions readPresentation(std::string_view on, std::string_view percent);

/// The settings text for each value, the reverse of readPresentation.
[[nodiscard]] std::string presentationOnText(bool on);
[[nodiscard]] std::string presentationPercentText(int percent);

/// The nearest allowed size (125 to 200 percent).
[[nodiscard]] int nearestPresentationSize(int percent);

/// How much to enlarge the page: 1.0 when presentation mode is off.
[[nodiscard]] double presentationScale(const PresentationOptions& options);

} // namespace cpulab::viewmodel
