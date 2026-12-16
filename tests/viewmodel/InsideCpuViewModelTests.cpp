// SPDX-License-Identifier: GPL-2.0-only
// Tests for the Inside the CPU page's data (Phase 5): what each tab shows, step by step.
#include "cpulab/viewmodel/InsideCpuViewModel.hpp"

#include <algorithm>
#include <gtest/gtest.h>

namespace cpulab::viewmodel {
namespace {

bool says(const std::vector<std::string>& lines, std::string_view part) {
    return std::any_of(lines.begin(), lines.end(),
                       [&](const std::string& l) { return l.find(part) != std::string::npos; });
}

std::string stat(const std::vector<InsideStat>& stats, std::string_view label) {
    for (const auto& s : stats) {
        if (s.label == label) {
            return s.value;
        }
    }
    return "(missing)";
}

std::size_t onIndex(const std::vector<InsideOption>& options) {
    for (std::size_t i = 0; i < options.size(); ++i) {
        if (options[i].on) {
            return i;
        }
    }
    return options.size();
}

// ---- Stepping ----

TEST(InsideCpu, StartsOnThePipelineAtCycleOne) {
    InsideCpuViewModel vm;
    EXPECT_EQ(vm.tab(), InsideTab::Pipeline);
    EXPECT_EQ(vm.position(), 1);
    EXPECT_EQ(vm.unit(), "cycle");
    EXPECT_EQ(vm.positionText(), "Cycle 1 of " + std::to_string(vm.pipelineCycles()));
    EXPECT_EQ(vm.program(), InsideCpuViewModel::exampleProgram());
}

TEST(InsideCpu, StepsStayInsideTheRun) {
    InsideCpuViewModel vm;
    vm.previous();
    EXPECT_EQ(vm.position(), 1);
    vm.next();
    EXPECT_EQ(vm.position(), 2);
    vm.toLast();
    EXPECT_EQ(vm.position(), vm.last());
    vm.next();
    EXPECT_EQ(vm.position(), vm.last());
    vm.toFirst();
    EXPECT_EQ(vm.position(), 1);
}

TEST(InsideCpu, ChangingTabStartsAtItsBeginning) {
    InsideCpuViewModel vm;
    vm.toLast();
    vm.setTab(InsideTab::Branches);
    EXPECT_EQ(vm.position(), 0);
    EXPECT_EQ(vm.unit(), "branch");
    vm.setTab(InsideTab::Cache);
    EXPECT_EQ(vm.position(), 0);
    EXPECT_EQ(vm.positionText(), "Read 0 of 9");
    vm.setTab(InsideTab::OutOfOrder);
    EXPECT_EQ(vm.position(), 1);
}

// ---- Pipeline ----

TEST(InsidePipeline, OnlyCyclesReachedSoFarAreDrawn) {
    InsideCpuViewModel vm;
    const auto rows = vm.pipelineRows();
    ASSERT_FALSE(rows.empty());
    ASSERT_EQ(rows[0].cells.size(), static_cast<std::size_t>(vm.pipelineCycles()));
    EXPECT_EQ(rows[0].cells[0].text, "IF");
    EXPECT_EQ(rows[0].cells[0].kind, CellKind::Stage);
    EXPECT_EQ(rows[0].cells[1].kind, CellKind::Empty); // cycle 2 is not reached yet
    EXPECT_EQ(rows[1].cells[0].kind, CellKind::Empty);

    vm.toLast();
    const auto all = vm.pipelineRows();
    EXPECT_EQ(all[0].cells[4].text, "WB");
    EXPECT_EQ(all[1].cells[1].text, "IF");
}

TEST(InsidePipeline, LoadUseWaitIsShownAndExplained) {
    InsideCpuViewModel vm;
    vm.toLast();
    const auto rows = vm.pipelineRows();
    // Row 3 is "add r1, r1, r3", right after the load of r1: one waiting cell in ID.
    ASSERT_GE(rows.size(), 4U);
    EXPECT_NE(rows[3].instruction.find("add"), std::string::npos);
    const auto waits =
        std::count_if(rows[3].cells.begin(), rows[3].cells.end(),
                      [](const PipelineCell& c) { return c.kind == CellKind::Waiting; });
    EXPECT_EQ(waits, 1);

    vm.toFirst();
    bool explained = false;
    for (int c = 1; c <= vm.last(); ++c, vm.next()) {
        explained = explained || says(vm.explanation(), "load-use hazard");
    }
    EXPECT_TRUE(explained);
}

TEST(InsidePipeline, ForwardingSavesCycles) {
    InsideCpuViewModel vm;
    const int with = vm.pipelineCycles();
    const auto withStalls = stat(vm.stats(), "Stall cycles (whole run)");
    ASSERT_TRUE(vm.options()[0].on);
    vm.pickOption(0); // forwarding off
    EXPECT_FALSE(vm.options()[0].on);
    EXPECT_GT(vm.pipelineCycles(), with);
    EXPECT_GT(std::stoi(stat(vm.stats(), "Stall cycles (whole run)")), std::stoi(withStalls));
    EXPECT_EQ(vm.position(), 1);
}

TEST(InsidePipeline, WrongGuessesAddThrownAwayRows) {
    InsideCpuViewModel vm;
    const int right = vm.pipelineCycles();
    EXPECT_EQ(stat(vm.stats(), "Cycles lost to wrong guesses"), "0");
    const auto before = vm.pipelineRows();
    EXPECT_TRUE(
        std::none_of(before.begin(), before.end(), [](const auto& r) { return r.wrongPath; }));

    vm.pickOption(2); // guess not taken: the 3 jumps back are guessed wrongly
    EXPECT_EQ(onIndex(vm.options()), 0U);
    EXPECT_FALSE(vm.options()[1].on);
    EXPECT_TRUE(vm.options()[2].on);
    EXPECT_EQ(stat(vm.stats(), "Cycles lost to wrong guesses"), "6");
    EXPECT_EQ(vm.pipelineCycles(), right + 6);

    vm.toLast();
    const auto rows = vm.pipelineRows();
    const auto wrong =
        std::count_if(rows.begin(), rows.end(), [](const auto& r) { return r.wrongPath; });
    EXPECT_EQ(wrong, 6); // two per wrong guess
    for (const auto& r : rows) {
        if (r.wrongPath) {
            EXPECT_EQ(r.note, "wrong path");
            for (const auto& c : r.cells) {
                EXPECT_TRUE(c.kind == CellKind::Empty || c.kind == CellKind::Flushed);
            }
        }
    }
    vm.toFirst();
    bool explained = false;
    for (int c = 1; c <= vm.last(); ++c, vm.next()) {
        explained = explained || says(vm.explanation(), "guessed wrongly");
    }
    EXPECT_TRUE(explained);
}

TEST(InsidePipeline, ForwardsAreNamedOnce) {
    InsideCpuViewModel vm;
    for (int c = 1; c <= vm.last(); ++c, vm.next()) {
        for (const auto& line : vm.explanation()) {
            EXPECT_EQ(line.find("r4 from MEM/WB and r4 from MEM/WB"), std::string::npos);
        }
    }
}

// ---- Out of order ----

TEST(InsideOutOfOrder, OvertakingIsFasterThanProgramOrder) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::OutOfOrder);
    const int ooo = vm.last();
    vm.pickOption(1); // program order only
    EXPECT_TRUE(vm.options()[1].on);
    EXPECT_GT(vm.last(), ooo);
    vm.pickOption(0);
    EXPECT_EQ(vm.last(), ooo);
}

