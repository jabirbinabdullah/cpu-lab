// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "InsideCpuPage.g.h"
#include "cpulab/viewmodel/InsideCpuViewModel.hpp"

#include <optional>
#include <utility>

namespace winrt::CpuLab::implementation {

struct InsideCpuPage : InsideCpuPageT<InsideCpuPage> {
    InsideCpuPage() = default;
    void InitializeComponent();

    void OnNavigatedTo(Microsoft::UI::Xaml::Navigation::NavigationEventArgs const& args);
    void OnNavigatedFrom(Microsoft::UI::Xaml::Navigation::NavigationEventArgs const& args);

    void OnTabChanged(Microsoft::UI::Xaml::Controls::SelectorBar const& sender,
                      Microsoft::UI::Xaml::Controls::SelectorBarSelectionChangedEventArgs const&);
    void OnFirst(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnPrevious(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnNext(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnLast(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnPlay(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnUseProgram(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnExampleProgram(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnUseReads(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnExampleReads(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnPresetSimple(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnPresetModern(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnKeepRunA(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnComparePresets(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnClearRunA(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);

  private:
    /// Redraws everything from the view model.
    void refresh();
    void drawOptions(cpulab::viewmodel::InsideCpuViewModel const& vm);
    void drawStats(cpulab::viewmodel::InsideCpuViewModel const& vm);
    /// The drop-down lists, presets and run A; redrawn only when the tab or a setting changes,
    /// so an open list is not closed while the model plays.
    void drawSettings(cpulab::viewmodel::InsideCpuViewModel const& vm);
    void drawCompare(cpulab::viewmodel::InsideCpuViewModel const& vm);
    void drawPipeline(cpulab::viewmodel::InsideCpuViewModel const& vm);
    void drawOutOfOrder(cpulab::viewmodel::InsideCpuViewModel const& vm);
    void drawBranches(cpulab::viewmodel::InsideCpuViewModel const& vm);
    void drawCache(cpulab::viewmodel::InsideCpuViewModel const& vm);
    void drawExplanation(cpulab::viewmodel::InsideCpuViewModel const& vm);
    /// Keeps the current cycle's column in view as the pipeline grows.
    void scrollToCycle(int cycle);
    void startPlaying();
    void stopPlaying();
    void showProblem(std::string const& message);

    bool ready_ = false; ///< false while the page fills its own controls
    /// What the settings lists were last drawn for.
    std::optional<std::pair<cpulab::viewmodel::InsideTab, cpulab::viewmodel::InsideSettings>>
        drawnSettings_;
    Microsoft::UI::Dispatching::DispatcherQueueTimer timer_{nullptr};
};

} // namespace winrt::CpuLab::implementation

namespace winrt::CpuLab::factory_implementation {

struct InsideCpuPage : InsideCpuPageT<InsideCpuPage, implementation::InsideCpuPage> {};

} // namespace winrt::CpuLab::factory_implementation
