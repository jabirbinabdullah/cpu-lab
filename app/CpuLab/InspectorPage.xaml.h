// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "InspectorPage.g.h"
#include "cpulab/viewmodel/InspectorViewModel.hpp"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace winrt::CpuLab::implementation {

struct InspectorPage : InspectorPageT<InspectorPage> {
    InspectorPage() = default;
    void InitializeComponent();

    void OnOpen(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnFileDragOver(IInspectable const&, Microsoft::UI::Xaml::DragEventArgs const& args);
    fire_and_forget OnFileDrop(IInspectable const&, Microsoft::UI::Xaml::DragEventArgs const& args);
    void OnOffsetItemClick(IInspectable const&,
                           Microsoft::UI::Xaml::Controls::ItemClickEventArgs const& args);
    void OnStringClick(IInspectable const&,
                       Microsoft::UI::Xaml::Controls::ItemClickEventArgs const& args);
    void OnStringFilterChanged(IInspectable const&,
                               Microsoft::UI::Xaml::Controls::TextChangedEventArgs const&);
    void OnHexGo(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnHexPrevious(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnHexNext(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnHexOffsetKeyDown(IInspectable const&,
                            Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);
    void OnSearch(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OnSearchKeyDown(IInspectable const&,
                         Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);
    void
    OnFindShortcut(Microsoft::UI::Xaml::Input::KeyboardAccelerator const&,
                   Microsoft::UI::Xaml::Input::KeyboardAcceleratorInvokedEventArgs const& args);

  private:
    /// Reads and examines the file on a background thread, so a large file never freezes the
    /// window (Windows App SDK guidance: keep the UI thread free).
    fire_and_forget openPath(std::filesystem::path path);
    void drawAll();
    void drawSummary();
    void drawLayout();
    void drawEntropy();
    void drawHeader();
    void drawSections();
    void drawEmbedded();
    void drawStrings();
    void showBytesAt(std::uint64_t offset, bool switchTab);
    bool opening_ = false;
    void showTypedOffset();
    void search();
    void showProblem(wchar_t const* title, winrt::hstring const& message);

    std::vector<cpulab::viewmodel::StringRow> strings_; ///< every string in the open file
    std::vector<std::uint64_t> stringOffsets_;          ///< file offset of each row in StringList
    std::uint64_t hexStart_ = 0;
};

} // namespace winrt::CpuLab::implementation

namespace winrt::CpuLab::factory_implementation {

struct InspectorPage : InspectorPageT<InspectorPage, implementation::InspectorPage> {};

} // namespace winrt::CpuLab::factory_implementation