TEST(InsideOutOfOrder, RetiresInProgramOrderAndExplainsOvertaking) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::OutOfOrder);
    vm.toLast();
    const auto rows = vm.oooRows();
    ASSERT_FALSE(rows.empty());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        EXPECT_TRUE(rows[i].committed);
        EXPECT_LE(rows[i].dispatch, rows[i].issue);
        EXPECT_LT(rows[i].issue, rows[i].complete);
        EXPECT_LT(rows[i].complete, rows[i].commit + 1);
        if (i > 0) {
            EXPECT_GE(rows[i].commit, rows[i - 1].commit);
        }
    }
    EXPECT_EQ(rows[0].renamed, "r5 -> p32");
    EXPECT_EQ(stat(vm.stats(), "Retired"),
              std::to_string(rows.size()) + " of " + std::to_string(rows.size()));

    vm.toFirst();
    bool overtakes = false;
    for (int c = 1; c <= vm.last(); ++c, vm.next()) {
        overtakes = overtakes || says(vm.explanation(), "which is still waiting");
    }
    EXPECT_TRUE(overtakes);
}

TEST(InsideOutOfOrder, ReorderBufferShowsWhatIsInsideNow) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::OutOfOrder);
    auto slots = vm.rob();
    ASSERT_EQ(slots.size(), 8U);
    EXPECT_EQ(slots[0].state, RobState::Waiting); // just dispatched in cycle 1
    EXPECT_EQ(slots[2].state, RobState::Empty);
    vm.next();
    vm.next();
    slots = vm.rob();
    EXPECT_TRUE(std::any_of(slots.begin(), slots.end(),
                            [](const RobSlot& s) { return s.state == RobState::Running; }));
    vm.toLast();
    slots = vm.rob();
    EXPECT_TRUE(std::all_of(slots.begin(), slots.end(),
                            [](const RobSlot& s) { return s.state == RobState::Empty; }));
}

