// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/viewmodel/Presentation.hpp"

#include <charconv>
#include <cstdlib>

namespace cpulab::viewmodel {

int nearestPresentationSize(int percent) {
    int best = kPresentationSizes.front();
    for (const int size : kPresentationSizes) {
        if (std::abs(size - percent) < std::abs(best - percent)) {
            best = size;
        }
    }
    return best;
}

PresentationOptions readPresentation(std::string_view on, std::string_view percent) {
    PresentationOptions options;
    options.on = on == "on";
    int value = 0;
    const auto [ptr, ec] = std::from_chars(percent.data(), percent.data() + percent.size(), value);
    if (ec == std::errc{} && ptr == percent.data() + percent.size() && value >= 100 &&
        value <= 400) {
        options.percent = nearestPresentationSize(value);
    }
    return options;
}

std::string presentationOnText(bool on) {
    return on ? "on" : "off";
}

std::string presentationPercentText(int percent) {
    return std::to_string(nearestPresentationSize(percent));
}

double presentationScale(const PresentationOptions& options) {
    return options.on ? static_cast<double>(nearestPresentationSize(options.percent)) / 100.0 : 1.0;
}

} // namespace cpulab::viewmodel
