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

    // Tells us when the user turns a Windows contrast theme on or off (Q6).
    Windows::UI::ViewManagement::AccessibilitySettings accessibility_;
    Windows::UI::ViewManagement::AccessibilitySettings::HighContrastChanged_revoker
        contrastRevoker_;
};

} // namespace winrt::CpuLab::implementation

namespace winrt::CpuLab::factory_implementation {

struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow> {};

} // namespace winrt::CpuLab::factory_implementation