// ---- Branch prediction ----

TEST(InsideBranches, TheTwoBitCounterLearnsTheLoop) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Branches);
    EXPECT_TRUE(vm.options()[2].on); // 2-bit is the default
    ASSERT_EQ(vm.last(), 4);         // the loop runs four times
    auto boxes = vm.predictorStates();
    ASSERT_EQ(boxes.size(), 4U);
    EXPECT_TRUE(boxes[1].current); // starts weakly not taken
    EXPECT_EQ(boxes[1].label, "weakly not taken");

    vm.toLast();
    EXPECT_EQ(stat(vm.stats(), "Wrong"), "2");
    EXPECT_EQ(stat(vm.stats(), "Cycles lost"), "4");
    const auto rows = vm.branchRows();
    EXPECT_EQ(rows[0].result, "wrong: 2 cycles lost");
    EXPECT_EQ(rows[1].result, "right");
    EXPECT_EQ(rows[3].actual, "not taken");
    EXPECT_TRUE(rows[3].current);
}

TEST(InsideBranches, NeverLearningCostsMost) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Branches);
    vm.pickOption(0); // always not taken
    vm.toLast();
    EXPECT_EQ(stat(vm.stats(), "Wrong"), "3");
    EXPECT_EQ(vm.predictorStates().size(), 1U);
    vm.pickOption(1); // 1-bit
    EXPECT_EQ(vm.position(), 0);
    EXPECT_EQ(vm.predictorStates().size(), 2U);
    EXPECT_FALSE(vm.predictorNote().empty());
}

TEST(InsideBranches, RowsAppearOneAtATime) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Branches);
    EXPECT_FALSE(vm.branchRows()[0].shown);
    EXPECT_EQ(vm.branchRows()[0].guess, "");
    vm.next();
    EXPECT_TRUE(vm.branchRows()[0].shown);
    EXPECT_FALSE(vm.branchRows()[1].shown);
    EXPECT_TRUE(says(vm.explanation(), "Branch 1"));
}

// ---- Cache ----

TEST(InsideCache, DirectMappedHasConflictMisses) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Cache);
    EXPECT_TRUE(vm.options()[0].on);
    vm.toLast();
    EXPECT_EQ(stat(vm.stats(), "Hits"), "3");
    EXPECT_EQ(stat(vm.stats(), "Misses"), "6");
    EXPECT_EQ(stat(vm.stats(), "Hit rate"), "33%");
    const auto reads = vm.cacheReads();
    ASSERT_EQ(reads.size(), 9U);
    EXPECT_EQ(reads[0].address, "0x1000");
    EXPECT_EQ(reads[1].result, "hit");
    EXPECT_EQ(reads[6].result, "miss"); // 0x1000 again, pushed out by 0x1040
    EXPECT_TRUE(reads[8].current);
}

