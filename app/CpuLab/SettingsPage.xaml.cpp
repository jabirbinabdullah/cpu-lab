// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "SettingsPage.xaml.h"

#if __has_include("SettingsPage.g.cpp")
#include "SettingsPage.g.cpp"
#endif

#include "AppState.h"
#include "Ui.h"

#include <algorithm>
#include <cmath>

namespace winrt::CpuLab::implementation {

namespace ui = CpuLabApp::ui;
using CpuLabApp::AppState;
using CpuLabApp::kAllModes;
using CpuLabApp::Theme;
using namespace Microsoft::UI::Xaml::Controls;

namespace {
constexpr char kVersion[] = "0.5.0";
}

void SettingsPage::InitializeComponent() {
    SettingsPageT<SettingsPage>::InitializeComponent();
    auto& state = AppState::instance();

    ThemeChoice().SelectedIndex(static_cast<int32_t>(state.theme()));
    FontSizeBox().Value(state.editorFontSize());
    for (const auto mode : kAllModes) {
        StartModeBox().Items().Append(box_value(ui::wide(cpulab::modeName(mode))));
    }
    const auto found = std::find(kAllModes.begin(), kAllModes.end(), state.startMode());
    StartModeBox().SelectedIndex(
        found == kAllModes.end() ? 0 : static_cast<int32_t>(found - kAllModes.begin()));

    VersionText().Text(ui::wide(std::string("CPU Lab ") + kVersion));
    SettingsFileText().Text(L"Settings file: " + hstring(state.settingsPath().wstring()));
    ready_ = true;
}

void SettingsPage::saveSettings() {
    const std::string problem = AppState::instance().save();
    SaveProblem().Message(ui::wide(problem));
    SaveProblem().IsOpen(!problem.empty());
}

void SettingsPage::OnThemeChanged(Windows::Foundation::IInspectable const&,
                                  SelectionChangedEventArgs const&) {
    const int index = ThemeChoice().SelectedIndex();
    if (!ready_ || index < 0 || index > 2) {
        return;
    }
    AppState::instance().setTheme(static_cast<Theme>(index));
    saveSettings();
}

void SettingsPage::OnFontSizeChanged(NumberBox const&, NumberBoxValueChangedEventArgs const& args) {
    if (!ready_) {
        return;
    }
    const double value = args.NewValue();
    if (std::isnan(value)) { // the user cleared the box: put the current size back
        FontSizeBox().Value(AppState::instance().editorFontSize());
        return;
    }
    AppState::instance().setEditorFontSize(std::round(value));
    FontSizeBox().Value(AppState::instance().editorFontSize()); // shows the clamped value
    saveSettings();
}

void SettingsPage::OnStartModeChanged(Windows::Foundation::IInspectable const&,
                                      SelectionChangedEventArgs const&) {
    const int index = StartModeBox().SelectedIndex();
    if (!ready_ || index < 0 || static_cast<std::size_t>(index) >= kAllModes.size()) {
        return;
    }
    AppState::instance().setStartMode(kAllModes[static_cast<std::size_t>(index)]);
    saveSettings();
}

} // namespace winrt::CpuLab::implementation
