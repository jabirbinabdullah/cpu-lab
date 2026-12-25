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

// ---- Settings, presets and compare runs (F-UA4, F-UA6, F-UA8, F-UA11, F-UA12) ----

std::size_t listIndex(const std::vector<InsideSetting>& lists, std::string_view label) {
    for (std::size_t i = 0; i < lists.size(); ++i) {
        if (lists[i].label == label) {
            return i;
        }
    }
    ADD_FAILURE() << "no list called " << label;
    return lists.size();
}

/// Picks `choice` (by its text) in the list called `label` on the current tab.
void choose(InsideCpuViewModel& vm, std::string_view label, std::string_view choice) {
    const auto lists = vm.settingLists();
    const auto i = listIndex(lists, label);
    ASSERT_LT(i, lists.size());
    const auto& c = lists[i].choices;
    const auto it = std::find(c.begin(), c.end(), choice);
    ASSERT_NE(it, c.end()) << "no choice " << choice << " in " << label;
    vm.pickSetting(i, static_cast<std::size_t>(it - c.begin()));
}

std::string chosen(const InsideCpuViewModel& vm, std::string_view label) {
    const auto lists = vm.settingLists();
    const auto i = listIndex(lists, label);
    return i < lists.size() ? lists[i].choices.at(lists[i].selected) : "(missing)";
}

TEST(InsideSettings, EachTabHasItsListsAndTheDefaultsAreTheOldSettings) {
    InsideCpuViewModel vm;
    EXPECT_EQ(vm.settings(), InsideSettings{});
    EXPECT_EQ(vm.settingLists().size(), 2U);
    EXPECT_EQ(chosen(vm, "Forwarding"), "On");
    vm.setTab(InsideTab::OutOfOrder);
    EXPECT_EQ(vm.settingLists().size(), 5U);
    EXPECT_EQ(chosen(vm, "Instructions per cycle"), "2");
    EXPECT_EQ(chosen(vm, "Reorder buffer"), "8 entries");
    EXPECT_EQ(chosen(vm, "Execution units"), "As many as needed");
    vm.setTab(InsideTab::Branches);
    EXPECT_EQ(chosen(vm, "Predictor"), "2-bit counter");
    EXPECT_EQ(chosen(vm, "Branch target buffer"), "Not shown (target always known)");
    vm.setTab(InsideTab::Cache);
    EXPECT_EQ(chosen(vm, "Cache size"), "64 bytes");
    EXPECT_EQ(chosen(vm, "Line size"), "16 bytes");
    EXPECT_EQ(chosen(vm, "Ways"), "Direct-mapped");
    EXPECT_EQ(chosen(vm, "Writes"), "Write-back");
    vm.setTab(InsideTab::Compare);
    EXPECT_TRUE(vm.settingLists().empty());
    EXPECT_TRUE(vm.options().empty());
}

TEST(InsideSettings, ButtonsAndListsShowTheSameSetting) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Cache);
    choose(vm, "Ways", "2-way");
    EXPECT_TRUE(vm.options()[1].on);
    vm.pickOption(0);
    EXPECT_EQ(chosen(vm, "Ways"), "Direct-mapped");
    vm.setTab(InsideTab::Pipeline);
    vm.pickOption(0); // forwarding off
    EXPECT_EQ(chosen(vm, "Forwarding"), "Off");
}

TEST(InsideSettings, WiderIssueAndBiggerBufferRunFaster) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::OutOfOrder);
    choose(vm, "Instructions per cycle", "1");
    vm.toLast();
    const int narrow = vm.last();
    choose(vm, "Instructions per cycle", "4");
    choose(vm, "Reorder buffer", "32 entries");
    const int wide = vm.last();
    EXPECT_LT(wide, narrow);
    EXPECT_EQ(vm.rob().size(), 32U);
    EXPECT_TRUE(says({vm.outOfOrderNote()}, "Up to 4 instructions"));
}

TEST(InsideSettings, OneUnitOfEachKindMakesTheSecondMultiplyWait) {
    InsideCpuViewModel vm;
    ASSERT_TRUE(vm.setProgram("mul r1, r2, r3\nmul r4, r5, r6\n").ok());
    vm.setTab(InsideTab::OutOfOrder);
    choose(vm, "Execution units", "1 of each kind");
    const auto rows = vm.oooRows();
    ASSERT_EQ(rows.size(), 2U);
    EXPECT_EQ(rows[1].issue, rows[0].issue + 1);
    EXPECT_NE(rows[1].waitedFor.find("free multiply unit"), std::string::npos);
    EXPECT_TRUE(says({vm.outOfOrderNote()}, "Only 1 of each kind"));
}

