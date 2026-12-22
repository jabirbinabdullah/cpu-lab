// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "DebuggerPage.xaml.h"

#if __has_include("DebuggerPage.g.cpp")
#include "DebuggerPage.g.cpp"
#endif

#include "AppState.h"
#include "Ui.h"
#include "cpulab/viewmodel/Format.hpp"
#include "cpulab/viewmodel/Text.hpp"

namespace winrt::CpuLab::implementation {

namespace ui = CpuLabApp::ui;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using cpulab::Address;
using cpulab::Mode;
using cpulab::viewmodel::ActionResult;
using cpulab::viewmodel::DebuggerViewModel;
using CpuLabApp::AppState;
using CpuLabApp::kAllModes;

namespace {

constexpr std::size_t kMemoryRows = 16;
constexpr std::size_t kStackRows = 12;
constexpr std::size_t kConsoleLimit = 200 * 1024; // keep the console text from growing forever

int indexOf(Mode mode) {
    for (std::size_t i = 0; i < kAllModes.size(); ++i) {
        if (kAllModes[i] == mode) {
            return static_cast<int>(i);
        }
    }
    return 0;
}

double addressWidth(Mode mode) {
    return cpulab::wordSize(mode) >= 8 ? 140.0 : 90.0;
}

std::wstring lowerExtension(std::filesystem::path const& path) {
    std::wstring ext = path.extension().wstring();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
    return ext;
}

} // namespace

void DebuggerPage::InitializeComponent() {
    DebuggerPageT<DebuggerPage>::InitializeComponent();
    SourceBox().PlaceholderText(ui::wide(cpulab::viewmodel::DebuggerViewModel::sourceHint()));
    {
        using cpulab::viewmodel::text;
        PredictTab().Header(box_value(ui::wide(text("predict.tab"))));
        ExplainTab().Header(box_value(ui::wide(text("explain.tab"))));
        PredictHelp().Text(ui::wide(text("predict.help")));
        PredictTargetBox().Header(box_value(ui::wide(text("predict.target"))));
        PredictGuessBox().Header(box_value(ui::wide(text("predict.guess"))));
        PredictGuessBox().PlaceholderText(ui::wide(text("predict.guessHint")));
        PredictButton().Content(box_value(ui::wide(text("predict.button"))));
        PredictResetButton().Content(box_value(ui::wide(text("predict.resetScore"))));
        SaveSessionButton().Label(ui::wide(text("session.save")));
        ToolTipService::SetToolTip(SaveSessionButton(),
                                   box_value(ui::wide(text("session.saveTooltip"))));
        ExportTextButton().Label(ui::wide(text("session.export")));
        ToolTipService::SetToolTip(ExportTextButton(),
                                   box_value(ui::wide(text("session.exportTooltip"))));
    }

    auto& state = AppState::instance();
    for (const Mode mode : kAllModes) {
        ModeBox().Items().Append(box_value(ui::wide(cpulab::modeName(mode))));
    }
    SourceBox().FontSize(state.editorFontSize());

    auto* vm = state.debugger();
    if (vm == nullptr) {
        MessageBar().Severity(InfoBarSeverity::Error);
        MessageBar().Title(L"The CPU engines could not start");
        MessageBar().Message(L"CPU Lab cannot run programs on this PC. Try reinstalling the app.");
        MessageBar().IsOpen(true);
        ModeBox().IsEnabled(false);
        AssembleButton().IsEnabled(false);
        StepButton().IsEnabled(false);
        BackButton().IsEnabled(false);
        RunButton().IsEnabled(false);
        ResetButton().IsEnabled(false);
        return;
    }
    ModeBox().SelectedIndex(indexOf(vm->mode()));
    SourceBox().Text(ui::wide(vm->source()));
    memoryStart_ = DebuggerViewModel::programStart(vm->mode());
    ready_ = true;
    refresh();
}

void DebuggerPage::OnNavigatedTo(Navigation::NavigationEventArgs const&) {
    // The page is kept while the user visits other pages, so pick up any new settings.
    SourceBox().FontSize(AppState::instance().editorFontSize());
    if (ready_) {
        refresh();
    }
}

fire_and_forget DebuggerPage::OnModeChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    auto strong = get_strong();
    if (!ready_) {
        co_return;
    }
    auto& state = AppState::instance();
    auto* vm = state.debugger();
    const int index = ModeBox().SelectedIndex();
    if (vm == nullptr || index < 0 || static_cast<std::size_t>(index) >= kAllModes.size()) {
        co_return;
    }
    const Mode mode = kAllModes[static_cast<std::size_t>(index)];
    const Mode previous = vm->mode();
    if (mode == previous) {
        co_return;
    }

