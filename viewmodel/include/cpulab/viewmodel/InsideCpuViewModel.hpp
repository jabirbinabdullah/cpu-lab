// SPDX-License-Identifier: GPL-2.0-only
// The data behind the Inside the CPU page (requirements F-UA1 to F-UA13): a pipeline, out-of-order
// execution, branch prediction and a cache, each shown one step at a time.
#pragma once

#include "cpulab/core/Expected.hpp"
#include "cpulab/core/microarch/BranchPredictor.hpp"
#include "cpulab/core/microarch/MicroOp.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cpulab::viewmodel {

enum class InsideTab { Pipeline, OutOfOrder, Branches, Cache };

/// One button in the options row. Pressing it calls `InsideCpuViewModel::pickOption(index)`.
struct InsideOption {
    std::string label;
    bool on = false;
};

struct InsideStat {
    std::string label;
    std::string value;
};

// ---- Pipeline ----

enum class CellKind {
    Empty,   ///< the instruction is not in the pipeline in this cycle (or not reached yet)
    Stage,   ///< entered a stage in this cycle
    Waiting, ///< still in the same stage, held back by a hazard
    Flushed, ///< a wrong-path instruction that is thrown away
};

struct PipelineCell {
    std::string text; ///< "IF", "ID", "EX", "MEM", "WB" or empty
    CellKind kind = CellKind::Empty;
};

struct PipelineGridRow {
    std::string instruction;
    std::string note; ///< "wrong path" or empty
    bool wrongPath = false;
    std::vector<PipelineCell> cells; ///< one per cycle, cycle 1 first
};

// ---- Out of order ----

struct OooTableRow {
    std::string instruction;
    std::string renamed;   ///< "r1 -> p33", or "-" when renaming is off
    std::string waitedFor; ///< why it could not start at once, or empty
    int dispatch = 0, issue = 0, complete = 0, commit = 0;
    bool dispatched = false, issued = false, completed = false, committed = false; ///< by now
};

enum class RobState { Empty, Waiting, Running, Done };

struct RobSlot {
    std::string instruction; ///< empty when the slot is free
    RobState state = RobState::Empty;
    std::string stateText;
};

// ---- Branch prediction ----

struct BranchTableRow {
    std::string run;   ///< "Branch 3"
    std::string guess; ///< "taken" / "not taken", empty until reached
    std::string actual;
    std::string result; ///< "right" / "wrong: 2 cycles lost"
    std::string after;  ///< the predictor's state after learning
    bool shown = false;
    bool correct = false;
    bool current = false;
};

struct PredictorStateBox {
    std::string label;
    bool current = false;
};

// ---- Cache ----

struct CacheLineRow {
    std::size_t set = 0;
    std::size_t way = 0;
    bool valid = false;
    std::string tag;   ///< "0x40" or "-"
    std::string range; ///< "0x1000 to 0x100F" or "empty"
    bool lastUsed = false;
};

struct CacheReadRow {
    std::string address;
    std::string result; ///< "hit", "miss" or empty until reached
    bool shown = false;
    bool hit = false;
    bool current = false;
};

class InsideCpuViewModel {
  public:
    /// Starts with the built-in example program and memory reads.
    InsideCpuViewModel();

    /// The example program, in the teaching syntax (see MicroOp.hpp).
    [[nodiscard]] static std::string_view exampleProgram() noexcept;
    /// The example list of memory reads for the cache, as hex addresses.
    [[nodiscard]] static std::string_view exampleReads() noexcept;

    /// Runs a new program for the first three tabs. On error the old program stays.
    Status setProgram(std::string_view source);
    [[nodiscard]] const std::string& program() const noexcept { return program_; }
    /// Reads hex addresses ("1000", "0x1004", "1008h"), separated by spaces, commas or lines.
    Status setReads(std::string_view text);
    [[nodiscard]] std::string readsText() const;

    [[nodiscard]] InsideTab tab() const noexcept { return tab_; }
    void setTab(InsideTab tab);

    // Stepping. Pipeline and out-of-order count cycles from 1; the others count from 0.
    [[nodiscard]] int position() const noexcept { return position_; }
    [[nodiscard]] int first() const noexcept;
    [[nodiscard]] int last() const noexcept;
    void next();
    void previous();
    void toFirst();
    void toLast();
    /// "cycle", "branch" or "read".
    [[nodiscard]] std::string unit() const;
    /// "Cycle 5 of 13".
    [[nodiscard]] std::string positionText() const;

    [[nodiscard]] std::vector<InsideOption> options() const;
    void pickOption(std::size_t index);
    [[nodiscard]] std::vector<InsideStat> stats() const;
    /// Plain sentences about the current step.
    [[nodiscard]] std::vector<std::string> explanation() const;

    // Pipeline tab.
    [[nodiscard]] int pipelineCycles() const noexcept { return pipelineCycles_; }
    [[nodiscard]] std::vector<PipelineGridRow> pipelineRows() const;
    // Out-of-order tab.
    [[nodiscard]] std::vector<OooTableRow> oooRows() const;
    [[nodiscard]] std::vector<RobSlot> rob() const;
    // Branch prediction tab.
    [[nodiscard]] std::vector<BranchTableRow> branchRows() const;
    [[nodiscard]] std::vector<PredictorStateBox> predictorStates() const;
    [[nodiscard]] std::string predictorNote() const;
    // Cache tab.
    [[nodiscard]] std::string cacheShape() const;
    [[nodiscard]] std::vector<CacheLineRow> cacheLines() const;
    [[nodiscard]] std::vector<CacheReadRow> cacheReads() const;
    /// Address, tag, set and byte-in-line of the current read.
    [[nodiscard]] std::vector<InsideStat> addressSplit() const;

    /// Cycles lost each time a branch is guessed wrongly (it is resolved in execute).
    static constexpr int kMispredictCost = 2;

  private:
    struct PipeRow {
        std::string text;
        bool wrongPath = false;
        std::array<int, 5> cycle{};
        int flushAfter = 0; ///< wrong-path rows: the last cycle before they are thrown away
        std::string reason;
        std::vector<std::string> forwards;
        bool flushedBefore = false;
    };
    void rebuild();
    void clampPosition();

    std::string program_;
    std::vector<microarch::MicroOp> trace_;
    std::vector<Address> reads_;
    InsideTab tab_ = InsideTab::Pipeline;
    int position_ = 1;

    bool forwarding_ = true;
    bool perfectBranches_ = true;
    bool outOfOrder_ = true;
    microarch::PredictorKind predictor_ = microarch::PredictorKind::TwoBit;
    std::size_t ways_ = 1;

    // Results, rebuilt whenever the program or an option changes.
    std::vector<PipeRow> pipe_;
    int pipelineCycles_ = 0;
    int dataStalls_ = 0;
    int flushCycles_ = 0;
    std::vector<OooTableRow> ooo_;
    int oooCycles_ = 0;
    std::vector<microarch::Prediction> predictions_;
};

} // namespace cpulab::viewmodel