TEST(InsideSettings, GshareShowsTheCounterItUsed) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Branches);
    choose(vm, "Predictor", "gshare");
    EXPECT_EQ(vm.predictorStates().size(), 4U);
    EXPECT_TRUE(says({vm.predictorNote()}, "patterns"));
    for (const auto& b : vm.branchRows()) {
        EXPECT_FALSE(b.shown); // still at the start
    }
    choose(vm, "Predictor", "Always taken");
    vm.toLast();
    EXPECT_EQ(stat(vm.stats(), "Wrong"), "1"); // only the loop exit
}

TEST(InsideSettings, NoTargetBufferCostsACycleOnEveryRightTakenGuess) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Branches);
    choose(vm, "Predictor", "Always taken");
    vm.toLast();
    EXPECT_EQ(stat(vm.stats(), "Cycles lost"), "2"); // the exit, 2 cycles
    choose(vm, "Branch target buffer", "None");
    vm.toLast();
    EXPECT_EQ(stat(vm.stats(), "Cycles lost"), "5"); // plus 1 for each of the 3 jumps back
    choose(vm, "Branch target buffer", "16 entries");
    vm.next();
    EXPECT_TRUE(says(vm.explanation(), "did not know this branch yet"));
    EXPECT_EQ(vm.branchRows()[0].result, "right, but 1 cycle lost finding the target");
    vm.toLast();
    EXPECT_EQ(stat(vm.stats(), "Cycles lost"), "3"); // only the first jump back misses it
    EXPECT_EQ(vm.branchRows()[1].result, "right");
}

TEST(InsideSettings, PipelineCanUseThePredictor) {
    InsideCpuViewModel vm;
    auto cycles = [&](std::string_view choice) {
        choose(vm, "Branch guesses", choice);
        return vm.pipelineCycles();
    };
    const int allRight = cycles("Every branch guessed right");
    const int notTaken = cycles("Always guess not taken");
    const int predictor = cycles("Use the branch prediction tab's predictor");
    EXPECT_LT(allRight, predictor);
    EXPECT_LT(predictor, notTaken); // the 2-bit counter learns the loop
    EXPECT_FALSE(vm.options()[1].on);
    EXPECT_FALSE(vm.options()[2].on);
    // The 2-bit counter is wrong only on the first jump back and at the end: fewer wrong-path
    // rows than always guessing "not taken".
    auto wrongRows = [&] {
        const auto rows = vm.pipelineRows();
        return std::count_if(rows.begin(), rows.end(),
                             [](const PipelineGridRow& r) { return r.wrongPath; });
    };
    const auto withPredictor = wrongRows();
    choose(vm, "Branch guesses", "Always guess not taken");
    EXPECT_LT(withPredictor, wrongRows());
    EXPECT_GT(withPredictor, 0);
}

TEST(InsideSettings, CacheSizeLineAndWays) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Cache);
    auto hits = [&] {
        vm.toLast();
        return stat(vm.stats(), "Hits");
    };
    EXPECT_EQ(hits(), "3");
    choose(vm, "Ways", "Fully associative");
    EXPECT_EQ(hits(), "6");
    EXPECT_EQ(vm.cacheLines().size(), 4U);
    EXPECT_TRUE(says({vm.cacheShape()}, "Fully associative"));
    choose(vm, "Ways", "Direct-mapped");
    choose(vm, "Cache size", "256 bytes"); // 0x1040 gets a set of its own
    EXPECT_EQ(hits(), "6");
    EXPECT_EQ(vm.cacheLines().size(), 16U);
    choose(vm, "Cache size", "32 bytes");
    choose(vm, "Line size", "32 bytes"); // one line only
    choose(vm, "Ways", "4-way");         // more ways than lines: capped at 1
    vm.toLast();
    EXPECT_EQ(vm.cacheLines().size(), 1U);
    EXPECT_EQ(vm.cacheLines()[0].range.substr(0, 6), "0x1000");
}