    // Switching empties the source, so ask before throwing away the user's own work.
    const auto typed = cpulab::viewmodel::normalizeNewlines(ui::narrow(SourceBox().Text()));
    if (!typed.empty() && typed != DebuggerViewModel::sampleProgram(previous)) {
        ContentDialog dialog;
        dialog.XamlRoot(XamlRoot());
        dialog.Title(box_value(L"Switch to " + ui::wide(cpulab::modeName(mode)) + L"?"));
        dialog.Content(
            box_value(L"Your source will be cleared. Save it first if you want to keep it."));
        dialog.PrimaryButtonText(L"Switch");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Close);
        const auto answer = co_await dialog.ShowAsync();
        if (answer != ContentDialogResult::Primary) {
            ready_ = false;
            ModeBox().SelectedIndex(indexOf(previous));
            ready_ = true;
            co_return;
        }
    }

    const ActionResult result = vm->setMode(mode);
    SourceBox().Text(ui::wide(vm->source()));
    SourceTitle().Text(L"Source");
    memoryStart_ = DebuggerViewModel::programStart(mode);
    state.debuggerFile.clear();
    state.setStartMode(mode);
    (void)state.save();
    showResult(result, L"Could not switch the CPU");
    refresh(&result);
}

void DebuggerPage::OnAssemble(IInspectable const&, RoutedEventArgs const&) {
    auto* vm = AppState::instance().debugger();
    if (vm == nullptr) {
        return;
    }
    const ActionResult result = vm->loadSource(ui::narrow(SourceBox().Text()));
    memoryStart_ = DebuggerViewModel::programStart(vm->mode());
    showResult(result, L"The source could not be assembled");
    refresh(&result);
}

void DebuggerPage::OnStep(IInspectable const&, RoutedEventArgs const&) {
    if (auto* vm = AppState::instance().debugger()) {
        const ActionResult result = vm->step();
        showResult(result, L"The CPU stopped");
        refresh(&result);
    }
}

void DebuggerPage::OnBack(IInspectable const&, RoutedEventArgs const&) {
    if (auto* vm = AppState::instance().debugger()) {
        const ActionResult result = vm->stepBack();
        showResult(result, L"Could not go back");
        refresh(&result);
    }
}

void DebuggerPage::OnRun(IInspectable const&, RoutedEventArgs const&) {
    if (auto* vm = AppState::instance().debugger()) {
        const ActionResult result = vm->run();
        showResult(result, L"The CPU stopped");
        refresh(&result);
    }
}

void DebuggerPage::OnReset(IInspectable const&, RoutedEventArgs const&) {
    if (auto* vm = AppState::instance().debugger()) {
        const ActionResult result = vm->reset();
        showResult(result, L"Could not restart the program");
        refresh(&result);
    }
}

void DebuggerPage::OnToggleBreakpoint(IInspectable const&, RoutedEventArgs const&) {
    toggleSelectedBreakpoint();
}

void DebuggerPage::OnShortcut(Input::KeyboardAccelerator const& sender,
                              Input::KeyboardAcceleratorInvokedEventArgs const& args) {
    using winrt::Windows::System::VirtualKey;
    using winrt::Windows::System::VirtualKeyModifiers;
    const bool shift =
        (sender.Modifiers() & VirtualKeyModifiers::Shift) == VirtualKeyModifiers::Shift;
    args.Handled(true);
    // A shortcut does nothing while its button is turned off.
    const auto press = [this](AppBarButton const& button, auto handler) {
        if (button.IsEnabled()) {
            (this->*handler)(nullptr, nullptr);
        }
    };
    switch (sender.Key()) {
    case VirtualKey::F5:
        shift ? press(ResetButton(), &DebuggerPage::OnReset)
              : press(RunButton(), &DebuggerPage::OnRun);
        break;
    case VirtualKey::Enter:
        press(AssembleButton(), &DebuggerPage::OnAssemble);
        break;
    case VirtualKey::F9:
        press(BreakpointButton(), &DebuggerPage::OnToggleBreakpoint);
        break;
    case VirtualKey::F10:
        press(StepButton(), &DebuggerPage::OnStep);
        break;
    case VirtualKey::F11:
        shift ? press(BackButton(), &DebuggerPage::OnBack)
              : press(StepButton(), &DebuggerPage::OnStep);
        break;
    case VirtualKey::O:
        press(OpenButton(), &DebuggerPage::OnOpen);
        break;
    case VirtualKey::S:
        press(SaveButton(), &DebuggerPage::OnSave);
        break;
    default:
        args.Handled(false);
        break;
    }
}

