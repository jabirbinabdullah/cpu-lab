// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "DebuggerPage.g.h"
#include "cpulab/core/Types.hpp"
#include "cpulab/viewmodel/DebuggerViewModel.hpp"

#include <vector>

namespace winrt::CpuLab::implementation {

struct DebuggerPage : DebuggerPageT<DebuggerPage> {
    DebuggerPage() = default;
    void InitializeComponent();

    void OnNavigatedTo(Microsoft::UI::Xaml::Navigation::NavigationEventArgs const& args);

    fire_and_forget OnModeChanged(IInspectable const&,
                                  Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
    void OnAssemble(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnStep(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnBack(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnRun(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnReset(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnToggleBreakpoint(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnCodeDoubleTapped(IInspectable const&,
                            Microsoft::UI::Xaml::Input::DoubleTappedRoutedEventArgs const&);
    fire_and_forget OnExample(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    fire_and_forget OnCopyToSource(IInspectable const&,
                                   Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnOpen(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnSave(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnShortcut(Microsoft::UI::Xaml::Input::KeyboardAccelerator const& sender,
                    Microsoft::UI::Xaml::Input::KeyboardAcceleratorInvokedEventArgs const& args);
    void OnPreviewKey(IInspectable const&,
                      Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);
    void OnMemoryGo(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnMemoryProgram(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnMemoryAddressKeyDown(IInspectable const&,
                                Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const&);
    void OnConsoleKeyDown(IInspectable const&,
                          Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const&);

  private:
    /// Redraws every panel from the view model. `result` is the outcome of the last action.
    void refresh(cpulab::viewmodel::ActionResult const* result = nullptr);
    void showResult(cpulab::viewmodel::ActionResult const& result, wchar_t const* failTitle);
    void drawRegisters(cpulab::viewmodel::DebuggerViewModel const& vm);
    void drawFlags(cpulab::viewmodel::DebuggerViewModel const& vm);
    void drawCode(cpulab::viewmodel::DebuggerViewModel const& vm);
    void drawMemory(cpulab::viewmodel::DebuggerViewModel const& vm);
    void drawStack(cpulab::viewmodel::DebuggerViewModel const& vm);
    void drawAnatomy(cpulab::viewmodel::DebuggerViewModel const& vm);
    void drawConsole();
    void showMemoryAt(winrt::hstring const& text);
    void toggleSelectedBreakpoint();
    void announce(winrt::hstring const& text);

    bool ready_ = false;                         ///< false while the page fills its own controls
    std::vector<cpulab::Address> codeAddresses_; ///< address of each row in CodeList
    cpulab::Address memoryStart_ = 0;
};

} // namespace winrt::CpuLab::implementation

namespace winrt::CpuLab::factory_implementation {

struct DebuggerPage : DebuggerPageT<DebuggerPage, implementation::DebuggerPage> {};

} // namespace winrt::CpuLab::factory_implementation
