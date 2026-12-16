// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "MainWindow.xaml.h"

#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "AboutPage.xaml.h"
#include "CpuInfoPage.xaml.h"
#include "DebuggerPage.xaml.h"
#include "InsideCpuPage.xaml.h"
#include "InspectorPage.xaml.h"
#include "SettingsPage.xaml.h"
#include "resource.h"

#include <charconv>

namespace winrt::CpuLab::implementation {

using namespace Microsoft::UI::Xaml;
using CpuLabApp::AppState;
using CpuLabApp::Theme;

void MainWindow::InitializeComponent() {
    MainWindowT<MainWindow>::InitializeComponent();

    auto& state = AppState::instance();
    state.window = Microsoft::UI::GetWindowFromWindowId(AppWindow().Id());

    // Draw our own title bar, so the app name and Mica run edge to edge.
    ExtendsContentIntoTitleBar(true);
    SetTitleBar(AppTitleBar());

    // The icon from CpuLab.rc, for the title bar, taskbar and Alt+Tab.
    if (auto icon =
            static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APPICON),
                                          IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED))) {
        AppWindow().SetIcon(Microsoft::UI::GetIconIdFromIcon(icon));
    }

    restoreSize();

    state.themeChanged = [weak = get_weak()](Theme theme) {
        if (auto self = weak.get()) {
            self->applyTheme(theme);
        }
    };
    applyTheme(state.theme());
    RootGrid().ActualThemeChanged([weak = get_weak()](auto&&, auto&&) {
        if (auto self = weak.get()) {
            self->updateCaptionButtons();
        }
    });
    // Windows sends this when a contrast theme is turned on or off. It comes on a background
    // thread, so hop back to the window's thread first. If Windows refuses the event, CPU Lab
    // still starts; the title bar buttons then follow the theme at the next restart.
    try {
        uiSettings_ = Windows::UI::ViewManagement::UISettings();
        colorsRevoker_ =
            uiSettings_.ColorValuesChanged(auto_revoke, [weak = get_weak()](auto&&, auto&&) {
                if (auto self = weak.get()) {
                    self->DispatcherQueue().TryEnqueue([weak] {
                        if (auto again = weak.get()) {
                            again->updateCaptionButtons();
                        }
                    });
                }
            });
    } catch (hresult_error const&) {
        colorsRevoker_ = {};
    }

    Closed([weak = get_weak()](auto&&, auto&&) {
        if (auto self = weak.get()) {
            self->rememberSize();
            self->colorsRevoker_.revoke();
        }
        auto& s = AppState::instance();
        s.themeChanged = nullptr;
        s.window = nullptr;
        (void)s.save();
    });

    NavView().SelectedItem(NavView().MenuItems().GetAt(0));
}

void MainWindow::OnNavSelectionChanged(
    Controls::NavigationView const&,
    Controls::NavigationViewSelectionChangedEventArgs const& args) {
    if (args.IsSettingsSelected()) {
        ContentFrame().Navigate(xaml_typename<CpuLab::SettingsPage>());
        return;
    }
    const auto container = args.SelectedItemContainer();
    if (!container) {
        return;
    }
    const auto tag = unbox_value_or<hstring>(container.Tag(), L"");
    if (tag == L"debugger") {
        ContentFrame().Navigate(xaml_typename<CpuLab::DebuggerPage>());
    } else if (tag == L"inspector") {
        ContentFrame().Navigate(xaml_typename<CpuLab::InspectorPage>());
    } else if (tag == L"insidecpu") {
        ContentFrame().Navigate(xaml_typename<CpuLab::InsideCpuPage>());
    } else if (tag == L"cpuinfo") {
        ContentFrame().Navigate(xaml_typename<CpuLab::CpuInfoPage>());
    } else if (tag == L"about") {
        ContentFrame().Navigate(xaml_typename<CpuLab::AboutPage>());
    }
}

void MainWindow::applyTheme(Theme theme) {
    RootGrid().RequestedTheme(theme == Theme::Light  ? ElementTheme::Light
                              : theme == Theme::Dark ? ElementTheme::Dark
                                                     : ElementTheme::Default);
    updateCaptionButtons();
}

bool MainWindow::highContrastOn() {
    try {
        if (!accessibility_) {
            accessibility_ = Windows::UI::ViewManagement::AccessibilitySettings();
        }
        return accessibility_.HighContrast();
    } catch (hresult_error const&) {
        return false; // cannot tell; the app's own colours are the safe default
    }
}

void MainWindow::updateCaptionButtons() {
    // With our own title bar, the minimise/maximise/close glyphs must match the theme by hand.
    auto bar = AppWindow().TitleBar();
    if (highContrastOn()) {
        // A contrast theme picks its own colours; ours could make the buttons unreadable.
        bar.ButtonForegroundColor(nullptr);
        bar.ButtonHoverForegroundColor(nullptr);
        bar.ButtonPressedForegroundColor(nullptr);
        bar.ButtonBackgroundColor(nullptr);
        bar.ButtonInactiveBackgroundColor(nullptr);
        return;
    }
    const bool dark = RootGrid().ActualTheme() == ElementTheme::Dark;
    const auto foreground = dark ? Microsoft::UI::Colors::White() : Microsoft::UI::Colors::Black();
    bar.ButtonForegroundColor(foreground);
    bar.ButtonHoverForegroundColor(foreground);
    bar.ButtonPressedForegroundColor(foreground);
    bar.ButtonBackgroundColor(Microsoft::UI::Colors::Transparent());
    bar.ButtonInactiveBackgroundColor(Microsoft::UI::Colors::Transparent());
}

namespace {

int readInt(std::string const& text, int fallback) {
    int value = fallback;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    (void)ptr;
    return ec == std::errc{} ? value : fallback;
}

} // namespace

void MainWindow::restoreSize() {
    // Sizes are kept in device-independent pixels, so they look the same at any display scale.
    auto& state = AppState::instance();
    const int width = std::clamp(readInt(state.setting("window.width"), 1360), 800, 7680);
    const int height = std::clamp(readInt(state.setting("window.height"), 860), 560, 4320);
    const double scale = static_cast<double>(GetDpiForWindow(state.window)) / 96.0;
    AppWindow().Resize({static_cast<int32_t>(width * scale), static_cast<int32_t>(height * scale)});
}

void MainWindow::rememberSize() {
    auto& state = AppState::instance();
    if (!state.window || IsZoomed(state.window) || IsIconic(state.window)) {
        return;
    }
    const double scale = static_cast<double>(GetDpiForWindow(state.window)) / 96.0;
    const auto size = AppWindow().Size();
    state.setSetting("window.width", std::to_string(static_cast<int>(size.Width / scale)));
    state.setSetting("window.height", std::to_string(static_cast<int>(size.Height / scale)));
}

} // namespace winrt::CpuLab::implementation