// The source box and the lists use Enter themselves, so Ctrl+Enter is taken before they see it.
void DebuggerPage::OnPreviewKey(IInspectable const&, Input::KeyRoutedEventArgs const& args) {
    using winrt::Windows::UI::Core::CoreVirtualKeyStates;
    const auto control =
        winrt::Microsoft::UI::Input::InputKeyboardSource::GetKeyStateForCurrentThread(
            Windows::System::VirtualKey::Control);
    if (args.Key() == Windows::System::VirtualKey::Enter &&
        (control & CoreVirtualKeyStates::Down) == CoreVirtualKeyStates::Down &&
        AssembleButton().IsEnabled()) {
        args.Handled(true);
        OnAssemble(nullptr, nullptr);
    }
}

void DebuggerPage::OnCodeDoubleTapped(IInspectable const&,
                                      Input::DoubleTappedRoutedEventArgs const&) {
    toggleSelectedBreakpoint();
}

void DebuggerPage::toggleSelectedBreakpoint() {
    auto* vm = AppState::instance().debugger();
    if (vm == nullptr) {
        return;
    }
    const int index = CodeList().SelectedIndex();
    const bool rowChosen = index >= 0 && static_cast<std::size_t>(index) < codeAddresses_.size();
    const Address at = rowChosen ? codeAddresses_[static_cast<std::size_t>(index)] : vm->pc();
    vm->toggleBreakpoint(at);
    const auto points = vm->breakpoints();
    const bool set = std::find(points.begin(), points.end(), at) != points.end();
    const ActionResult result{true, (set ? "Breakpoint set at " : "Breakpoint cleared at ") +
                                        cpulab::viewmodel::address(vm->mode(), at) + "."};
    refresh(&result);
    if (rowChosen) {
        CodeList().SelectedIndex(index);
    }
}

fire_and_forget DebuggerPage::OnExample(IInspectable const&, RoutedEventArgs const&) {
    const auto strong = get_strong();
    auto* vm = AppState::instance().debugger();
    if (vm == nullptr) {
        co_return;
    }
    const auto example = DebuggerViewModel::sampleProgram(vm->mode());
    const auto typed = cpulab::viewmodel::normalizeNewlines(ui::narrow(SourceBox().Text()));
    if (!typed.empty() && typed != example) {
        ContentDialog dialog;
        dialog.XamlRoot(XamlRoot());
        dialog.Title(box_value(L"Load the example?"));
        dialog.Content(
            box_value(L"Your source will be replaced. Save it first if you want to keep it."));
        dialog.PrimaryButtonText(L"Load");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Close);
        if (co_await dialog.ShowAsync() != ContentDialogResult::Primary) {
            co_return;
        }
    }
    SourceBox().Text(ui::wide(example));
    SourceTitle().Text(L"Source");
    AppState::instance().debuggerFile.clear();
    OnAssemble(nullptr, nullptr);
}

fire_and_forget DebuggerPage::OnCopyToSource(IInspectable const&, RoutedEventArgs const&) {
    const auto strong = get_strong();
    auto* vm = AppState::instance().debugger();
    if (vm == nullptr) {
        co_return;
    }
    const auto copied = vm->sourceFromMemory();
    if (!copied) {
        showResult({false, copied.error()}, L"Nothing was copied");
        co_return;
    }
    const auto typed = cpulab::viewmodel::normalizeNewlines(ui::narrow(SourceBox().Text()));
    if (!typed.empty() && typed != *copied) {
        ContentDialog dialog;
        dialog.XamlRoot(XamlRoot());
        dialog.Title(box_value(L"Replace the source?"));
        dialog.Content(box_value(L"The program in memory will replace your source, including its "
                                 L"comments and labels."));
        dialog.PrimaryButtonText(L"Replace");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Close);
        if (co_await dialog.ShowAsync() != ContentDialogResult::Primary) {
            co_return;
        }
    }
    SourceBox().Text(ui::wide(*copied));
    SourceTitle().Text(L"Source");
    AppState::instance().debuggerFile.clear();
    announce(L"Copied to Source. Press Save to keep it.");
}

