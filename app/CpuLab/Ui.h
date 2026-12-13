// SPDX-License-Identifier: GPL-2.0-only
// Small helpers every page uses: text conversion, shared styles and file dialogs.
#pragma once

#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CpuLabApp::ui {

/// UTF-8 (the view models) to UTF-16 (WinUI).
[[nodiscard]] winrt::hstring wide(std::string_view utf8);
/// UTF-16 (WinUI) to UTF-8.
[[nodiscard]] std::string narrow(winrt::hstring const& text);

/// A style defined in App.xaml. Styles use theme resources, so colours follow light, dark and
/// high contrast themes on their own.
[[nodiscard]] winrt::Microsoft::UI::Xaml::Style style(wchar_t const* key);

/// A TextBlock with one of the App.xaml styles ("CellText", "MonoText", "ChangedText", ...).
[[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::TextBlock text(std::string_view value,
                                                                   wchar_t const* styleKey);

/// A grid for one list row, with fixed column widths in pixels; 0 means "the rest of the space".
[[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::Grid row(std::initializer_list<double> widths);
/// Puts `element` into column `column` of `grid`.
void place(winrt::Microsoft::UI::Xaml::Controls::Grid const& grid,
           winrt::Microsoft::UI::Xaml::FrameworkElement const& element, int column);

/// The name a screen reader says for an element.
void setAccessibleName(winrt::Microsoft::UI::Xaml::DependencyObject const& element,
                       std::string_view name);

/// One row of a file dialog's type list: { L"Assembly source", L"*.asm;*.s" }.
using FileFilter = std::pair<std::wstring, std::wstring>;

/// The standard Windows Open dialog. Returns nothing if the user cancels.
[[nodiscard]] std::optional<std::filesystem::path>
pickOpenFile(HWND owner, std::vector<FileFilter> const& filters);
/// The standard Windows Save dialog. Returns nothing if the user cancels.
[[nodiscard]] std::optional<std::filesystem::path>
pickSaveFile(HWND owner, std::vector<FileFilter> const& filters,
             std::wstring const& defaultExtension, std::wstring const& suggestedName);

/// Reads a whole file (up to 256 MB). On failure returns nothing and fills `error`.
[[nodiscard]] std::optional<std::vector<std::uint8_t>> readFile(std::filesystem::path const& path,
                                                                std::string& error);
/// Writes a whole file. On failure returns false and fills `error`.
[[nodiscard]] bool writeFile(std::filesystem::path const& path, std::string_view bytes,
                             std::string& error);

} // namespace CpuLabApp::ui