TEST(InsideSettings, ReplacementRuleChoosesTheVictim) {
    InsideCpuViewModel vm;
    // Two lines in one set: 1000 and 1040. 1000 is used again, then 1080 needs room.
    ASSERT_TRUE(vm.setReads("1000 1040 1000 1080 1000").ok());
    vm.setTab(InsideTab::Cache);
    choose(vm, "Ways", "2-way");
    choose(vm, "Cache size", "32 bytes");
    EXPECT_EQ(stat((vm.toLast(), vm.stats()), "Hits"), "2"); // LRU keeps 1000
    choose(vm, "Replacement", "First in, first out (FIFO)");
    EXPECT_EQ(stat((vm.toLast(), vm.stats()), "Hits"), "1"); // FIFO drops 1000, loaded first
    EXPECT_TRUE(says({vm.cacheShape()}, "loaded first"));
}

TEST(InsideSettings, WritesBackOrThrough) {
    InsideCpuViewModel vm;
    ASSERT_TRUE(vm.setReads("w1000 1004 w1040 1000").ok());
    EXPECT_EQ(vm.readsText(), "w1000 1004 w1040 1000");
    vm.setTab(InsideTab::Cache);
    vm.next();
    EXPECT_TRUE(vm.cacheReads()[0].write);
    EXPECT_TRUE(vm.cacheLines()[0].dirty);
    EXPECT_TRUE(says(vm.explanation(), "loaded first, then changed"));
    vm.toLast();
    // 1040 pushed out the changed line 1000, so it went to memory; then 1000 pushed out 1040.
    EXPECT_EQ(stat(vm.stats(), "Lines written back"), "2");

    choose(vm, "Writes", "Write-through");
    vm.next();
    EXPECT_TRUE(says(vm.explanation(), "no line is loaded"));
    EXPECT_FALSE(vm.cacheLines()[0].valid);
    EXPECT_FALSE(vm.cacheLines()[0].lastUsed);
    vm.toLast();
    EXPECT_EQ(stat(vm.stats(), "Lines written back"), "0");
    EXPECT_FALSE(vm.setReads("w").ok());
}

TEST(InsidePresets, PresetsSetEverythingAndAreRecognised) {
    InsideCpuViewModel vm;
    EXPECT_FALSE(vm.matchingPreset().has_value());
    vm.applyPreset(InsidePreset::SimpleRisc);
    EXPECT_EQ(vm.matchingPreset(), InsidePreset::SimpleRisc);
    EXPECT_FALSE(vm.settings().outOfOrder);
    EXPECT_EQ(vm.settings().width, 1U);
    EXPECT_TRUE(vm.options()[2].on); // guess branches not taken
    vm.setTab(InsideTab::OutOfOrder);
    const int simple = vm.last();
    vm.applyPreset(InsidePreset::ModernOutOfOrder);
    EXPECT_EQ(vm.matchingPreset(), InsidePreset::ModernOutOfOrder);
    EXPECT_LT(vm.last(), simple);
    EXPECT_EQ(chosen(vm, "Instructions per cycle"), "4");
    choose(vm, "Instructions per cycle", "3");
    EXPECT_FALSE(vm.matchingPreset().has_value());
    EXPECT_EQ(InsideCpuViewModel::presetName(InsidePreset::SimpleRisc), "Simple 5-stage RISC");
}

TEST(InsideCompare, NothingToCompareUntilRunAIsKept) {
    InsideCpuViewModel vm;
    vm.setTab(InsideTab::Compare);
    EXPECT_EQ(vm.first(), 0);
    EXPECT_EQ(vm.last(), 0);
    EXPECT_EQ(vm.positionText(), "Two runs side by side");
    EXPECT_TRUE(vm.compareRows().empty());
    EXPECT_TRUE(says(vm.explanation(), "Nothing to compare yet"));
    vm.keepAsRunA();
    const auto same = vm.compareRows();
    ASSERT_EQ(same.size(), 4U);
    EXPECT_EQ(same[0].verdict, "Both runs are the same here.");
    vm.clearRunA();
    EXPECT_FALSE(vm.runA().has_value());
}