void DebuggerPage::OnOpen(IInspectable const&, RoutedEventArgs const&) {
    auto& state = AppState::instance();
    auto* vm = state.debugger();
    if (vm == nullptr) {
        return;
    }
    std::optional<std::filesystem::path> path;
    try {
        path = ui::pickOpenFile(
            state.window,
            {{L"Source, .COM program or session", L"*.asm;*.s;*.txt;*.com;*.bin;*.cpulab"},
             {L"Assembly source", L"*.asm;*.s;*.txt"},
             {std::wstring{ui::wide(cpulab::viewmodel::text("session.fileType"))}, L"*.cpulab"},
             {L".COM program or raw machine code", L"*.com;*.bin"},
             {L"All files", L"*.*"}});
    } catch (hresult_error const& error) {
        showResult({false, ui::narrow(error.message())}, L"The Open window could not be shown");
        return;
    }
    if (!path) {
        return;
    }
    std::string error;
    const auto bytes = ui::readFile(*path, error);
    if (!bytes) {
        showResult({false, error}, L"The file could not be opened");
        return;
    }

    const auto name = ui::narrow(hstring{path->filename().wstring()});
    const auto ext = lowerExtension(*path);
    if (ext == L".cpulab") {
        // F-CLS2: a whole session, which may be for another CPU.
        const std::string text(bytes->begin(), bytes->end());
        const ActionResult opened = vm->openSession(text);
        if (!opened.ok) {
            showResult(opened, ui::wide(cpulab::viewmodel::text("session.openFailed")).c_str());
            return;
        }
        ready_ = false;
        ModeBox().SelectedIndex(indexOf(vm->mode()));
        ready_ = true;
        state.setStartMode(vm->mode());
        state.debuggerFile.clear(); // Save writes the source, so it must not overwrite the session
        SourceBox().Text(ui::wide(vm->source()));
        SourceTitle().Text(L"Source");
        memoryStart_ = DebuggerViewModel::programStart(vm->mode());
        const ActionResult result{true, "Opened " + name + ". " + opened.message};
        showResult(result, L"");
        refresh(&result);
        return;
    }
    ActionResult result;
    if (ext == L".com" || ext == L".bin") {
        // A .COM file is 8086 machine code, so it always runs in x86-16.
        if (ext == L".com" && vm->mode() != Mode::X86_16) {
            (void)vm->setMode(Mode::X86_16);
            ready_ = false;
            ModeBox().SelectedIndex(indexOf(Mode::X86_16));
            ready_ = true;
        }
        result = vm->loadBinary(*bytes);
        SourceBox().Text(ui::wide("; " + name +
                                  " was loaded as machine code.\n"
                                  "; Its instructions are in the Code panel.\n"));
    } else {
        std::string text(bytes->begin(), bytes->end());
        if (text.rfind("\xEF\xBB\xBF", 0) == 0) { // UTF-8 byte order mark
            text.erase(0, 3);
        }
        SourceBox().Text(ui::wide(text));
        result = vm->loadSource(text);
    }
    if (result.ok) {
        result.message = "Opened " + name + ". " + result.message;
    }
    state.debuggerFile = *path;
    SourceTitle().Text(L"Source: " + hstring{path->filename().wstring()});
    memoryStart_ = DebuggerViewModel::programStart(vm->mode());
    showResult(result, L"The program could not be loaded");
    refresh(&result);
}

void DebuggerPage::OnSave(IInspectable const&, RoutedEventArgs const&) {
    auto& state = AppState::instance();
    const std::wstring suggested =
        state.debuggerFile.empty() || lowerExtension(state.debuggerFile) == L".com"
            ? std::wstring(L"program.asm")
            : state.debuggerFile.filename().wstring();
    std::optional<std::filesystem::path> path;
    try {
        path = ui::pickSaveFile(state.window,
                                {{L"Assembly source", L"*.asm"}, {L"Text file", L"*.txt"}}, L"asm",
                                suggested);
    } catch (hresult_error const& error) {
        showResult({false, ui::narrow(error.message())}, L"The Save window could not be shown");
        return;
    }
    if (!path) {
        return;
    }
    std::string error;
    const auto text = cpulab::viewmodel::windowsNewlines(ui::narrow(SourceBox().Text()));
    if (!ui::writeFile(*path, text, error)) {
        showResult({false, error}, L"The file could not be saved");
        return;
    }
    state.debuggerFile = *path;
    SourceTitle().Text(L"Source: " + hstring{path->filename().wstring()});
    const ActionResult result{true,
                              "Saved " + ui::narrow(hstring{path->filename().wstring()}) + "."};
    showResult(result, L"");
    announce(ui::wide(result.message));
}

