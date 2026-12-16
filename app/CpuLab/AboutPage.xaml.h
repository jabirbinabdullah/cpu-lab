// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "AboutPage.g.h"

namespace winrt::CpuLab::implementation {

// The version shown on the About page. Change it together with the other files listed in
// CLAUDE.md.
inline constexpr char kVersion[] = "0.8.0";

struct AboutPage : AboutPageT<AboutPage> {
    AboutPage() = default;
    void InitializeComponent();
};

} // namespace winrt::CpuLab::implementation

namespace winrt::CpuLab::factory_implementation {

struct AboutPage : AboutPageT<AboutPage, implementation::AboutPage> {};

} // namespace winrt::CpuLab::factory_implementation