TEST(InsideCompare, ForwardingOffAgainstOn) {
    InsideCpuViewModel vm;
    vm.pickOption(0); // forwarding off
    vm.keepAsRunA();
    vm.pickOption(0); // on again: run B
    vm.setTab(InsideTab::Compare);
    const auto rows = vm.compareRows();
    ASSERT_EQ(rows.size(), 4U);
    EXPECT_EQ(rows[0].label, "Pipeline: total cycles");
    EXPECT_GT(rows[0].aValue, rows[0].bValue);
    EXPECT_NE(rows[0].verdict.find("Run B needs"), std::string::npos);
    EXPECT_EQ(rows[1].verdict, "Both runs are the same here."); // out of order did not change
    EXPECT_TRUE(says(vm.explanation(), "only the settings differ"));
}

TEST(InsideCompare, TheTwoPresetsSideBySide) {
    InsideCpuViewModel vm;
    vm.comparePresets();
    ASSERT_TRUE(vm.runA().has_value());
    EXPECT_EQ(*vm.runA(), InsideCpuViewModel::presetSettings(InsidePreset::SimpleRisc));
    EXPECT_EQ(vm.matchingPreset(), InsidePreset::ModernOutOfOrder);
    const auto rows = vm.compareRows();
    ASSERT_EQ(rows.size(), 4U);
    for (std::size_t i = 0; i < 3; ++i) {
        EXPECT_GT(rows[i].aValue, rows[i].bValue) << rows[i].label;
    }
    EXPECT_GE(rows[3].bValue, rows[3].aValue); // more hits in the bigger cache
    EXPECT_EQ(rows[3].b, "6 hits of 9");
    const auto a = InsideCpuViewModel::describe(*vm.runA());
    ASSERT_EQ(a.size(), 4U);
    EXPECT_NE(a[1].find("Program order only, 1 per cycle"), std::string::npos);
    EXPECT_NE(a[3].find("Write-through"), std::string::npos);
}

TEST(InsideSettings, EveryTextKeyIsInTheTable) {
    // An unknown key is shown as the key itself, which starts with "inside.".
    auto check = [](const std::string& line) {
        EXPECT_EQ(line.find("inside."), std::string::npos) << line;
    };
    InsideCpuViewModel vm;
    ASSERT_TRUE(vm.setReads("w1000 1004 w1040 1000 1080").ok());
    for (const auto preset : {InsidePreset::SimpleRisc, InsidePreset::ModernOutOfOrder}) {
        vm.applyPreset(preset);
        check(InsideCpuViewModel::presetName(preset));
        vm.keepAsRunA();
        for (const auto tab : {InsideTab::Pipeline, InsideTab::OutOfOrder, InsideTab::Branches,
                               InsideTab::Cache, InsideTab::Compare}) {
            vm.setTab(tab);
            check(vm.positionText());
            check(vm.predictorNote());
            check(vm.outOfOrderNote());
            check(vm.cacheShape());
            for (const auto& list : vm.settingLists()) {
                check(list.label);
                for (std::size_t c = 0; c < list.choices.size(); ++c) {
                    check(list.choices[c]);
                }
            }
            for (int step = vm.first(); step <= vm.last(); ++step) {
                for (const auto& line : vm.explanation()) {
                    check(line);
                }
                for (const auto& s : vm.stats()) {
                    check(s.label);
                }
                for (const auto& r : vm.branchRows()) {
                    check(r.result);
                }
                vm.next();
            }
            for (const auto& row : vm.compareRows()) {
                check(row.label);
                check(row.a);
                check(row.b);
                check(row.verdict);
            }
            for (const auto& line : InsideCpuViewModel::describe(vm.settings())) {
                check(line);
            }
        }
    }
}

TEST(InsideSettings, OddValuesAreKeptToTheListChoices) {
    InsideCpuViewModel vm;
    InsideSettings odd;
    odd.width = 7;
    odd.robSize = 5;
    odd.cacheBytes = 100;
    odd.ways = 3;
    vm.setSettings(odd);
    EXPECT_EQ(vm.settings().width, 1U);
    EXPECT_EQ(vm.settings().robSize, 4U);
    EXPECT_EQ(vm.settings().cacheBytes, 32U);
    EXPECT_EQ(vm.settings().ways, 1U);
    vm.pickSetting(99, 0); // no such list: nothing happens
    vm.pickSetting(0, 99); // no such choice: nothing happens
    EXPECT_EQ(vm.settings().width, 1U);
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