std::optional<std::wstring> DebuggerPage::saveText(std::string const& text,
                                                   wchar_t const* defaultName,
                                                   std::wstring const& typeName,
                                                   wchar_t const* extension,
                                                   wchar_t const* failTitle) {
    auto& state = AppState::instance();
    std::optional<std::filesystem::path> path;
    try {
        path = ui::pickSaveFile(state.window, {{typeName, std::wstring(L"*.") + extension}},
                                extension, defaultName);
    } catch (hresult_error const& error) {
        showResult({false, ui::narrow(error.message())}, L"The Save window could not be shown");
        return std::nullopt;
    }
    if (!path) {
        return std::nullopt;
    }
    std::string error;
    if (!ui::writeFile(*path, cpulab::viewmodel::windowsNewlines(text), error)) {
        showResult({false, error}, failTitle);
        return std::nullopt;
    }
    return path->filename().wstring();
}

void DebuggerPage::OnSaveSession(IInspectable const&, RoutedEventArgs const&) {
    using cpulab::viewmodel::text;
    auto* vm = AppState::instance().debugger();
    if (vm == nullptr) {
        return;
    }
    const auto failTitle = ui::wide(text("session.saveFailed"));
    const auto session = vm->saveSession();
    if (!session) {
        showResult({false, session.error()}, failTitle.c_str());
        return;
    }
    if (const auto name =
            saveText(*session, L"session.cpulab", std::wstring{ui::wide(text("session.fileType"))},
                     L"cpulab", failTitle.c_str())) {
        const ActionResult result{
            true, cpulab::viewmodel::fill(text("session.saved"), {ui::narrow(hstring{*name})})};
        showResult(result, L"");
        announce(ui::wide(result.message));
    }
}

void DebuggerPage::OnExportText(IInspectable const&, RoutedEventArgs const&) {
    using cpulab::viewmodel::text;
    auto* vm = AppState::instance().debugger();
    if (vm == nullptr) {
        return;
    }
    const auto failTitle = ui::wide(text("session.exportFailed"));
    if (const auto name =
            saveText(vm->exportText(memoryStart_), L"debugger.txt",
                     std::wstring{ui::wide(text("session.textType"))}, L"txt", failTitle.c_str())) {
        const ActionResult result{
            true, cpulab::viewmodel::fill(text("session.exported"), {ui::narrow(hstring{*name})})};
        showResult(result, L"");
        announce(ui::wide(result.message));
    }
}

void DebuggerPage::OnMemoryGo(IInspectable const&, RoutedEventArgs const&) {
    showMemoryAt(MemoryAddressBox().Text());
}

void DebuggerPage::OnMemoryProgram(IInspectable const&, RoutedEventArgs const&) {
    if (auto* vm = AppState::instance().debugger()) {
        memoryStart_ = DebuggerViewModel::programStart(vm->mode());
        MemoryAddressBox().Text(L"");
        drawMemory(*vm);
    }
}

void DebuggerPage::OnMemoryAddressKeyDown(IInspectable const&,
                                          Input::KeyRoutedEventArgs const& args) {
    if (args.Key() == Windows::System::VirtualKey::Enter) {
        args.Handled(true);
        showMemoryAt(MemoryAddressBox().Text());
    }
}

void DebuggerPage::showMemoryAt(hstring const& text) {
    auto* vm = AppState::instance().debugger();
    if (vm == nullptr) {
        return;
    }
    const auto at = cpulab::viewmodel::parseAddress(vm->mode(), ui::narrow(text));
    if (!at) {
        const ActionResult result{false, vm->mode() == Mode::X86_16
                                             ? "Type an address such as 0100 or 075A:0100."
                                             : "Type an address in hex, such as 00100000."};
        showResult(result, L"That is not an address");
        return;
    }
    memoryStart_ = *at & ~Address{0xF}; // start rows on a 16-byte boundary, like DEBUG
    MessageBar().IsOpen(false);
    drawMemory(*vm);
}

