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
    void
    OnNavItemInvoked(Microsoft::UI::Xaml::Controls::NavigationView const& sender,
                     Microsoft::UI::Xaml::Controls::NavigationViewItemInvokedEventArgs const& args);
    void OnPresentationShortcut(
        Microsoft::UI::Xaml::Input::KeyboardAccelerator const& sender,
        Microsoft::UI::Xaml::Input::KeyboardAcceleratorInvokedEventArgs const& args);
    void OnZoomHostSizeChanged(Windows::Foundation::IInspectable const& sender,
                               Microsoft::UI::Xaml::SizeChangedEventArgs const& args);

  private:
    void applyTheme(CpuLabApp::Theme theme);
    void updateCaptionButtons();
    void restoreSize();
    void rememberSize();

    bool highContrastOn();

    // Presentation mode (F-CLS1).
    void togglePresentation();
    void applyPresentation();
    void applyZoom();
    void updateBackground();
    void refreshThemeResources();
    /// Stronger text and border colours for light and dark, added to the app's resources while
    /// presentation mode is on. Windows contrast themes are left alone: they are stronger still.
    Microsoft::UI::Xaml::ResourceDictionary contrastColours_{nullptr};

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
