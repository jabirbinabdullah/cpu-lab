// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "SettingsPage.g.h"

namespace winrt::CpuLab::implementation {

struct SettingsPage : SettingsPageT<SettingsPage> {
    SettingsPage() = default;
    void InitializeComponent();

    void
    OnThemeChanged(winrt::Windows::Foundation::IInspectable const& sender,
                   winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& args);
    void OnFontSizeChanged(
        winrt::Microsoft::UI::Xaml::Controls::NumberBox const& sender,
        winrt::Microsoft::UI::Xaml::Controls::NumberBoxValueChangedEventArgs const& args);
    void
    OnStartModeChanged(winrt::Windows::Foundation::IInspectable const& sender,
                       winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& args);

    void OnPresentationToggled(winrt::Windows::Foundation::IInspectable const& sender,
                               winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
    void OnPresentationSizeChanged(
        winrt::Windows::Foundation::IInspectable const& sender,
        winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& args);

  private:
    void saveSettings();
    /// Shows the saved presentation choice, after it changed here or anywhere else.
    void showPresentation();
    bool ready_ = false; ///< false while the controls are being filled, so no change is saved
};

} // namespace winrt::CpuLab::implementation

namespace winrt::CpuLab::factory_implementation {

struct SettingsPage : SettingsPageT<SettingsPage, implementation::SettingsPage> {};

} // namespace winrt::CpuLab::factory_implementation
