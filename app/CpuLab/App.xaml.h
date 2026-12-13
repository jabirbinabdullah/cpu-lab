// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "App.xaml.g.h"

namespace winrt::CpuLab::implementation {

struct App : AppT<App> {
    App();
    void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const& args);

  private:
    Microsoft::UI::Xaml::Window window_{nullptr};
};

} // namespace winrt::CpuLab::implementation
