// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "InspectorPage.xaml.h"

#if __has_include("InspectorPage.g.cpp")
#include "InspectorPage.g.cpp"
#endif

#include "AppState.h"
#include "Ui.h"
#include "cpulab/core/NumberTools.hpp"
#include "cpulab/viewmodel/Format.hpp"

#include <cstdio>

namespace winrt::CpuLab::implementation {

namespace ui = CpuLabApp::ui;
namespace dt = Windows::ApplicationModel::DataTransfer;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using CpuLabApp::AppState;

namespace {

constexpr std::size_t kHexRows = 64;
constexpr std::size_t kMaxSearchResults = 1000;
constexpr std::size_t kMaxEntropyColumns = 120;

std::string offsetText(std::uint64_t offset) {
    return "0x" + cpulab::viewmodel::hex(offset, 8);
}

/// Marks a row with the file offset it stands for, so a click can show those bytes.
void tagOffset(FrameworkElement const& element, std::uint64_t offset) {
    element.Tag(box_value(offset));
}

/// A bold first row with column names.
Grid titleRow(std::initializer_list<double> widths, std::initializer_list<char const*> titles) {
    auto grid = ui::row(widths);
    int column = 0;
    for (char const* title : titles) {
        ui::place(grid, ui::text(title, L"StrongText"), column++);
    }
    return grid;
}

} // namespace

void InspectorPage::InitializeComponent() {
    InspectorPageT<InspectorPage>::InitializeComponent();
    drawAll();
}

void InspectorPage::OnOpen(IInspectable const&, RoutedEventArgs const&) {
    std::optional<std::filesystem::path> path;
    try {
        path = ui::pickOpenFile(
            AppState::instance().window,
            {{L"Programs and libraries", L"*.exe;*.dll;*.sys;*.com;*.efi;*.so;*.o;*.elf;*.bin"},
             {L"All files", L"*.*"}});
    } catch (hresult_error const& error) {
        showProblem(L"The Open window could not be shown", error.message());
        return;
    }
    if (path) {
        openPath(*path);
    }
}

void InspectorPage::OnFileDragOver(IInspectable const&, DragEventArgs const& args) {
    if (args.DataView().Contains(dt::StandardDataFormats::StorageItems())) {
        args.AcceptedOperation(dt::DataPackageOperation::Copy);
        args.DragUIOverride().Caption(L"Inspect this file");
    }
}

fire_and_forget InspectorPage::OnFileDrop(IInspectable const&, DragEventArgs const& args) {
    auto strong = get_strong();
    auto view = args.DataView();
    if (!view.Contains(dt::StandardDataFormats::StorageItems())) {
        co_return;
    }
    auto deferral = args.GetDeferral();
    auto items = co_await view.GetStorageItemsAsync();
    deferral.Complete();
    if (items.Size() == 0) {
        co_return;
    }
    auto file = items.GetAt(0).try_as<Windows::Storage::StorageFile>();
    if (!file) {
        showProblem(L"That is a folder", L"Drop one file to inspect it.");
        co_return;
    }
    openPath(std::filesystem::path{std::wstring{file.Path()}});
}

fire_and_forget InspectorPage::openPath(std::filesystem::path path) {
    auto strong = get_strong();
    if (opening_) {
        co_return; // one file at a time
    }
    opening_ = true;
    FileNameText().Text(L"Opening " + hstring{path.filename().wstring()} + L"...");

    apartment_context uiThread;
    co_await resume_background();
    std::string error;
    std::optional<cpulab::viewmodel::InspectorViewModel> loaded;
    try {
        if (auto bytes = ui::readFile(path, error)) {
            loaded.emplace();
            loaded->open(ui::narrow(hstring{path.filename().wstring()}), std::move(*bytes));
        }
    } catch (std::exception const&) {
        loaded.reset();
        error = "There is not enough memory to open this file.";
    }
    co_await uiThread;

    opening_ = false;
    if (!loaded) {
        drawAll();
        showProblem(L"The file could not be opened", ui::wide(error));
        co_return;
    }
    AppState::instance().inspector() = std::move(*loaded);
    hexStart_ = 0;
    StringFilter().Text(L"");
    SearchResults().Items().Clear();
    SearchSummary().Text(L"");
    InspectorTabs().SelectedIndex(0);
    drawAll();
}

void InspectorPage::drawAll() {
    auto const& vm = AppState::instance().inspector();
    const bool has = vm.hasFile();
    EmptyPanel().Visibility(has ? Microsoft::UI::Xaml::Visibility::Collapsed
                                : Microsoft::UI::Xaml::Visibility::Visible);
    ContentGrid().Visibility(has ? Microsoft::UI::Xaml::Visibility::Visible
                                 : Microsoft::UI::Xaml::Visibility::Collapsed);
    if (!has) {
        FileNameText().Text(L"");
        return;
    }
    FileNameText().Text(
        ui::wide(vm.fileName() + "  (" + cpulab::viewmodel::fileSize(vm.byteCount()) + ")"));

    std::string problems;
    for (auto const& problem : vm.problems()) {
        problems += (problems.empty() ? "" : "\n") + problem;
    }
    ProblemsBar().Severity(InfoBarSeverity::Warning);
    ProblemsBar().Title(L"Parts of this file look damaged or unusual");
    ProblemsBar().Message(ui::wide(problems));
    ProblemsBar().IsOpen(!problems.empty());

    strings_ = vm.strings(); // found once per file, then filtered as the user types
    drawSummary();
    drawLayout();
    drawEntropy();
    drawHeader();
    drawSections();
    drawEmbedded();
    drawStrings();
    showBytesAt(hexStart_, false);
}

void InspectorPage::drawSummary() {
    auto children = SummaryPanel().Children();
    children.Clear();
    for (auto const& row : AppState::instance().inspector().summary()) {
        auto grid = ui::row({120, 0});
        ui::place(grid, ui::text(row.label, L"LabelText"), 0);
        ui::place(grid, ui::text(row.value, L"WrapText"), 1);
        ui::setAccessibleName(grid, row.label + ": " + row.value);
        children.Append(grid);
    }
}

void InspectorPage::drawLayout() {
    auto const& regions = AppState::instance().inspector().layout();
    auto bar = LayoutBar();
    bar.Children().Clear();
    bar.ColumnDefinitions().Clear();
    auto items = RegionList().Items();
    items.Clear();

    int index = 0;
    for (auto const& region : regions) {
        wchar_t key[16];
        std::swprintf(key, 16, L"Region%d", index % 5);

        ColumnDefinition column;
        column.Width(
            GridLengthHelper::FromValueAndType(std::max(region.share, 0.004), GridUnitType::Star));
        bar.ColumnDefinitions().Append(column);
        Border block;
        block.Style(ui::style(key));
        const auto description =
            region.label + ": " + region.start + " to " + region.end + ", " + region.size;
        ToolTipService::SetToolTip(block, box_value(ui::wide(description)));
        ui::setAccessibleName(block, description);
        Grid::SetColumn(block, index);
        bar.Children().Append(block);

        auto grid = ui::row({14, 0, 150});
        Border swatch;
        swatch.Style(ui::style(key));
        swatch.Width(12);
        swatch.Height(12);
        swatch.CornerRadius({3, 3, 3, 3});
        ui::place(grid, swatch, 0);
        ui::place(grid, ui::text(region.label, L"WrapText"), 1);
        ui::place(grid, ui::text(region.start + " - " + region.end, L"DimText"), 2);
        ui::setAccessibleName(grid, description);
        tagOffset(grid, region.startOffset);
        items.Append(grid);
        ++index;
    }
}

void InspectorPage::drawEntropy() {
    const auto values = AppState::instance().inspector().entropy();
    auto strip = EntropyStrip();
    strip.Children().Clear();
    strip.ColumnDefinitions().Clear();
    if (values.empty()) {
        return;
    }
    // Several 256-byte blocks share one column on big files; a column shows its most random block.
    const std::size_t perColumn = (values.size() + kMaxEntropyColumns - 1) / kMaxEntropyColumns;
    int column = 0;
    for (std::size_t first = 0; first < values.size(); first += perColumn) {
        const std::size_t last = std::min(values.size(), first + perColumn);
        double highest = 0.0;
        for (std::size_t i = first; i < last; ++i) {
            highest = std::max(highest, values[i]);
        }
        ColumnDefinition definition;
        definition.Width(GridLengthHelper::FromValueAndType(1.0, GridUnitType::Star));
        strip.ColumnDefinitions().Append(definition);
        Border block;
        block.Style(ui::style(highest < 4.0   ? L"EntropyLow"
                              : highest < 6.5 ? L"EntropyMid"
                                              : L"EntropyHigh"));
        char tip[96];
        std::snprintf(tip, sizeof tip, "Bytes 0x%llX to 0x%llX: entropy %.1f of 8",
                      static_cast<unsigned long long>(first * 256),
                      static_cast<unsigned long long>(last * 256), highest);
        ToolTipService::SetToolTip(block, box_value(ui::wide(tip)));
        Grid::SetColumn(block, column++);
        strip.Children().Append(block);
    }
}

void InspectorPage::drawHeader() {
    auto items = HeaderList().Items();
    items.Clear();
    const std::initializer_list<double> widths{190, 90, 190, 0};
    items.Append(titleRow(widths, {"Field", "Offset", "Value", "Meaning"}));
    for (auto const& field : AppState::instance().inspector().headerFields()) {
        auto grid = ui::row(widths);
        ui::place(grid, ui::text(field.name, L"CellText"), 0);
        ui::place(grid, ui::text(field.offset, L"DimText"), 1);
        ui::place(grid, ui::text(field.value, L"ChangedText"), 2);
        ui::place(grid, ui::text(field.meaning, L"WrapText"), 3);
        ui::setAccessibleName(grid, field.name + " at " + field.offset + " is " + field.value +
                                        ". " + field.meaning);
        tagOffset(grid, field.offsetValue);
        items.Append(grid);
    }
}

void InspectorPage::drawSections() {
    auto items = SectionList().Items();
    items.Clear();
    auto const& sections = AppState::instance().inspector().sections();
    if (sections.empty()) {
        items.Append(ui::text("This file has no sections.", L"LabelText"));
        return;
    }
    const std::initializer_list<double> widths{100, 100, 100, 150, 0};
    items.Append(titleRow(widths, {"Name", "File start", "File end", "Memory address", "Can be"}));
    for (auto const& section : sections) {
        auto grid = ui::row(widths);
        ui::place(grid, ui::text(section.name, L"ChangedText"), 0);
        ui::place(grid, ui::text(section.fileStart, L"CellText"), 1);
        ui::place(grid, ui::text(section.fileEnd, L"CellText"), 2);
        ui::place(grid, ui::text(section.memoryAddress, L"DimText"), 3);
        ui::place(grid, ui::text(section.flags, L"WrapText"), 4);
        ui::setAccessibleName(grid, "Section " + section.name + " from " + section.fileStart +
                                        " to " + section.fileEnd + ", " + section.flags);
        tagOffset(grid, section.fileOffset);
        items.Append(grid);
    }
}

void InspectorPage::drawEmbedded() {
    auto items = EmbeddedList().Items();
    items.Clear();
    auto const& headers = AppState::instance().inspector().embeddedHeaders();
    if (headers.empty()) {
        items.Append(ui::text("No other file headers were found inside this file.", L"LabelText"));
        return;
    }
    const std::initializer_list<double> widths{100, 170, 80, 0};
    items.Append(titleRow(widths, {"Offset", "Looks like", "Match", "Note"}));
    for (auto const& header : headers) {
        auto grid = ui::row(widths);
        ui::place(grid, ui::text(header.offset, L"CellText"), 0);
        ui::place(grid, ui::text(header.name, L"ChangedText"), 1);
        ui::place(grid, ui::text(header.confidence, L"DimText"), 2);
        ui::place(grid, ui::text(header.note, L"WrapText"), 3);
        ui::setAccessibleName(grid, header.name + " at " + header.offset + ", " +
                                        header.confidence + " match. " + header.note);
        tagOffset(grid, header.offsetValue);
        items.Append(grid);
    }
}

void InspectorPage::drawStrings() {
    const auto filter = ui::narrow(StringFilter().Text());
    std::vector<IInspectable> rows;
    stringOffsets_.clear();
    std::size_t total = 0;
    for (auto const& row : strings_) {
        ++total;
        if (!filter.empty() && row.text.find(filter) == std::string::npos) {
            continue;
        }
        rows.push_back(box_value(
            ui::wide(row.offset + "  " + (row.encoding == "ASCII" ? "A " : "U ") + row.text)));
        stringOffsets_.push_back(row.offsetValue);
    }
    StringList().ItemsSource(single_threaded_observable_vector<IInspectable>(std::move(rows)));
    const auto shown = stringOffsets_.size();
    StringCount().Text(filter.empty()
                           ? to_hstring(total) + L" strings. A = ASCII, U = UTF-16."
                           : to_hstring(shown) + L" of " + to_hstring(total) + L" strings match.");
}

void InspectorPage::OnStringFilterChanged(IInspectable const&, TextChangedEventArgs const&) {
    drawStrings();
}

void InspectorPage::OnStringClick(IInspectable const&, ItemClickEventArgs const& args) {
    uint32_t index = 0;
    if (StringList().Items().IndexOf(args.ClickedItem(), index) && index < stringOffsets_.size()) {
        showBytesAt(stringOffsets_[index], true);
    }
}

void InspectorPage::OnOffsetItemClick(IInspectable const&, ItemClickEventArgs const& args) {
    if (auto element = args.ClickedItem().try_as<FrameworkElement>()) {
        if (auto tag = element.Tag()) {
            showBytesAt(unbox_value<std::uint64_t>(tag), true);
        }
    }
}

void InspectorPage::showBytesAt(std::uint64_t offset, bool switchTab) {
    auto const& vm = AppState::instance().inspector();
    if (!vm.hasFile()) {
        return;
    }
    const std::uint64_t size = vm.byteCount();
    hexStart_ = std::min(offset, size == 0 ? 0 : size - 1) & ~std::uint64_t{0xF};
    std::vector<IInspectable> rows;
    for (auto const& row : vm.hexRows(hexStart_, kHexRows)) {
        rows.push_back(box_value(ui::wide(row.offsetText + "  " + row.hexText + "  " + row.ascii)));
    }
    HexList().ItemsSource(single_threaded_observable_vector<IInspectable>(std::move(rows)));
    HexOffsetBox().PlaceholderText(ui::wide(offsetText(hexStart_)));
    if (switchTab) {
        InspectorTabs().SelectedItem(HexTab());
    }
}

void InspectorPage::OnHexGo(IInspectable const&, RoutedEventArgs const&) {
    showTypedOffset();
}

void InspectorPage::showTypedOffset() {
    const auto value = cpulab::parseHex(ui::narrow(HexOffsetBox().Text()));
    if (!value) {
        showProblem(L"That is not an offset", L"Type a file offset in hex, such as 3C or 0x400.");
        return;
    }
    if (*value >= AppState::instance().inspector().byteCount()) {
        showProblem(L"That offset is past the end of the file",
                    ui::wide("The file ends at " +
                             offsetText(AppState::instance().inspector().byteCount()) + "."));
        return;
    }
    ProblemsBar().IsOpen(false);
    showBytesAt(*value, false);
}

void InspectorPage::OnHexOffsetKeyDown(IInspectable const&, Input::KeyRoutedEventArgs const& args) {
    if (args.Key() == Windows::System::VirtualKey::Enter) {
        args.Handled(true);
        showTypedOffset();
    }
}

void InspectorPage::OnHexPrevious(IInspectable const&, RoutedEventArgs const&) {
    const std::uint64_t page = kHexRows * 16;
    showBytesAt(hexStart_ > page ? hexStart_ - page : 0, false);
}

void InspectorPage::OnHexNext(IInspectable const&, RoutedEventArgs const&) {
    const std::uint64_t page = kHexRows * 16;
    if (hexStart_ + page < AppState::instance().inspector().byteCount()) {
        showBytesAt(hexStart_ + page, false);
    }
}

void InspectorPage::OnSearch(IInspectable const&, RoutedEventArgs const&) {
    search();
}

void InspectorPage::OnFindShortcut(Input::KeyboardAccelerator const&,
                                   Input::KeyboardAcceleratorInvokedEventArgs const& args) {
    args.Handled(true);
    InspectorTabs().SelectedItem(SearchTab());
    SearchBox().Focus(FocusState::Keyboard);
    SearchBox().SelectAll();
}

void InspectorPage::OnSearchKeyDown(IInspectable const&, Input::KeyRoutedEventArgs const& args) {
    if (args.Key() == Windows::System::VirtualKey::Enter) {
        args.Handled(true);
        search();
    }
}

void InspectorPage::search() {
    auto const& vm = AppState::instance().inspector();
    auto items = SearchResults().Items();
    items.Clear();
    const auto query = ui::narrow(SearchBox().Text());
    if (query.empty()) {
        SearchSummary().Text(L"Type something to find.");
        return;
    }
    const bool asText = SearchKind().SelectedIndex() == 0;
    const auto found = vm.search(query, asText);
    if (!found) {
        SearchSummary().Text(ui::wide(found.error()));
        return;
    }
    auto const& offsets = found.value();
    SearchSummary().Text(offsets.empty() ? hstring{L"Not found."}
                         : offsets.size() > kMaxSearchResults
                             ? L"Found " + to_hstring(offsets.size()) + L" times. The first " +
                                   to_hstring(kMaxSearchResults) + L" are listed."
                             : L"Found " + to_hstring(offsets.size()) +
                                   (offsets.size() == 1 ? L" time." : L" times."));
    for (std::size_t i = 0; i < offsets.size() && i < kMaxSearchResults; ++i) {
        auto line = ui::text("Found at " + offsetText(offsets[i]), L"CellText");
        tagOffset(line, offsets[i]);
        items.Append(line);
    }
    if (auto peer =
            Automation::Peers::FrameworkElementAutomationPeer::FromElement(SearchSummary())) {
        peer.RaiseAutomationEvent(Automation::Peers::AutomationEvents::LiveRegionChanged);
    }
}

void InspectorPage::showProblem(wchar_t const* title, hstring const& message) {
    ProblemsBar().Severity(InfoBarSeverity::Error);
    ProblemsBar().Title(title);
    ProblemsBar().Message(message);
    ProblemsBar().IsOpen(true);
}

} // namespace winrt::CpuLab::implementation
