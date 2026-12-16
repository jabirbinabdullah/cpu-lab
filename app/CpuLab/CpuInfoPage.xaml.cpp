// SPDX-License-Identifier: GPL-2.0-only
#include "pch.h"
#include "CpuInfoPage.xaml.h"

#if __has_include("CpuInfoPage.g.cpp")
#include "CpuInfoPage.g.cpp"
#endif

#include "AppState.h"
#include "Ui.h"

namespace winrt::CpuLab::implementation {

namespace ui = CpuLabApp::ui;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

void CpuInfoPage::InitializeComponent() {
    CpuInfoPageT<CpuInfoPage>::InitializeComponent();
    auto const& info = CpuLabApp::AppState::instance().cpuInfo();

    for (auto const& [label, value] : info.summary()) {
        auto grid = ui::row({160, 0});
        ui::place(grid, ui::text(label, L"LabelText"), 0);
        ui::place(grid, ui::text(value, L"WrapText"), 1);
        ui::setAccessibleName(grid, label + ": " + value);
        SummaryPanel().Children().Append(grid);
    }

    for (auto const& note : info.notes()) {
        InfoBar bar;
        bar.Severity(InfoBarSeverity::Informational);
        bar.Message(ui::wide(note));
        bar.IsClosable(false);
        bar.IsOpen(true);
        NotesPanel().Children().Append(bar);
    }

    for (auto const& group : info.groups()) {
        std::size_t present = 0;
        StackPanel rows;
        rows.Spacing(2);
        for (auto const& feature : group.features) {
            if (feature.present) {
                ++present;
            }
            auto grid = ui::row({28, 120, 0, 150});
            ui::place(grid,
                      ui::text(feature.present ? "✓" : "–",
                               feature.present ? L"ChangedText" : L"DimText"),
                      0);
            ui::place(grid, ui::text(feature.name, L"StrongText"), 1);
            ui::place(grid, ui::text(feature.description, L"WrapText"), 2);
            ui::place(grid, ui::text(feature.sandbox, L"DimText"), 3);
            ui::setAccessibleName(
                grid, feature.name + (feature.present ? ", supported. " : ", not supported. ") +
                          feature.description +
                          (feature.sandbox.empty() ? "" : ". " + feature.sandbox));
            rows.Children().Append(grid);
        }
        Expander expander;
        expander.Header(box_value(ui::wide(group.name + "  (" + std::to_string(present) + " of " +
                                           std::to_string(group.features.size()) + " supported)")));
        expander.Content(rows);
        expander.IsExpanded(true);
        expander.HorizontalAlignment(HorizontalAlignment::Stretch);
        expander.HorizontalContentAlignment(HorizontalAlignment::Stretch);
        GroupsPanel().Children().Append(expander);
    }
}

} // namespace winrt::CpuLab::implementation
