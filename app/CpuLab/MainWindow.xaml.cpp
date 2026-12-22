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
#include "Ui.h"
#include "cpulab/viewmodel/Text.hpp"
#include "resource.h"

#include <charconv>
#include <limits>

namespace winrt::CpuLab::implementation {

using namespace Microsoft::UI::Xaml;
using CpuLabApp::AppState;
using CpuLabApp::Theme;

namespace {

void addBrush(ResourceDictionary const& colours, wchar_t const* key, uint32_t argb) {
    colours.Insert(box_value(hstring(key)),
                   Media::SolidColorBrush(Microsoft::UI::ColorHelper::FromArgb(
                       static_cast<uint8_t>(argb >> 24), static_cast<uint8_t>(argb >> 16),
                       static_cast<uint8_t>(argb >> 8), static_cast<uint8_t>(argb))));
}

/// Presentation mode's colours: near-black (or white) text, darker borders, solid cards.
ResourceDictionary makeContrastColours() {
    ResourceDictionary light;
    addBrush(light, L"TextFillColorPrimaryBrush", 0xFF000000);
    addBrush(light, L"TextFillColorSecondaryBrush", 0xE0000000);
    addBrush(light, L"TextFillColorTertiaryBrush", 0xC0000000);
    addBrush(light, L"CardStrokeColorDefaultBrush", 0x70000000);
    addBrush(light, L"ControlStrokeColorDefaultBrush", 0x80000000);
    addBrush(light, L"DividerStrokeColorDefaultBrush", 0x70000000);
    addBrush(light, L"CardBackgroundFillColorDefaultBrush", 0xFFFFFFFF);

    ResourceDictionary dark;
    addBrush(dark, L"TextFillColorPrimaryBrush", 0xFFFFFFFF);
    addBrush(dark, L"TextFillColorSecondaryBrush", 0xF0FFFFFF);
    addBrush(dark, L"TextFillColorTertiaryBrush", 0xD0FFFFFF);
    addBrush(dark, L"CardStrokeColorDefaultBrush", 0x80FFFFFF);
    addBrush(dark, L"ControlStrokeColorDefaultBrush", 0x90FFFFFF);
    addBrush(dark, L"DividerStrokeColorDefaultBrush", 0x80FFFFFF);
    addBrush(dark, L"CardBackgroundFillColorDefaultBrush", 0xFF202020);

    ResourceDictionary colours;
    colours.ThemeDictionaries().Insert(box_value(hstring(L"Light")), light);
    colours.ThemeDictionaries().Insert(box_value(hstring(L"Dark")), dark);
    return colours;
}

} // namespace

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
            self->updateBackground();
        }
    });
    state.presentationListeners.push_back([weak = get_weak()] {
        if (auto self = weak.get()) {
            self->applyPresentation();
        }
    });
    PresentationItem().Content(
        box_value(CpuLabApp::ui::wide(cpulab::viewmodel::text("presentation.off"))));
    Controls::ToolTipService::SetToolTip(
        PresentationItem(),
        box_value(CpuLabApp::ui::wide(cpulab::viewmodel::text("presentation.tooltip"))));
    applyPresentation();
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
                            again->updateBackground();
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
        s.presentationListeners.clear();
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

void MainWindow::OnNavItemInvoked(Controls::NavigationView const&,
                                  Controls::NavigationViewItemInvokedEventArgs const& args) {
    const auto container = args.InvokedItemContainer();
    if (container && unbox_value_or<hstring>(container.Tag(), L"") == L"presentation") {
        togglePresentation();
    }
}

void MainWindow::OnPresentationShortcut(Input::KeyboardAccelerator const&,
                                        Input::KeyboardAcceleratorInvokedEventArgs const& args) {
    args.Handled(true);
    togglePresentation();
}

void MainWindow::OnZoomHostSizeChanged(Windows::Foundation::IInspectable const&,
                                       SizeChangedEventArgs const&) {
    applyZoom();
}

void MainWindow::togglePresentation() {
    auto& state = AppState::instance();
    auto options = state.presentation();
    options.on = !options.on;
    state.setPresentation(options); // calls applyPresentation through the listener
    (void)state.save();             // a failed save only loses the choice at the next start
}

void MainWindow::applyPresentation() {
    const auto options = AppState::instance().presentation();
    PresentationItem().Content(box_value(CpuLabApp::ui::wide(
        cpulab::viewmodel::text(options.on ? "presentation.on" : "presentation.off"))));

    auto merged = Application::Current().Resources().MergedDictionaries();
    if (!contrastColours_) {
        contrastColours_ = makeContrastColours();
    }
    uint32_t index = 0;
    const bool added = merged.IndexOf(contrastColours_, index);
    if (options.on && !added) {
        merged.Append(contrastColours_);
        refreshThemeResources();
    } else if (!options.on && added) {
        merged.RemoveAt(index);
        refreshThemeResources();
    }
    applyZoom();
    updateBackground();
}

void MainWindow::applyZoom() {
    // WinUI has no layout zoom, so the menu and page are laid out in a smaller area and drawn
    // larger: at 150 percent a 1200-pixel-wide window lays the page out 800 pixels wide.
    const auto options = AppState::instance().presentation();
    auto nav = NavView();
    if (!options.on) {
        nav.RenderTransform(nullptr);
        nav.Width(std::numeric_limits<double>::quiet_NaN());
        nav.Height(std::numeric_limits<double>::quiet_NaN());
        nav.HorizontalAlignment(Microsoft::UI::Xaml::HorizontalAlignment::Stretch);
        nav.VerticalAlignment(Microsoft::UI::Xaml::VerticalAlignment::Stretch);
        return;
    }
    const double scale = cpulab::viewmodel::presentationScale(options);
    Media::ScaleTransform zoom;
    zoom.ScaleX(scale);
    zoom.ScaleY(scale);
    nav.RenderTransform(zoom);
    nav.HorizontalAlignment(Microsoft::UI::Xaml::HorizontalAlignment::Left);
    nav.VerticalAlignment(Microsoft::UI::Xaml::VerticalAlignment::Top);
    const auto host = ZoomHost();
    if (host.ActualWidth() > 0 && host.ActualHeight() > 0) {
        nav.Width(host.ActualWidth() / scale);
        nav.Height(host.ActualHeight() / scale);
    }
}

void MainWindow::updateBackground() {
    // Mica lets the desktop show through faintly, which a projector washes out. Presentation
    // mode paints a plain background instead; a Windows contrast theme keeps its own.
    if (!AppState::instance().presentation().on || highContrastOn()) {
        RootGrid().Background(nullptr);
        return;
    }
    const bool dark = RootGrid().ActualTheme() == ElementTheme::Dark;
    RootGrid().Background(Media::SolidColorBrush(
        dark ? Microsoft::UI::ColorHelper::FromArgb(0xFF, 0x0A, 0x0A, 0x0A)
             : Microsoft::UI::ColorHelper::FromArgb(0xFF, 0xE6, 0xE6, 0xE6)));
}

void MainWindow::refreshThemeResources() {
    // Theme colours are looked up again only when the theme changes, so switch the window to
    // the other theme and straight back. Both changes happen before the next frame is drawn.
    auto root = RootGrid();
    const auto wanted = root.RequestedTheme();
    root.RequestedTheme(root.ActualTheme() == ElementTheme::Dark ? ElementTheme::Light
                                                                 : ElementTheme::Dark);
    root.RequestedTheme(wanted);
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