TEST(InsideCache, TwoWayKeepsBothLines) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Cache);
    vm.pickOption(1);
    vm.toLast();
    EXPECT_EQ(stat(vm.stats(), "Hits"), "6");
    EXPECT_EQ(stat(vm.stats(), "Hit rate"), "67%");
    const auto lines = vm.cacheLines();
    ASSERT_EQ(lines.size(), 4U);
    EXPECT_EQ(lines[0].range, "0x1000 to 0x100F");
    EXPECT_EQ(lines[1].range, "0x1040 to 0x104F");
    EXPECT_TRUE(lines[0].lastUsed); // the last read, 0x1004, hit set 0 way 0
    EXPECT_FALSE(lines[3].valid);
}

TEST(InsideCache, AddressSplitAndConflictExplained) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Cache);
    for (int i = 0; i < 6; ++i) {
        vm.next(); // up to the read of 0x1040
    }
    const auto split = vm.addressSplit();
    EXPECT_EQ(stat(split, "Address"), "0x1040");
    EXPECT_EQ(stat(split, "Tag"), "0x41");
    EXPECT_EQ(stat(split, "Set"), "0");
    EXPECT_EQ(stat(split, "Byte in line"), "0");
    EXPECT_TRUE(says(vm.explanation(), "a miss"));
    EXPECT_TRUE(says(vm.explanation(), "Try 2-way"));
}

TEST(InsideCache, ReadsAreTypedAsHex) {
    InsideCpuViewModel vm;
    EXPECT_EQ(vm.readsText(), InsideCpuViewModel::exampleReads());
    EXPECT_TRUE(vm.setReads("0x2000, 2004h\n2008").ok());
    EXPECT_EQ(vm.readsText(), "2000 2004 2008");
    const auto bad = vm.setReads("2000 zz");
    EXPECT_FALSE(bad.ok());
    EXPECT_NE(bad.error().find("\"zz\""), std::string::npos);
    EXPECT_EQ(vm.readsText(), "2000 2004 2008"); // the old list stays
    EXPECT_FALSE(vm.setReads("  ").ok());
    std::string many;
    for (int i = 0; i < 65; ++i) {
        many += "10 ";
    }
    EXPECT_FALSE(vm.setReads(many).ok());
}

// ---- Programs ----

TEST(InsideCpu, ABadProgramKeepsTheOldOne) {
    InsideCpuViewModel vm;
    const int cycles = vm.pipelineCycles();
    const auto bad = vm.setProgram("add r1");
    EXPECT_FALSE(bad.ok());
    EXPECT_NE(bad.error().find("Line 1"), std::string::npos);
    EXPECT_EQ(vm.pipelineCycles(), cycles);
    EXPECT_FALSE(vm.setProgram("# only a comment\n").ok());
}

TEST(InsideCpu, ANewProgramRunsOnEveryTab) {
    InsideCpuViewModel vm;
    ASSERT_TRUE(vm.setProgram("add r1, r2, r3\r\nadd r4, r5, r6\r\n").ok());
    EXPECT_EQ(vm.program(), "add r1, r2, r3\nadd r4, r5, r6\n");
    EXPECT_EQ(vm.pipelineCycles(), 6);
    vm.setTab(InsideTab::Branches);
    EXPECT_EQ(vm.last(), 0); // no branches
    EXPECT_TRUE(says(vm.explanation(), "0 branches"));
    vm.setTab(InsideTab::OutOfOrder);
    vm.toLast();
    EXPECT_EQ(vm.oooRows().size(), 2U);
}

TEST(InsideCpu, ARunawayLoopIsStopped) {
    InsideCpuViewModel vm;
    EXPECT_FALSE(vm.setProgram("loop: j loop\n").ok());
}

} // namespace
} // namespace cpulab::viewmodel
