// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "AppState.h"
#include "MainWindow.g.h"

namespace winrt::CpuLab::implementation {

struct MainWindow : MainWindowT<MainWindow> {
    MainWindow() = default;
    void InitializeComponent();

    void OnNavSelectionChanged(
        Microsoft::UI::Xaml::Controls::NavigationView const& sender,
        Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs const& args);

  private:
    void applyTheme(CpuLabApp::Theme theme);
    void updateCaptionButtons();
    void restoreSize();
    void rememberSize();

    bool highContrastOn();

    // Tells us when the user turns a Windows contrast theme on or off (Q6). UISettings, not
    // AccessibilitySettings::HighContrastChanged: that event needs a UWP CoreWindow and throws
    // "Element not found" (0x80070490) in a desktop WinUI 3 app, which crashed CpuLab at startup.
    // Both are made inside try blocks, so a refusal from Windows can never stop CPU Lab starting.
    Windows::UI::ViewManagement::AccessibilitySettings accessibility_{nullptr};
    Windows::UI::ViewManagement::UISettings uiSettings_{nullptr};
    Windows::UI::ViewManagement::UISettings::ColorValuesChanged_revoker colorsRevoker_;
};

} // namespace winrt::CpuLab::implementation

namespace winrt::CpuLab::factory_implementation {

struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow> {};

} // namespace winrt::CpuLab::factory_implementation
