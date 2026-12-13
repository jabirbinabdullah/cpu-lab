// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "Ui.h"

namespace CpuLabApp::ui {

namespace xaml = winrt::Microsoft::UI::Xaml;

winrt::hstring wide(std::string_view utf8) {
    return winrt::to_hstring(utf8);
}

std::string narrow(winrt::hstring const& text) {
    return winrt::to_string(text);
}

xaml::Style style(wchar_t const* key) {
    auto resources = xaml::Application::Current().Resources();
    const auto boxedKey = winrt::box_value(winrt::hstring{key});
    if (resources.HasKey(boxedKey)) {
        return resources.Lookup(boxedKey).as<xaml::Style>();
    }
    return nullptr;
}

xaml::Controls::TextBlock text(std::string_view value, wchar_t const* styleKey) {
    xaml::Controls::TextBlock block;
    if (auto s = style(styleKey)) {
        block.Style(s);
    }
    block.Text(wide(value));
    return block;
}

xaml::Controls::Grid row(std::initializer_list<double> widths) {
    xaml::Controls::Grid grid;
    grid.ColumnSpacing(8);
    for (const double width : widths) {
        xaml::Controls::ColumnDefinition column;
        column.Width(width > 0
                         ? xaml::GridLengthHelper::FromPixels(width)
                         : xaml::GridLengthHelper::FromValueAndType(1.0, xaml::GridUnitType::Star));
        grid.ColumnDefinitions().Append(column);
    }
    return grid;
}

void place(xaml::Controls::Grid const& grid, xaml::FrameworkElement const& element, int column) {
    xaml::Controls::Grid::SetColumn(element, column);
    grid.Children().Append(element);
}

void setAccessibleName(xaml::DependencyObject const& element, std::string_view name) {
    xaml::Automation::AutomationProperties::SetName(element, wide(name));
}

namespace {

std::vector<COMDLG_FILTERSPEC> toSpecs(std::vector<FileFilter> const& filters) {
    std::vector<COMDLG_FILTERSPEC> specs;
    specs.reserve(filters.size());
    for (auto const& [name, pattern] : filters) {
        specs.push_back({name.c_str(), pattern.c_str()});
    }
    return specs;
}

std::optional<std::filesystem::path> resultPath(IFileDialog* dialog) {
    winrt::com_ptr<IShellItem> item;
    winrt::check_hresult(dialog->GetResult(item.put()));
    PWSTR raw = nullptr;
    winrt::check_hresult(item->GetDisplayName(SIGDN_FILESYSPATH, &raw));
    std::filesystem::path path{raw};
    CoTaskMemFree(raw);
    return path;
}

bool cancelled(HRESULT hr) {
    return hr == HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

} // namespace

std::optional<std::filesystem::path> pickOpenFile(HWND owner,
                                                  std::vector<FileFilter> const& filters) {
    auto dialog = winrt::create_instance<IFileOpenDialog>(CLSID_FileOpenDialog);
    DWORD options = 0;
    winrt::check_hresult(dialog->GetOptions(&options));
    winrt::check_hresult(dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST));
    const auto specs = toSpecs(filters);
    if (!specs.empty()) {
        winrt::check_hresult(dialog->SetFileTypes(static_cast<UINT>(specs.size()), specs.data()));
    }
    const HRESULT hr = dialog->Show(owner);
    if (cancelled(hr)) {
        return std::nullopt;
    }
    winrt::check_hresult(hr);
    return resultPath(dialog.get());
}

std::optional<std::filesystem::path> pickSaveFile(HWND owner,
                                                  std::vector<FileFilter> const& filters,
                                                  std::wstring const& defaultExtension,
                                                  std::wstring const& suggestedName) {
    auto dialog = winrt::create_instance<IFileSaveDialog>(CLSID_FileSaveDialog);
    DWORD options = 0;
    winrt::check_hresult(dialog->GetOptions(&options));
    winrt::check_hresult(dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT));
    const auto specs = toSpecs(filters);
    if (!specs.empty()) {
        winrt::check_hresult(dialog->SetFileTypes(static_cast<UINT>(specs.size()), specs.data()));
    }
    winrt::check_hresult(dialog->SetDefaultExtension(defaultExtension.c_str()));
    winrt::check_hresult(dialog->SetFileName(suggestedName.c_str()));
    const HRESULT hr = dialog->Show(owner);
    if (cancelled(hr)) {
        return std::nullopt;
    }
    winrt::check_hresult(hr);
    return resultPath(dialog.get());
}

std::optional<std::vector<std::uint8_t>> readFile(std::filesystem::path const& path,
                                                  std::string& error) {
    constexpr std::uintmax_t kMaxBytes = 256ull * 1024 * 1024;
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) {
        error = "The file could not be read: " + ec.message();
        return std::nullopt;
    }
    if (size > kMaxBytes) {
        error = "The file is larger than 256 MB, which CPU Lab does not open.";
        return std::nullopt;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "The file could not be opened. It may be in use or protected.";
        return std::nullopt;
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!bytes.empty() && !in.read(reinterpret_cast<char*>(bytes.data()),
                                   static_cast<std::streamsize>(bytes.size()))) {
        error = "The file could not be read to the end.";
        return std::nullopt;
    }
    return bytes;
}

bool writeFile(std::filesystem::path const& path, std::string_view bytes, std::string& error) {
    // Write to a temporary file next to the target, then replace the target in one step, so a
    // full disk or a crash halfway through never leaves the student's program half saved.
    auto temp = path;
    temp += L".cpulab-saving";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "The file could not be created. The folder may be read-only.";
            return false;
        }
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!out.flush()) {
            out.close();
            std::error_code ignored;
            std::filesystem::remove(temp, ignored);
            error = "The file could not be written. The disk may be full.";
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temp, path, ec); // replaces an existing file (MoveFileExW)
    if (ec) {
        std::error_code ignored;
        std::filesystem::remove(temp, ignored);
        error = "The file could not be saved: " + ec.message();
        return false;
    }
    return true;
}

} // namespace CpuLabApp::ui
