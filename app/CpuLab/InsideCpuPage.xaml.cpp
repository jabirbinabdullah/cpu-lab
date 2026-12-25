// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "InsideCpuPage.xaml.h"

#if __has_include("InsideCpuPage.g.cpp")
#include "InsideCpuPage.g.cpp"
#endif

#include "AppState.h"
#include "Ui.h"
#include "cpulab/viewmodel/Text.hpp"

#include <algorithm>
#include <chrono>

namespace winrt::CpuLab::implementation {

namespace ui = CpuLabApp::ui;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using cpulab::viewmodel::CellKind;
using cpulab::viewmodel::fill;
using cpulab::viewmodel::InsideCpuViewModel;
using cpulab::viewmodel::InsidePreset;
using cpulab::viewmodel::InsideTab;
using cpulab::viewmodel::RobState;
using cpulab::viewmodel::text;
using Microsoft::UI::Xaml::Controls::Primitives::ToggleButton;

namespace {

constexpr double kCellWidth = 44;  // one pipeline cycle, including the gap
constexpr double kNameWidth = 200; // the instruction column
constexpr auto kPlayInterval = std::chrono::milliseconds(700);

InsideCpuViewModel& model() {
    return CpuLabApp::AppState::instance().insideCpu();
}

/// A small card with a label over a value, as in the stats row and the address split.
Border statCard(std::string const& label, std::string const& value) {
    StackPanel panel;
    panel.Spacing(2);
    panel.Children().Append(ui::text(label, L"LabelText"));
    TextBlock big;
    big.Text(ui::wide(value));
    big.Style(ui::style(L"StatValue"));
    panel.Children().Append(big);
    Border card;
    card.Style(ui::style(L"Card"));
    card.MinWidth(130);
    card.Child(panel);
    ui::setAccessibleName(card, label + ": " + value);
    return card;
}

TextBlock heading(std::string const& title) {
    return ui::text(title, L"PanelTitle");
}

/// A row of fixed-width columns with headers, for the small tables on this page.
Grid headerRow(std::initializer_list<double> widths,
               std::initializer_list<std::string_view> names) {
    auto grid = ui::row(widths);
    int column = 0;
    for (auto const name : names) {
        ui::place(grid, ui::text(name, L"LabelText"), column++);
    }
    return grid;
}

Border rowFrame(Grid const& content, bool current) {
    Border frame;
    frame.Style(ui::style(current ? L"CurrentRow" : L"NormalRow"));
    frame.Child(content);
    return frame;
}

/// What a screen reader says for one pipeline row: "IF in cycle 1, ID in cycle 2, ...".
std::string stageList(cpulab::viewmodel::PipelineGridRow const& row) {
    std::string out;
    for (std::size_t k = 0; k < row.cells.size(); ++k) {
        auto const& cell = row.cells[k];
        if (cell.kind == CellKind::Empty) {
            continue;
        }
        out += (out.empty() ? "" : ", ") +
               (cell.kind == CellKind::Waiting ? "waits in " + cell.text : cell.text) +
               " in cycle " + std::to_string(k + 1);
    }
    return out.empty() ? "not started yet" : out;
}

} // namespace

void InsideCpuPage::InitializeComponent() {
    InsideCpuPageT<InsideCpuPage>::InitializeComponent();
    auto& vm = model();
    ProgramBox().Text(ui::wide(vm.program()));
    ReadsBox().Text(ui::wide(vm.readsText()));
    ProgramBox().FontSize(CpuLabApp::AppState::instance().editorFontSize());

    timer_ = DispatcherQueue().CreateTimer();
    timer_.Interval(kPlayInterval);
    timer_.IsRepeating(true);
    timer_.Tick([weak = get_weak()](auto const&, auto const&) {
        if (auto self = weak.get()) {
            auto& m = model();
            m.next();
            if (m.position() >= m.last()) {
                self->stopPlaying();
            }
            self->refresh();
        }
    });

    ready_ = true;
    refresh();
}

void InsideCpuPage::OnNavigatedTo(Navigation::NavigationEventArgs const&) {
    // The page is kept while the user visits other pages, so pick up any new settings.
    ProgramBox().FontSize(CpuLabApp::AppState::instance().editorFontSize());
    if (ready_) {
        refresh();
    }
}

void InsideCpuPage::OnNavigatedFrom(Navigation::NavigationEventArgs const&) {
    stopPlaying(); // nothing should keep running on a page nobody can see
}

// ---------------------------------------------------------------------------------------------
// Controls

void InsideCpuPage::OnTabChanged(SelectorBar const& sender,
                                 SelectorBarSelectionChangedEventArgs const&) {
    if (!ready_) {
        return;
    }
    uint32_t index = 0;
    if (!sender.Items().IndexOf(sender.SelectedItem(), index)) {
        return;
    }
    stopPlaying();
    model().setTab(static_cast<InsideTab>(std::min<uint32_t>(index, 4)));
    refresh();
}

void InsideCpuPage::OnFirst(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    model().toFirst();
    refresh();
}

void InsideCpuPage::OnPrevious(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    model().previous();
    refresh();
}

void InsideCpuPage::OnNext(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    model().next();
    refresh();
}

void InsideCpuPage::OnLast(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    model().toLast();
    refresh();
}

void InsideCpuPage::OnPlay(IInspectable const&, RoutedEventArgs const&) {
    if (timer_.IsRunning()) {
        stopPlaying();
    } else {
        startPlaying();
    }
}

void InsideCpuPage::startPlaying() {
    auto& vm = model();
    if (vm.position() >= vm.last()) {
        vm.toFirst(); // playing from the end starts again
        refresh();
    }
    timer_.Start();
    PlayButton().IsChecked(true);
    PlayText().Text(L"Pause");
    PlayIcon().Glyph(L"");
}

void InsideCpuPage::stopPlaying() {
    if (timer_) {
        timer_.Stop();
    }
    PlayButton().IsChecked(false);
    PlayText().Text(L"Play");
    PlayIcon().Glyph(L"");
}

void InsideCpuPage::OnUseProgram(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    auto const status = model().setProgram(ui::narrow(ProgramBox().Text()));
    if (!status.ok()) {
        showProblem(status.error());
        return;
    }
    ProgramProblem().IsOpen(false);
    model().toFirst();
    refresh();
}

void InsideCpuPage::OnExampleProgram(IInspectable const&, RoutedEventArgs const&) {
    ProgramBox().Text(ui::wide(InsideCpuViewModel::exampleProgram()));
    OnUseProgram(nullptr, nullptr);
}

void InsideCpuPage::OnUseReads(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    auto const status = model().setReads(ui::narrow(ReadsBox().Text()));
    if (!status.ok()) {
        showProblem(status.error());
        return;
    }
    ProgramProblem().IsOpen(false);
    model().toFirst();
    refresh();
}

void InsideCpuPage::OnExampleReads(IInspectable const&, RoutedEventArgs const&) {
    ReadsBox().Text(ui::wide(InsideCpuViewModel::exampleReads()));
    OnUseReads(nullptr, nullptr);
}

void InsideCpuPage::OnPresetSimple(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    model().applyPreset(InsidePreset::SimpleRisc);
    refresh();
}

void InsideCpuPage::OnPresetModern(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    model().applyPreset(InsidePreset::ModernOutOfOrder);
    refresh();
}

void InsideCpuPage::OnKeepRunA(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    model().keepAsRunA();
    refresh();
}

void InsideCpuPage::OnComparePresets(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    model().comparePresets();
    Tabs().SelectedItem(Tabs().Items().GetAt(4)); // OnTabChanged shows the Compare runs tab
    refresh();
}

void InsideCpuPage::OnClearRunA(IInspectable const&, RoutedEventArgs const&) {
    stopPlaying();
    model().clearRunA();
    refresh();
}

void InsideCpuPage::showProblem(std::string const& message) {
    ProgramProblem().Message(ui::wide(message));
    ProgramProblem().IsOpen(true);
}

// ---------------------------------------------------------------------------------------------
// Drawing

void InsideCpuPage::refresh() {
    if (!ready_) {
        return;
    }
    auto& vm = model();
    auto const unit = ui::wide(vm.unit());
    PreviousText().Text(L"Previous " + unit);
    NextText().Text(L"Next " + unit);
    FirstButton().IsEnabled(vm.position() > vm.first());
    PreviousButton().IsEnabled(vm.position() > vm.first());
    NextButton().IsEnabled(vm.position() < vm.last());
    LastButton().IsEnabled(vm.position() < vm.last());
    PlayButton().IsEnabled(vm.last() > vm.first());

    PositionText().Text(ui::wide(vm.positionText()));
    if (auto peer =
            Automation::Peers::FrameworkElementAutomationPeer::FromElement(PositionText())) {
        peer.RaiseAutomationEvent(Automation::Peers::AutomationEvents::LiveRegionChanged);
    }

    drawOptions(vm);
    drawSettings(vm);
    drawStats(vm);
    ContentPanel().Children().Clear();
    switch (vm.tab()) {
    case InsideTab::Pipeline:
        drawPipeline(vm);
        break;
    case InsideTab::OutOfOrder:
        drawOutOfOrder(vm);
        break;
    case InsideTab::Branches:
        drawBranches(vm);
        break;
    case InsideTab::Cache:
        drawCache(vm);
        break;
    case InsideTab::Compare:
        drawCompare(vm);
        break;
    }
    drawExplanation(vm);
}

void InsideCpuPage::drawOptions(InsideCpuViewModel const& vm) {
    OptionsPanel().Children().Clear();
    auto const options = vm.options();
    for (std::size_t i = 0; i < options.size(); ++i) {
        ToggleButton button;
        button.Content(box_value(ui::wide(options[i].label)));
        button.IsChecked(options[i].on);
        button.Click([weak = get_weak(), i](auto const&, auto const&) {
            if (auto self = weak.get()) {
                self->stopPlaying();
                model().pickOption(i);
                self->refresh();
            }
        });
        OptionsPanel().Children().Append(button);
    }
}

void InsideCpuPage::drawSettings(InsideCpuViewModel const& vm) {
    auto const runA = vm.runA();
    ClearRunAButton().IsEnabled(runA.has_value());
    RunAText().Text(runA ? ui::wide(text("inside.runAKept")) : hstring{});
    auto const preset = vm.matchingPreset();
    PresetText().Text(
        preset ? ui::wide(fill(text("inside.presetNow"), {InsideCpuViewModel::presetName(*preset)}))
               : hstring{});

    auto const key = std::make_pair(vm.tab(), vm.settings());
    if (drawnSettings_ && *drawnSettings_ == key) {
        return; // nothing changed, so leave any open list alone
    }
    drawnSettings_ = key;
    SettingsLists().Children().Clear();
    auto const lists = vm.settingLists();
    NoSettingsText().Visibility(lists.empty() ? Microsoft::UI::Xaml::Visibility::Visible
                                              : Microsoft::UI::Xaml::Visibility::Collapsed);
    for (std::size_t i = 0; i < lists.size(); ++i) {
        ComboBox box;
        box.Header(box_value(ui::wide(lists[i].label)));
        box.MinWidth(150);
        for (auto const& choice : lists[i].choices) {
            box.Items().Append(box_value(ui::wide(choice)));
        }
        box.SelectedIndex(static_cast<int32_t>(lists[i].selected));
        ui::setAccessibleName(box, lists[i].label);
        // Added after SelectedIndex, so filling the list does not count as a pick.
        box.SelectionChanged([weak = get_weak(), i](IInspectable const& sender, auto const&) {
            auto self = weak.get();
            auto const index = sender.as<ComboBox>().SelectedIndex();
            if (!self || index < 0) {
                return;
            }
            self->stopPlaying();
            model().pickSetting(i, static_cast<std::size_t>(index));
            self->refresh();
        });
        SettingsLists().Children().Append(box);
    }
}

void InsideCpuPage::drawStats(InsideCpuViewModel const& vm) {
    StatsPanel().Children().Clear();
    for (auto const& s : vm.stats()) {
        StatsPanel().Children().Append(statCard(s.label, s.value));
    }
}

void InsideCpuPage::drawExplanation(InsideCpuViewModel const& vm) {
    ExplainPanel().Children().Clear();
    for (auto const& line : vm.explanation()) {
        ExplainPanel().Children().Append(ui::text(line, L"WrapText"));
    }
    if (auto peer =
            Automation::Peers::FrameworkElementAutomationPeer::FromElement(ExplainPanel())) {
        peer.RaiseAutomationEvent(Automation::Peers::AutomationEvents::LiveRegionChanged);
    }
}

void InsideCpuPage::drawPipeline(InsideCpuViewModel const& vm) {
    int const cycles = vm.pipelineCycles();
    int const now = vm.position();
    auto const rows = vm.pipelineRows();

    ContentPanel().Children().Append(
        ui::text("Each row is one instruction and each column one clock cycle. IF fetch, ID "
                 "decode, EX execute, MEM memory, WB write-back. Amber cells are waits. Grey, "
                 "crossed-out rows were fetched on the wrong path and thrown away.",
                 L"WrapText"));

    Grid grid;
    grid.ColumnSpacing(4);
    grid.RowSpacing(4);
    ColumnDefinition nameColumn;
    nameColumn.Width(GridLengthHelper::FromPixels(kNameWidth));
    grid.ColumnDefinitions().Append(nameColumn);
    for (int k = 0; k < cycles; ++k) {
        ColumnDefinition c;
        c.Width(GridLengthHelper::FromPixels(kCellWidth - 4));
        grid.ColumnDefinitions().Append(c);
    }
    for (std::size_t r = 0; r <= rows.size(); ++r) {
        RowDefinition d;
        d.Height(GridLengthHelper::Auto());
        grid.RowDefinitions().Append(d);
    }

    // Header: the cycle numbers, with the current cycle marked.
    grid.Children().Append(ui::text("Instruction", L"LabelText"));
    for (int k = 1; k <= cycles; ++k) {
        Border head;
        head.Style(ui::style(k == now ? L"PipeNow" : L"PipeCell"));
        auto label = ui::text(std::to_string(k), k == now ? L"StrongText" : L"DimText");
        label.HorizontalAlignment(HorizontalAlignment::Center);
        head.Child(label);
        Grid::SetColumn(head, k);
        grid.Children().Append(head);
    }

    for (std::size_t r = 0; r < rows.size(); ++r) {
        auto const& row = rows[r];
        auto name = ui::text(row.instruction + (row.wrongPath ? "  (" + row.note + ")" : ""),
                             row.wrongPath ? L"DimText" : L"CellText");
        if (row.wrongPath) {
            name.TextDecorations(Windows::UI::Text::TextDecorations::Strikethrough);
        }
        ui::setAccessibleName(name, row.instruction +
                                        (row.wrongPath ? ", wrong path, thrown away: " : ": ") +
                                        stageList(row));
        Grid::SetRow(name, static_cast<int32_t>(r + 1));
        grid.Children().Append(name);

        for (std::size_t k = 0; k < row.cells.size(); ++k) {
            auto const& cell = row.cells[k];
            if (cell.kind == CellKind::Empty) {
                continue;
            }
            // The current cycle's cells get a strong outline (the "...Now" styles).
            bool const current = static_cast<int>(k) + 1 == now;
            Border box;
            wchar_t const* textStyle = L"DimText";
            switch (cell.kind) {
            case CellKind::Stage:
                box.Style(ui::style(current ? L"PipeStageNow" : L"PipeStage"));
                textStyle = L"OnAccentText";
                break;
            case CellKind::Waiting:
                box.Style(ui::style(current ? L"PipeWaitNow" : L"PipeWait"));
                textStyle = L"CautionText";
                break;
            default:
                box.Style(ui::style(current ? L"PipeFlushNow" : L"PipeFlush"));
                break;
            }
            auto label = ui::text(cell.text, textStyle);
            label.HorizontalAlignment(HorizontalAlignment::Center);
            if (cell.kind == CellKind::Flushed) {
                label.TextDecorations(Windows::UI::Text::TextDecorations::Strikethrough);
            }
            box.Child(label);
            Grid::SetRow(box, static_cast<int32_t>(r + 1));
            Grid::SetColumn(box, static_cast<int32_t>(k + 1));
            grid.Children().Append(box);
        }
    }
    ContentPanel().Children().Append(grid);
    scrollToCycle(now);
}

void InsideCpuPage::scrollToCycle(int cycle) {
    // Wait until the new grid has been measured, then bring the current column into view.
    DispatcherQueue().TryEnqueue([weak = get_weak(), cycle] {
        if (auto self = weak.get()) {
            auto scroller = self->ContentScroller();
            double const right = kNameWidth + kCellWidth * cycle;
            double const width = scroller.ViewportWidth();
            double target = scroller.HorizontalOffset();
            if (right > target + width) {
                target = right - width + kCellWidth * 2;
            } else if (right - kCellWidth < target + kNameWidth) {
                target = std::max(0.0, right - kNameWidth - kCellWidth * 3);
            }
            scroller.ChangeView(Windows::Foundation::IReference<double>(target), nullptr, nullptr,
                                true);
        }
    });
}

void InsideCpuPage::drawOutOfOrder(InsideCpuViewModel const& vm) {
    auto panel = ContentPanel();
    panel.Children().Append(ui::text(vm.outOfOrderNote(), L"WrapText"));

    std::initializer_list<double> const widths = {180, 110, 60, 60, 60, 70, 0};
    panel.Children().Append(rowFrame(headerRow(widths, {"Instruction", "Renamed", "Enters", "Runs",
                                                        "Done", "Retires", "Had to wait for"}),
                                     false));
    for (auto const& r : vm.oooRows()) {
        auto grid = ui::row(widths);
        ui::place(grid, ui::text(r.instruction, L"CellText"), 0);
        ui::place(grid, ui::text(r.renamed, L"DimText"), 1);
        auto number = [](int value, bool reached) {
            return ui::text(value == 0 ? "-" : std::to_string(value),
                            reached ? L"ChangedText" : L"DimText");
        };
        ui::place(grid, number(r.dispatch, r.dispatched), 2);
        ui::place(grid, number(r.issue, r.issued), 3);
        ui::place(grid, number(r.complete, r.completed), 4);
        ui::place(grid, number(r.commit, r.committed), 5);
        auto why = ui::text(r.waitedFor, L"DimText");
        why.TextWrapping(TextWrapping::Wrap);
        ui::place(grid, why, 6);
        ui::setAccessibleName(
            grid, r.instruction + ". Enters in cycle " + std::to_string(r.dispatch) +
                      ", runs in cycle " + std::to_string(r.issue) + ", done in cycle " +
                      std::to_string(r.complete) + ", retires in cycle " +
                      std::to_string(r.commit) + (r.committed ? ". Retired." : "."));
        panel.Children().Append(rowFrame(grid, r.issued && !r.completed));
    }

    panel.Children().Append(heading("Reorder buffer now"));
    Grid rob;
    rob.ColumnSpacing(8);
    rob.RowSpacing(8);
    for (int c = 0; c < 4; ++c) {
        ColumnDefinition d;
        d.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        rob.ColumnDefinitions().Append(d);
    }
    auto const slots = vm.rob();
    for (std::size_t i = 0; i < (slots.size() + 3) / 4; ++i) {
        RowDefinition d;
        d.Height(GridLengthHelper::Auto());
        rob.RowDefinitions().Append(d);
    }
    for (std::size_t i = 0; i < slots.size(); ++i) {
        auto const& slot = slots[i];
        Border box;
        box.Style(ui::style(slot.state == RobState::Running ? L"SlotRunning"
                            : slot.state == RobState::Done  ? L"SlotDone"
                                                            : L"Card"));
        box.MinHeight(56);
        StackPanel inside;
        inside.Children().Append(
            ui::text(slot.instruction.empty() ? "-" : slot.instruction,
                     slot.state == RobState::Empty ? L"DimText" : L"CellText"));
        inside.Children().Append(ui::text(slot.stateText, L"LabelText"));
        box.Child(inside);
        ui::setAccessibleName(box, "Slot " + std::to_string(i + 1) + ": " +
                                       (slot.instruction.empty() ? "" : slot.instruction + ", ") +
                                       slot.stateText);
        Grid::SetRow(box, static_cast<int32_t>(i / 4));
        Grid::SetColumn(box, static_cast<int32_t>(i % 4));
        rob.Children().Append(box);
    }
    panel.Children().Append(rob);
}

void InsideCpuPage::drawBranches(InsideCpuViewModel const& vm) {
    auto panel = ContentPanel();
    panel.Children().Append(heading("What the predictor remembers"));
    StackPanel states;
    states.Orientation(Orientation::Horizontal);
    states.Spacing(8);
    for (auto const& box : vm.predictorStates()) {
        Border b;
        b.Style(ui::style(box.current ? L"FlagOn" : L"FlagOff"));
        b.Padding(ThicknessHelper::FromLengths(12, 8, 12, 8));
        b.Child(ui::text(box.label, box.current ? L"OnAccentText" : L"DimText"));
        ui::setAccessibleName(b, box.label + (box.current ? ", current state" : ""));
        states.Children().Append(b);
    }
    panel.Children().Append(states);
    panel.Children().Append(ui::text(vm.predictorNote(), L"WrapText"));

    panel.Children().Append(heading("Each time the branch runs"));
    std::initializer_list<double> const widths = {90, 100, 100, 170, 0};
    panel.Children().Append(rowFrame(
        headerRow(widths, {"Branch", "Guess", "Really", "Result", "Predictor after"}), false));
    for (auto const& r : vm.branchRows()) {
        auto grid = ui::row(widths);
        ui::place(grid, ui::text(r.run, r.shown ? L"CellText" : L"DimText"), 0);
        ui::place(grid, ui::text(r.guess, L"CellText"), 1);
        ui::place(grid, ui::text(r.actual, L"CellText"), 2);
        wchar_t const* resultStyle = L"DimText";
        if (r.shown) {
            resultStyle = r.correct ? L"ChangedText" : L"CautionText";
        }
        ui::place(grid, ui::text(r.result, resultStyle), 3);
        ui::place(grid, ui::text(r.after, L"DimText"), 4);
        ui::setAccessibleName(grid, r.shown ? r.run + ": guessed " + r.guess + ", really " +
                                                  r.actual + ", " + r.result
                                            : r.run + ": not run yet");
        panel.Children().Append(rowFrame(grid, r.current));
    }
    panel.Children().Append(ui::text(
        "A wrong guess costs " + std::to_string(InsideCpuViewModel::kMispredictCost) +
            " cycles here, because the branch is checked in the execute stage. Real processors "
            "with long pipelines lose 15 or more.",
        L"LabelText"));
}

void InsideCpuPage::drawCache(InsideCpuViewModel const& vm) {
    auto panel = ContentPanel();
    panel.Children().Append(ui::text(vm.cacheShape(), L"WrapText"));

    panel.Children().Append(heading("How the address is split"));
    StackPanel split;
    split.Orientation(Orientation::Horizontal);
    split.Spacing(8);
    for (auto const& s : vm.addressSplit()) {
        split.Children().Append(statCard(s.label, s.value));
    }
    panel.Children().Append(split);

    Grid columns;
    columns.ColumnSpacing(24);
    ColumnDefinition left;
    left.Width(GridLengthHelper::FromValueAndType(3, GridUnitType::Star));
    ColumnDefinition right;
    right.Width(GridLengthHelper::FromValueAndType(2, GridUnitType::Star));
    columns.ColumnDefinitions().Append(left);
    columns.ColumnDefinitions().Append(right);

    StackPanel lines;
    lines.Spacing(2);
    lines.Children().Append(heading("Cache lines now"));
    std::initializer_list<double> const widths = {50, 50, 80, 0};
    lines.Children().Append(rowFrame(headerRow(widths, {"Set", "Way", "Tag", "Holds"}), false));
    for (auto const& l : vm.cacheLines()) {
        auto grid = ui::row(widths);
        ui::place(grid, ui::text(std::to_string(l.set), L"CellText"), 0);
        ui::place(grid, ui::text(std::to_string(l.way), L"CellText"), 1);
        ui::place(grid, ui::text(l.tag, l.valid ? L"CellText" : L"DimText"), 2);
        ui::place(
            grid,
            ui::text(l.range + (l.dirty ? "  (changed)" : ""), l.valid ? L"CellText" : L"DimText"),
            3);
        ui::setAccessibleName(grid,
                              "Set " + std::to_string(l.set) + " way " + std::to_string(l.way) +
                                  ": " + (l.valid ? "holds " + l.range : "empty") +
                                  (l.dirty ? ", changed" : "") + (l.lastUsed ? ", just used" : ""));
        lines.Children().Append(rowFrame(grid, l.lastUsed));
    }
    Grid::SetColumn(lines, 0);
    columns.Children().Append(lines);

    StackPanel reads;
    reads.Spacing(2);
    reads.Children().Append(heading("Reads"));
    for (auto const& r : vm.cacheReads()) {
        auto grid = ui::row({120, 0});
        auto const shownAddress = (r.write ? "write " : "") + r.address;
        ui::place(grid, ui::text(shownAddress, r.shown ? L"CellText" : L"DimText"), 0);
        ui::place(grid, ui::text(r.result, r.hit ? L"ChangedText" : L"CautionText"), 1);
        ui::setAccessibleName(grid, shownAddress + (r.shown ? ": " + r.result : ": not done yet"));
        reads.Children().Append(rowFrame(grid, r.current));
    }
    Grid::SetColumn(reads, 1);
    columns.Children().Append(reads);
    panel.Children().Append(columns);

    panel.Children().Append(ui::text("On a typical PC a hit in the first-level cache takes "
                                     "about 4 cycles, the second level about 14, and main "
                                     "memory about 200.",
                                     L"LabelText"));
}

void InsideCpuPage::drawCompare(InsideCpuViewModel const& vm) {
    // F-UA11: the same program and reads with two sets of settings, as bars side by side.
    constexpr double kBarWidth = 360; // the longer of the two bars
    auto panel = ContentPanel();
    auto const runA = vm.runA();
    if (!runA) {
        panel.Children().Append(ui::text(text("inside.compare.howTo"), L"WrapText"));
        StackPanel buttons;
        buttons.Orientation(Orientation::Horizontal);
        buttons.Spacing(8);
        Button keep;
        keep.Content(box_value(ui::wide(text("inside.keepRunA"))));
        keep.Click([weak = get_weak()](auto const&, auto const&) {
            if (auto self = weak.get()) {
                self->OnKeepRunA(nullptr, nullptr);
            }
        });
        Button presets;
        presets.Content(box_value(ui::wide(text("inside.comparePresets"))));
        presets.Click([weak = get_weak()](auto const&, auto const&) {
            if (auto self = weak.get()) {
                self->OnComparePresets(nullptr, nullptr);
            }
        });
        buttons.Children().Append(presets);
        buttons.Children().Append(keep);
        panel.Children().Append(buttons);
        return;
    }
    panel.Children().Append(ui::text(text("inside.compare.intro"), L"WrapText"));

    // What each run used.
    Grid who;
    who.ColumnSpacing(12);
    for (int k = 0; k < 2; ++k) {
        ColumnDefinition column;
        column.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        who.ColumnDefinitions().Append(column);
    }
    auto describeRun = [&](std::string_view title, cpulab::viewmodel::InsideSettings const& st,
                           wchar_t const* barStyle, int column) {
        StackPanel box;
        box.Spacing(4);
        StackPanel titleRow;
        titleRow.Orientation(Orientation::Horizontal);
        titleRow.Spacing(8);
        Border swatch;
        swatch.Style(ui::style(barStyle));
        swatch.Width(22);
        titleRow.Children().Append(swatch);
        titleRow.Children().Append(heading(std::string(title)));
        box.Children().Append(titleRow);
        for (auto const& line : InsideCpuViewModel::describe(st)) {
            box.Children().Append(ui::text(line, L"LabelText"));
        }
        Grid::SetColumn(box, column);
        who.Children().Append(box);
    };
    describeRun(text("inside.runA"), *runA, L"CompareBarA", 0);
    describeRun(text("inside.runB"), vm.settings(), L"CompareBarB", 1);
    panel.Children().Append(who);

    // One pair of bars for each measure.
    for (auto const& row : vm.compareRows()) {
        StackPanel group;
        group.Spacing(4);
        group.Children().Append(heading(row.label));
        double const most = std::max({row.aValue, row.bValue, 1.0});
        auto bar = [&](std::string_view name, std::string const& value, double amount,
                       wchar_t const* barStyle) {
            auto line = ui::row({70, kBarWidth + 12, 0});
            ui::place(line, ui::text(name, L"LabelText"), 0);
            Border b;
            b.Style(ui::style(barStyle));
            b.Width(std::max(2.0, kBarWidth * amount / most));
            ui::place(line, b, 1);
            ui::place(line, ui::text(value, L"CellText"), 2);
            ui::setAccessibleName(line, row.label + ", " + std::string(name) + ": " + value);
            group.Children().Append(line);
        };
        bar(text("inside.runA"), row.a, row.aValue, L"CompareBarA");
        bar(text("inside.runBShort"), row.b, row.bValue, L"CompareBarB");
        group.Children().Append(ui::text(row.verdict, L"StrongText"));
        panel.Children().Append(group);
    }
}

} // namespace winrt::CpuLab::implementation
