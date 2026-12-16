// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "AboutPage.xaml.h"

#if __has_include("AboutPage.g.cpp")
#include "AboutPage.g.cpp"
#endif

#include "Ui.h"

#include <filesystem>
#include <string>

namespace winrt::CpuLab::implementation {

namespace ui = CpuLabApp::ui;

namespace {

// LICENSE and THIRD-PARTY-NOTICES.md are copied beside CpuLab.exe, in the app folder and inside
// the installer package alike.
hstring textBesideApp(wchar_t const* name) {
    std::wstring exe(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length =
            GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
        if (length == 0) {
            return L"The file could not be found.";
        }
        if (length < exe.size()) {
            exe.resize(length);
            break;
        }
        exe.resize(exe.size() * 2);
    }
    const auto path = std::filesystem::path(exe).parent_path() / name;
    std::string error;
    const auto bytes = ui::readFile(path, error);
    if (!bytes) {
        return hstring(path.wstring()) + L"\n" + ui::wide(error);
    }
    return ui::wide(std::string(bytes->begin(), bytes->end()));
}

} // namespace

void AboutPage::InitializeComponent() {
    AboutPageT<AboutPage>::InitializeComponent();
    VersionText().Text(ui::wide(std::string("Version ") + kVersion));
    LicenseText().Text(textBesideApp(L"LICENSE"));
    NoticesText().Text(textBesideApp(L"THIRD-PARTY-NOTICES.md"));
}

} // namespace winrt::CpuLab::implementation
