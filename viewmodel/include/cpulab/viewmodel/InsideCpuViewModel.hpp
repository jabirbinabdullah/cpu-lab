// SPDX-License-Identifier: GPL-2.0-only
// The data behind the Inside the CPU page (requirements F-UA1 to F-UA13): a pipeline, out-of-order
// execution, branch prediction and a cache, each shown one step at a time.
#pragma once

#include "cpulab/core/Expected.hpp"
#include "cpulab/core/microarch/BranchPredictor.hpp"
#include "cpulab/core/microarch/Cache.hpp"
#include "cpulab/core/microarch/MicroOp.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cpulab::viewmodel {

enum class InsideTab { Pipeline, OutOfOrder, Branches, Cache, Compare };

/// How the pipeline tab treats branches.
enum class PipelineBranches {
    AllRight,  ///< every branch guessed right
    NotTaken,  ///< every branch guessed "not taken" (the simplest design)
    Predictor, ///< the predictor chosen for the branch prediction tab
};

/// Every setting of the teaching model (F-UA4, F-UA6, F-UA8). The defaults are the settings
/// the page had before 1.2, so the lab sheets still match.
struct InsideSettings {
    // Pipeline
    bool forwarding = true;
    PipelineBranches pipelineBranches = PipelineBranches::AllRight;
    // Out of order
    bool outOfOrder = true;
    bool renaming = true;
    unsigned width = 2;   ///< instructions per cycle, 1 to 4
    unsigned robSize = 8; ///< reorder buffer entries
    unsigned units = 0;   ///< execution units of each kind; 0 = as many as needed
    // Branch prediction
    microarch::PredictorKind predictor = microarch::PredictorKind::TwoBit;
    microarch::TargetBuffer target = microarch::TargetBuffer::Perfect;
    // Cache
    std::size_t cacheBytes = 64;
    std::size_t lineBytes = 16;
    std::size_t ways = 1; ///< 0 = fully associative
    microarch::Replacement replacement = microarch::Replacement::Lru;
    microarch::WritePolicy writes = microarch::WritePolicy::WriteBackAllocate;

    bool operator==(const InsideSettings&) const = default;
};

/// Ready-made cores (F-UA12).
enum class InsidePreset { SimpleRisc, ModernOutOfOrder };

/// One drop-down list of settings. Choosing calls `InsideCpuViewModel::pickSetting`.
struct InsideSetting {
    std::string label;
    std::vector<std::string> choices;
    std::size_t selected = 0;
};

/// One measure of two runs side by side (F-UA11). The numbers are for the bar lengths.
struct CompareRow {
    std::string label;
    std::string a;
    std::string b;
    double aValue = 0;
    double bValue = 0;
    std::string verdict; ///< "Run B is faster by 12 cycles.", or empty
};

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
    bool dirty = false; ///< written in the cache, not yet in memory (write-back)
};

struct CacheReadRow {
    std::string address;
    bool write = false;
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
    /// A "w" in front ("w1004") makes that access a write.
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

    // Settings and presets (F-UA4, F-UA6, F-UA8, F-UA12).
    [[nodiscard]] const InsideSettings& settings() const noexcept { return settings_; }
    void setSettings(const InsideSettings& settings);
    /// The drop-down lists for the current tab (none on the compare tab).
    [[nodiscard]] std::vector<InsideSetting> settingLists() const;
    void pickSetting(std::size_t list, std::size_t choice);
    [[nodiscard]] static InsideSettings presetSettings(InsidePreset preset);
    [[nodiscard]] static std::string presetName(InsidePreset preset);
    void applyPreset(InsidePreset preset);
    /// The preset the current settings match exactly, if any.
    [[nodiscard]] std::optional<InsidePreset> matchingPreset() const;
    /// Short lines that describe a set of settings, for the compare tab.
    [[nodiscard]] static std::vector<std::string> describe(const InsideSettings& settings);

    // Compare runs (F-UA11). Run A is kept; run B is always the current settings.
    void keepAsRunA();
    void clearRunA();
    [[nodiscard]] const std::optional<InsideSettings>& runA() const noexcept { return runA_; }
    /// Keeps the simple preset as run A and loads the modern preset as run B.
    void comparePresets();
    /// Empty until run A is kept.
    [[nodiscard]] std::vector<CompareRow> compareRows() const;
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
    /// One sentence under the out-of-order table about the current settings.
    [[nodiscard]] std::string outOfOrderNote() const;
    // Cache tab.
    [[nodiscard]] std::string cacheShape() const;
    [[nodiscard]] std::vector<CacheLineRow> cacheLines() const;
    [[nodiscard]] std::vector<CacheReadRow> cacheReads() const;
    /// Address, tag, set and byte-in-line of the current read.
    [[nodiscard]] std::vector<InsideStat> addressSplit() const;

    /// Cycles lost each time a branch is guessed wrongly (it is resolved in execute).
    static constexpr int kMispredictCost = 2;
    /// Cycles lost by a right "taken" guess whose target was not known (decode finds it).
    static constexpr int kTargetCost = 1;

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
    struct Access {
        Address address = 0;
        bool write = false;
    };
    struct Totals {
        int pipelineCycles = 0;
        int oooCycles = 0;
        int branchCyclesLost = 0;
        std::uint64_t hits = 0;
        std::uint64_t misses = 0;
    };
    void rebuild();
    void clampPosition();
    [[nodiscard]] Totals totals(const InsideSettings& settings) const;
    [[nodiscard]] microarch::Cache runCache(const InsideSettings& settings, int count,
                                            std::vector<microarch::CacheAccess>* accesses) const;

    std::string program_;
    std::vector<microarch::MicroOp> trace_;
    std::vector<Access> reads_;
    InsideTab tab_ = InsideTab::Pipeline;
    int position_ = 1;

    InsideSettings settings_;
    std::optional<InsideSettings> runA_;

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
