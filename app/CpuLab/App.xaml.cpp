// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "App.xaml.h"

#include "MainWindow.xaml.h"

namespace winrt::CpuLab::implementation {

using namespace Microsoft::UI::Xaml;

App::App() {
    // Xaml objects should not call InitializeComponent during construction.
    // See https://github.com/microsoft/cppwinrt/tree/master/nuget#initializecomponent
#if defined _DEBUG && !defined DISABLE_XAML_GENERATED_BREAK_ON_UNHANDLED_EXCEPTION
    UnhandledException([](IInspectable const&, UnhandledExceptionEventArgs const&) {
        if (IsDebuggerPresent()) {
            __debugbreak();
        }
    });
#endif
}

void App::OnLaunched([[maybe_unused]] LaunchActivatedEventArgs const& args) {
    window_ = make<MainWindow>();
    window_.Activate();
}

} // namespace winrt::CpuLab::implementation
