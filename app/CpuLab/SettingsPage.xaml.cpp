// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "SettingsPage.xaml.h"

#if __has_include("SettingsPage.g.cpp")
#include "SettingsPage.g.cpp"
#endif

#include "AppState.h"
#include "Ui.h"
#include "cpulab/viewmodel/Presentation.hpp"
#include "cpulab/viewmodel/Text.hpp"

#include <algorithm>
#include <cmath>

namespace winrt::CpuLab::implementation {

namespace ui = CpuLabApp::ui;
using CpuLabApp::AppState;
using CpuLabApp::kAllModes;
using CpuLabApp::Theme;
using namespace Microsoft::UI::Xaml::Controls;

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

    SettingsFileText().Text(L"Settings file: " + hstring(state.settingsPath().wstring()));

    using cpulab::viewmodel::text;
    PresentationTitle().Text(ui::wide(text("presentation.title")));
    PresentationSwitch().Header(box_value(ui::wide(text("presentation.title"))));
    PresentationSizeBox().Header(box_value(ui::wide(text("presentation.size"))));
    PresentationHelp().Text(ui::wide(text("presentation.help")));
    for (const int size : cpulab::viewmodel::kPresentationSizes) {
        PresentationSizeBox().Items().Append(box_value(hstring(std::to_wstring(size) + L"%")));
    }
    showPresentation();
    state.presentationListeners.push_back([weak = get_weak()] {
        if (auto self = weak.get()) {
            self->showPresentation();
        }
    });
    ready_ = true;
}

void SettingsPage::showPresentation() {
    const bool wasReady = ready_;
    ready_ = false; // setting the controls below must not count as the user changing them
    const auto options = AppState::instance().presentation();
    PresentationSwitch().IsOn(options.on);
    const auto& sizes = cpulab::viewmodel::kPresentationSizes;
    const auto found = std::find(sizes.begin(), sizes.end(), options.percent);
    PresentationSizeBox().SelectedIndex(
        found == sizes.end() ? 1 : static_cast<int32_t>(found - sizes.begin()));
    ready_ = wasReady;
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

void SettingsPage::OnPresentationToggled(Windows::Foundation::IInspectable const&,
                                         Microsoft::UI::Xaml::RoutedEventArgs const&) {
    if (!ready_) {
        return;
    }
    auto& state = AppState::instance();
    auto options = state.presentation();
    if (options.on == PresentationSwitch().IsOn()) {
        return;
    }
    options.on = PresentationSwitch().IsOn();
    state.setPresentation(options);
    saveSettings();
}

void SettingsPage::OnPresentationSizeChanged(Windows::Foundation::IInspectable const&,
                                             SelectionChangedEventArgs const&) {
    const int index = PresentationSizeBox().SelectedIndex();
    const auto& sizes = cpulab::viewmodel::kPresentationSizes;
    if (!ready_ || index < 0 || static_cast<std::size_t>(index) >= sizes.size()) {
        return;
    }
    auto& state = AppState::instance();
    auto options = state.presentation();
    options.percent = sizes[static_cast<std::size_t>(index)];
    state.setPresentation(options);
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