void DebuggerPage::OnConsoleKeyDown(IInspectable const&, Input::KeyRoutedEventArgs const& args) {
    if (args.Key() != Windows::System::VirtualKey::Enter) {
        return;
    }
    args.Handled(true);
    auto& state = AppState::instance();
    auto* vm = state.debugger();
    if (vm == nullptr) {
        return;
    }
    const auto line = ui::narrow(ConsoleInput().Text());
    ConsoleInput().Text(L"");
    const auto prompt = vm->consolePrompt(); // "-", ":" or an address, as in DEBUG.COM
    const auto output = vm->console(line);
    state.consoleLog += prompt + line + "\n" + output;
    if (!output.empty() && output.back() != '\n') {
        state.consoleLog += '\n';
    }
    if (state.consoleLog.size() > kConsoleLimit) {
        const auto cut = state.consoleLog.find('\n', state.consoleLog.size() - kConsoleLimit);
        state.consoleLog.erase(0, cut == std::string::npos ? state.consoleLog.size() - kConsoleLimit
                                                           : cut + 1);
    }
    refresh(); // commands such as T and G change the CPU
}

void DebuggerPage::OnPredict(IInspectable const&, RoutedEventArgs const&) {
    auto* vm = AppState::instance().debugger();
    if (vm == nullptr) {
        return;
    }
    const int index = PredictTargetBox().SelectedIndex();
    const std::string target = index >= 0 && static_cast<std::size_t>(index) < quizTargets_.size()
                                   ? quizTargets_[static_cast<std::size_t>(index)]
                                   : std::string{};
    const auto before = vm->instructionsRun();
    const auto outcome = quiz_.stepAndCheck(*vm, target, ui::narrow(PredictGuessBox().Text()));
    PredictResult().Severity(!outcome.checked  ? InfoBarSeverity::Warning
                             : outcome.matched ? InfoBarSeverity::Success
                                               : InfoBarSeverity::Error);
    PredictResult().Message(ui::wide(outcome.message));
    PredictResult().IsOpen(true);
    if (vm->instructionsRun() != before) {
        // The program stepped: show the new state, as Step does, and keep the score.
        const ActionResult stepped{true, outcome.message};
        refresh(&stepped);
    } else {
        drawPredict(*vm);
        announce(ui::wide(outcome.message));
    }
    PredictGuessBox().SelectAll();
}

void DebuggerPage::OnPredictKeyDown(IInspectable const&, Input::KeyRoutedEventArgs const& args) {
    if (args.Key() == Windows::System::VirtualKey::Enter) {
        args.Handled(true);
        OnPredict(nullptr, nullptr);
    }
}

void DebuggerPage::OnPredictResetScore(IInspectable const&, RoutedEventArgs const&) {
    quiz_.resetScore();
    PredictResult().IsOpen(false);
    PredictScore().Text(ui::wide(quiz_.scoreText()));
}

void DebuggerPage::drawPredict(DebuggerViewModel const& vm) {
    std::vector<std::string> names;
    for (auto const& t : cpulab::viewmodel::predictionTargets(vm)) {
        names.push_back(t.name);
    }
    if (names != quizTargets_) {
        // Another CPU: offer its registers and flags, keeping the same name picked if it exists.
        const int old = PredictTargetBox().SelectedIndex();
        const std::string picked = old >= 0 && static_cast<std::size_t>(old) < quizTargets_.size()
                                       ? quizTargets_[static_cast<std::size_t>(old)]
                                       : std::string{};
        quizTargets_ = names;
        auto items = PredictTargetBox().Items();
        items.Clear();
        int select = names.empty() ? -1 : 0;
        for (std::size_t i = 0; i < names.size(); ++i) {
            items.Append(box_value(ui::wide(names[i])));
            if (names[i] == picked) {
                select = static_cast<int>(i);
            }
        }
        PredictTargetBox().SelectedIndex(select);
    }
    if (vm.programBytes() != quizProgram_) {
        // A new program was assembled or opened, so the score starts again.
        quizProgram_ = vm.programBytes();
        quiz_.resetScore();
        PredictResult().IsOpen(false);
    }
    PredictScore().Text(ui::wide(quiz_.scoreText()));
    PredictButton().IsEnabled(!vm.finished());
}

void DebuggerPage::showResult(ActionResult const& result, wchar_t const* failTitle) {
    if (result.ok) {
        MessageBar().IsOpen(false);
        return;
    }
    MessageBar().Severity(InfoBarSeverity::Error);
    MessageBar().Title(failTitle);
    MessageBar().Message(ui::wide(result.message));
    MessageBar().IsOpen(true);
}

void DebuggerPage::announce(hstring const& text) {
    StatusText().Text(text);
    if (auto peer = Automation::Peers::FrameworkElementAutomationPeer::FromElement(StatusText())) {
        peer.RaiseAutomationEvent(Automation::Peers::AutomationEvents::LiveRegionChanged);
    }
}

