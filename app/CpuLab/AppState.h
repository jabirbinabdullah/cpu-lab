// SPDX-License-Identifier: GPL-2.0-only
// What the whole app shares: saved settings and the screen data (view models). Pages come and go
// as the user moves between them, but this lives for the whole session, so nothing is lost.
#pragma once

#include "cpulab/core/Types.hpp"
#include "cpulab/platform/Settings.hpp"
#include "cpulab/viewmodel/CpuInfoViewModel.hpp"
#include "cpulab/viewmodel/DebuggerViewModel.hpp"
#include "cpulab/viewmodel/InsideCpuViewModel.hpp"
#include "cpulab/viewmodel/InspectorViewModel.hpp"
#include "cpulab/viewmodel/Presentation.hpp"

#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace CpuLabApp {

enum class Theme { System, Light, Dark };

inline constexpr std::array<cpulab::Mode, 6> kAllModes = {
    cpulab::Mode::X86_16, cpulab::Mode::X86_32, cpulab::Mode::X86_64,
    cpulab::Mode::Arm32,  cpulab::Mode::Thumb,  cpulab::Mode::Arm64,
};

class AppState {
  public:
    static AppState& instance();

    AppState(const AppState&) = delete;
    AppState& operator=(const AppState&) = delete;

    /// The Debugger's data. Made on first use, in the CPU mode the user last picked.
    cpulab::viewmodel::DebuggerViewModel* debugger();
    cpulab::viewmodel::InspectorViewModel& inspector() noexcept { return inspector_; }
    /// The Inside the CPU page's data: the program, the options and the current step.
    cpulab::viewmodel::InsideCpuViewModel& insideCpu() noexcept { return insideCpu_; }
    /// Reads the real processor on first use.
    const cpulab::viewmodel::CpuInfoViewModel& cpuInfo();

    [[nodiscard]] Theme theme() const;
    void setTheme(Theme theme);
    [[nodiscard]] cpulab::Mode startMode() const;
    void setStartMode(cpulab::Mode mode);
    [[nodiscard]] double editorFontSize() const;
    void setEditorFontSize(double size);
    /// Presentation mode (F-CLS1): on or off, and how big.
    [[nodiscard]] cpulab::viewmodel::PresentationOptions presentation() const;
    /// Saves the choice in the settings and tells every listener, so the window and the
    /// Settings page show the same thing however it was changed.
    void setPresentation(cpulab::viewmodel::PresentationOptions options);
    [[nodiscard]] std::string setting(std::string_view key) const;
    void setSetting(std::string_view key, std::string_view value);

    /// Where the settings file lives, shown on the Settings page.
    [[nodiscard]] const std::filesystem::path& settingsPath() const noexcept {
        return settingsPath_;
    }

    /// Writes the settings file. Returns an empty string, or a sentence saying what went wrong.
    std::string save();

    /// The main window, for file dialogs. Set by MainWindow.
    HWND window = nullptr;
    /// Called when the theme setting changes, so the window can redraw. Set by MainWindow.
    std::function<void(Theme)> themeChanged;
    /// Called after presentation mode changes. The window and the Settings page add one each;
    /// each holds a weak reference, so a closed page does nothing.
    std::vector<std::function<void()>> presentationListeners;
    /// Text the DEBUG console has shown so far.
    std::string consoleLog;
    /// The file the Debugger's program came from, if any.
    std::filesystem::path debuggerFile;

  private:
    AppState();

    std::filesystem::path settingsPath_;
    cpulab::platform::Settings settings_;
    std::unique_ptr<cpulab::viewmodel::DebuggerViewModel> debugger_;
    cpulab::viewmodel::InspectorViewModel inspector_;
    cpulab::viewmodel::InsideCpuViewModel insideCpu_;
    std::unique_ptr<cpulab::viewmodel::CpuInfoViewModel> cpuInfo_;
};

} // namespace CpuLabApp
