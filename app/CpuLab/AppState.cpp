// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "AppState.h"

#include <charconv>

namespace CpuLabApp {

using cpulab::Mode;

AppState& AppState::instance() {
    static AppState state;
    return state;
}

AppState::AppState()
    : settingsPath_(cpulab::platform::Settings::defaultPath()),
      settings_(cpulab::platform::Settings::load(settingsPath_)) {}

cpulab::viewmodel::DebuggerViewModel* AppState::debugger() {
    if (!debugger_) {
        auto created = cpulab::viewmodel::DebuggerViewModel::create(startMode());
        if (!created) {
            created = cpulab::viewmodel::DebuggerViewModel::create(Mode::X86_16);
        }
        if (created) {
            debugger_ = std::move(created).value();
        }
    }
    return debugger_.get();
}

const cpulab::viewmodel::CpuInfoViewModel& AppState::cpuInfo() {
    if (!cpuInfo_) {
        cpuInfo_ = std::make_unique<cpulab::viewmodel::CpuInfoViewModel>();
    }
    return *cpuInfo_;
}

Theme AppState::theme() const {
    const auto value = settings_.get("theme", "system");
    if (value == "light") {
        return Theme::Light;
    }
    if (value == "dark") {
        return Theme::Dark;
    }
    return Theme::System;
}

void AppState::setTheme(Theme theme) {
    settings_.set("theme", theme == Theme::Light  ? "light"
                           : theme == Theme::Dark ? "dark"
                                                  : "system");
    if (themeChanged) {
        themeChanged(theme);
    }
}

Mode AppState::startMode() const {
    const auto value = settings_.get("mode", "x86-16");
    for (const Mode mode : kAllModes) {
        if (cpulab::modeName(mode) == value) {
            return mode;
        }
    }
    return Mode::X86_16;
}

void AppState::setStartMode(Mode mode) {
    settings_.set("mode", cpulab::modeName(mode));
}

double AppState::editorFontSize() const {
    const auto value = settings_.get("editorFontSize", "14");
    int size = 14;
    const auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), size);
    (void)ptr;
    if (ec != std::errc{} || size < 8 || size > 40) {
        size = 14;
    }
    return static_cast<double>(size);
}

void AppState::setEditorFontSize(double size) {
    settings_.set("editorFontSize", std::to_string(static_cast<int>(size)));
}

cpulab::viewmodel::PresentationOptions AppState::presentation() const {
    return cpulab::viewmodel::readPresentation(settings_.get("presentation", "off"),
                                               settings_.get("presentationSize", "150"));
}

void AppState::setPresentation(cpulab::viewmodel::PresentationOptions options) {
    settings_.set("presentation", cpulab::viewmodel::presentationOnText(options.on));
    settings_.set("presentationSize", cpulab::viewmodel::presentationPercentText(options.percent));
    const auto listeners = presentationListeners; // a listener may add another while we loop
    for (const auto& listener : listeners) {
        if (listener) {
            listener();
        }
    }
}

std::string AppState::setting(std::string_view key) const {
    return settings_.get(key);
}

void AppState::setSetting(std::string_view key, std::string_view value) {
    settings_.set(key, value);
}

std::string AppState::save() {
    const auto status = settings_.save(settingsPath_);
    if (!status) {
        return "Settings could not be saved: " + status.error();
    }
    return {};
}

} // namespace CpuLabApp