void DebuggerPage::refresh(ActionResult const* result) {
    auto* vm = AppState::instance().debugger();
    if (vm == nullptr) {
        return;
    }
    drawRegisters(*vm);
    drawFlags(*vm);
    drawCode(*vm);
    drawMemory(*vm);
    drawStack(*vm);
    drawAnatomy(*vm);
    drawExplain(*vm);
    drawConsole();
    drawPredict(*vm);

    const auto& output = vm->programOutput();
    OutputText().Text(output.empty() ? hstring{L"The program has not printed anything yet."}
                                     : ui::wide(output));

    const bool done = vm->finished();
    StepButton().IsEnabled(!done);
    RunButton().IsEnabled(!done);
    BackButton().IsEnabled(vm->canStepBack());
    CountText().Text(L"Instructions run: " + to_hstring(vm->instructionsRun()));
    announce(ui::wide(result != nullptr ? result->message : vm->status()));
}

void DebuggerPage::drawRegisters(DebuggerViewModel const& vm) {
    auto items = RegisterList().Items();
    items.Clear();
    for (auto const& row : vm.registers()) {
        auto grid = ui::row({64, 0});
        ui::place(grid, ui::text(row.name, L"DimText"), 0);
        ui::place(grid, ui::text(row.value, row.changed ? L"ChangedText" : L"CellText"), 1);
        ui::setAccessibleName(grid, row.name + " " + row.value + (row.changed ? ", changed" : ""));
        items.Append(grid);
    }
}

void DebuggerPage::drawFlags(DebuggerViewModel const& vm) {
    auto items = FlagGrid().Items();
    items.Clear();
    for (auto const& flag : vm.flags()) {
        Border chip;
        chip.Style(ui::style(flag.set ? L"FlagOn" : L"FlagOff"));
        auto label = ui::text(flag.symbol, flag.set ? L"FlagOnText" : L"FlagOffText");
        if (flag.changed) {
            label.FontWeight(Microsoft::UI::Text::FontWeights::Bold());
            label.TextDecorations(Windows::UI::Text::TextDecorations::Underline);
        }
        chip.Child(label);
        const auto tip = flag.name + " (" + flag.symbol + ") is " + (flag.set ? "set" : "clear") +
                         (flag.changed ? ", just changed" : "") + ". " + flag.meaning;
        ToolTipService::SetToolTip(chip, box_value(ui::wide(tip)));
        ui::setAccessibleName(chip, tip);
        items.Append(chip);
    }
    const auto line = vm.flagsLine();
    FlagsLineText().Text(ui::wide(line));
    FlagsLineText().Visibility(line.empty() ? Microsoft::UI::Xaml::Visibility::Collapsed
                                            : Microsoft::UI::Xaml::Visibility::Visible);
}

void DebuggerPage::drawCode(DebuggerViewModel const& vm) {
    auto items = CodeList().Items();
    items.Clear();
    codeAddresses_.clear();
    int currentIndex = -1;
    for (auto const& row : vm.code()) {
        auto grid = ui::row({18, addressWidth(vm.mode()), 150, 0});
        if (row.breakpoint) {
            ui::place(grid, ui::text("●", L"BreakpointText"), 0); // filled circle
        } else if (row.current) {
            ui::place(grid, ui::text("▶", L"ChangedText"), 0); // arrow
        }
        ui::place(grid, ui::text(row.addressText, L"DimText"), 1);
        auto bytes = ui::text(row.bytesText, L"DimText");
        bytes.TextTrimming(TextTrimming::CharacterEllipsis);
        ui::place(grid, bytes, 2);
        ui::place(grid, ui::text(row.text, row.current ? L"ChangedText" : L"CellText"), 3);

        Border line;
        line.Style(ui::style(row.current ? L"CurrentRow" : L"NormalRow"));
        line.Child(grid);
        ui::setAccessibleName(line, row.addressText + " " + row.text +
                                        (row.current ? ", next to run" : "") +
                                        (row.breakpoint ? ", breakpoint" : ""));
        if (row.current) {
            currentIndex = static_cast<int>(codeAddresses_.size());
        }
        codeAddresses_.push_back(row.address);
        items.Append(line);
    }
    if (currentIndex >= 0) {
        CodeList().ScrollIntoView(items.GetAt(static_cast<uint32_t>(currentIndex)));
    }
}

void DebuggerPage::drawMemory(DebuggerViewModel const& vm) {
    auto items = MemoryList().Items();
    items.Clear();
    for (auto const& row : vm.memory(memoryStart_, kMemoryRows)) {
        StackPanel line;
        line.Orientation(Orientation::Horizontal);
        auto addr = ui::text(row.addressText, L"DimText");
        addr.Width(addressWidth(vm.mode()) + 8);
        line.Children().Append(addr);
        std::string spoken = row.addressText + ":";
        for (std::size_t i = 0; i < row.cells.size(); ++i) {
            const bool changed = i < row.changed.size() && row.changed[i];
            auto cell = ui::text(row.cells[i], changed ? L"ChangedText" : L"CellText");
            cell.Width(24);
            if (i == 7) {
                cell.Margin({0, 0, 8, 0}); // DEBUG's gap between the two halves of a row
            }
            line.Children().Append(cell);
            spoken += " " + row.cells[i];
        }
        auto ascii = ui::text(row.ascii, L"DimText");
        ascii.Margin({12, 0, 0, 0});
        line.Children().Append(ascii);
        ui::setAccessibleName(line, spoken);
        items.Append(line);
    }
}

void DebuggerPage::drawStack(DebuggerViewModel const& vm) {
    auto items = StackList().Items();
    items.Clear();
    for (auto const& row : vm.stack(kStackRows)) {
        auto grid = ui::row({18, addressWidth(vm.mode()), 0});
        if (row.top) {
            ui::place(grid, ui::text("▶", L"ChangedText"), 0);
        }
        ui::place(grid, ui::text(row.addressText, L"DimText"), 1);
        ui::place(grid, ui::text(row.valueText, row.top ? L"ChangedText" : L"CellText"), 2);
        ui::setAccessibleName(grid, row.addressText + " " + row.valueText +
                                        (row.top ? ", top of stack" : ""));
        items.Append(grid);
    }
}

void DebuggerPage::drawAnatomy(DebuggerViewModel const& vm) {
    auto items = AnatomyList().Items();
    items.Clear();
    for (auto const& row : vm.anatomy()) {
        auto grid = ui::row({150, 160, 0});
        ui::place(grid, ui::text(row.name, L"StrongText"), 0);
        ui::place(grid, ui::text(row.bytes, L"ChangedText"), 1);
        ui::place(grid, ui::text(row.explanation, L"WrapText"), 2);
        ui::setAccessibleName(grid, row.name + ": " + row.bytes + ". " + row.explanation);
        items.Append(grid);
    }
    if (items.Size() == 0) {
        items.Append(ui::text("There is no instruction to explain here.", L"LabelText"));
    }
}

void DebuggerPage::drawExplain(DebuggerViewModel const& vm) {
    using cpulab::viewmodel::text;
    auto children = ExplainPanel().Children();
    children.Clear();
    auto heading = [&](std::string_view value) {
        auto block = ui::text(value, L"StrongText");
        block.Margin(Microsoft::UI::Xaml::ThicknessHelper::FromLengths(0, 10, 0, 0));
        children.Append(block);
    };
    const auto e = vm.explanation();
    if (e.next.empty()) {
        children.Append(ui::text(text("explain.noNext"), L"LabelText"));
    } else {
        children.Append(ui::text(e.next, L"StrongText"));
        children.Append(ui::text(e.what, L"WrapText"));
    }
    if (!e.address.empty()) {
        heading(text("explain.heading.address"));
        for (auto const& line : e.address) {
            children.Append(ui::text(line, L"WrapText"));
        }
    }
    heading(text("explain.heading.flags"));
    if (e.last.empty()) {
        children.Append(ui::text(text("explain.noLast"), L"LabelText"));
    } else {
        children.Append(ui::text(e.last, L"LabelText"));
        for (auto const& line : e.flags) {
            children.Append(ui::text(line, L"WrapText"));
        }
    }
}

void DebuggerPage::drawConsole() {
    const auto& log = AppState::instance().consoleLog;
    ConsoleText().Text(log.empty()
                           ? hstring{L"The classic DEBUG commands work here. Type ? to list them."}
                           : ui::wide(log));
    if (const auto* vm = AppState::instance().debugger()) {
        ConsolePrompt().Text(ui::wide(vm->consolePrompt()));
        ConsoleInput().PlaceholderText(ui::wide(vm->consoleHint()));
    }
    ConsoleScroll().UpdateLayout();
    ConsoleScroll().ChangeView(nullptr, ConsoleScroll().ScrollableHeight(), nullptr);
}

} // namespace winrt::CpuLab::implementation
