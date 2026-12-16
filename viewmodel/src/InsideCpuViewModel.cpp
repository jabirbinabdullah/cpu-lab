// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/viewmodel/InsideCpuViewModel.hpp"

#include "cpulab/core/microarch/Cache.hpp"
#include "cpulab/core/microarch/OutOfOrder.hpp"
#include "cpulab/core/microarch/Pipeline.hpp"
#include "cpulab/viewmodel/Format.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <map>
#include <optional>

namespace cpulab::viewmodel {

namespace {

using microarch::PredictorKind;

constexpr std::string_view kExampleProgram =
    "# Square pairs of numbers from memory, four times round a loop.\n"
    "      addi r5, r0, 4        # loop counter\n"
    "      addi r2, r0, 4096     # address 0x1000\n"
    "loop: lw   r1, 0(r2)        # load a number\n"
    "      add  r1, r1, r3       # uses it at once\n"
    "      lw   r4, 4(r2)\n"
    "      mul  r4, r4, r4\n"
    "      addi r5, r5, -1\n"
    "      bne  r5, r0, loop\n";

constexpr std::string_view kExampleReads = "1000 1004 1008 100C 1010 1040 1000 1044 1004";

constexpr std::size_t kMaxReads = 64;
constexpr std::size_t kCacheBytes = 64;
constexpr std::size_t kLineBytes = 16;

std::string quoted(const std::string& text) {
    return "\"" + text + "\"";
}

std::string hexAddress(std::uint64_t value) {
    unsigned digits = 1;
    while (digits < 16 && (value >> (4 * digits)) != 0) {
        ++digits;
    }
    return "0x" + hex(value, digits);
}

std::string capitalised(std::string s) {
    if (!s.empty()) {
        s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    }
    return s;
}

microarch::Cache runCache(const std::vector<Address>& reads, std::size_t ways, int count,
                          std::vector<microarch::CacheAccess>* accesses) {
    auto made =
        microarch::Cache::create({.sizeBytes = kCacheBytes, .lineBytes = kLineBytes, .ways = ways});
    microarch::Cache cache = std::move(made).value(); // the fixed sizes are always valid
    for (int i = 0; i < count && static_cast<std::size_t>(i) < reads.size(); ++i) {
        auto a = cache.access(reads[static_cast<std::size_t>(i)]);
        if (accesses != nullptr) {
            accesses->push_back(a);
        }
    }
    return cache;
}

} // namespace

InsideCpuViewModel::InsideCpuViewModel() {
    (void)setProgram(kExampleProgram);
    (void)setReads(kExampleReads);
}

std::string_view InsideCpuViewModel::exampleProgram() noexcept {
    return kExampleProgram;
}

std::string_view InsideCpuViewModel::exampleReads() noexcept {
    return kExampleReads;
}

Status InsideCpuViewModel::setProgram(std::string_view source) {
    const std::string text = normalizeNewlines(source);
    auto traced = microarch::traceTeachingProgram(text, 400);
    if (!traced.ok()) {
        return Error{traced.error()};
    }
    if (traced->empty()) {
        return Error{"The program has no instructions to run."};
    }
    program_ = text;
    trace_ = std::move(traced).value();
    rebuild();
    return {};
}

Status InsideCpuViewModel::setReads(std::string_view text) {
    std::vector<Address> reads;
    std::string token;
    auto flush = [&]() -> Status {
        if (token.empty()) {
            return {};
        }
        std::string t = token;
        token.clear();
        std::string digits = t;
        if (digits.size() > 2 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X')) {
            digits = digits.substr(2);
        } else if (digits.size() > 1 && (digits.back() == 'h' || digits.back() == 'H')) {
            digits.pop_back();
        }
        std::uint64_t value = 0;
        const auto [end, ec] =
            std::from_chars(digits.data(), digits.data() + digits.size(), value, 16);
        if (ec != std::errc{} || end != digits.data() + digits.size() || digits.empty()) {
            return Error{"\"" + t +
                         "\" is not a hex address. Write addresses like 1000 or 0x1004."};
        }
        if (reads.size() == kMaxReads) {
            return Error{"Please give at most " + std::to_string(kMaxReads) + " addresses."};
        }
        reads.push_back(value);
        return {};
    };
    for (const char c : text) {
        if (std::isspace(static_cast<unsigned char>(c)) != 0 || c == ',' || c == ';') {
            if (auto s = flush(); !s.ok()) {
                return s;
            }
        } else {
            token.push_back(c);
        }
    }
    if (auto s = flush(); !s.ok()) {
        return s;
    }
    if (reads.empty()) {
        return Error{"Type at least one address to read."};
    }
    reads_ = std::move(reads);
    clampPosition();
    return {};
}

std::string InsideCpuViewModel::readsText() const {
    std::string out;
    for (const auto a : reads_) {
        if (!out.empty()) {
            out += ' ';
        }
        out += hexAddress(a).substr(2);
    }
    return out;
}

void InsideCpuViewModel::setTab(InsideTab tab) {
    tab_ = tab;
    position_ = first();
}

int InsideCpuViewModel::first() const noexcept {
    return tab_ == InsideTab::Pipeline || tab_ == InsideTab::OutOfOrder ? 1 : 0;
}

int InsideCpuViewModel::last() const noexcept {
    switch (tab_) {
    case InsideTab::Pipeline:
        return std::max(1, pipelineCycles_);
    case InsideTab::OutOfOrder:
        return std::max(1, oooCycles_);
    case InsideTab::Branches:
        return static_cast<int>(predictions_.size());
    case InsideTab::Cache:
        return static_cast<int>(reads_.size());
    }
    return 0;
}

void InsideCpuViewModel::next() {
    position_ = std::min(position_ + 1, last());
}
void InsideCpuViewModel::previous() {
    position_ = std::max(position_ - 1, first());
}
void InsideCpuViewModel::toFirst() {
    position_ = first();
}
void InsideCpuViewModel::toLast() {
    position_ = last();
}

void InsideCpuViewModel::clampPosition() {
    position_ = std::clamp(position_, first(), last());
}

std::string InsideCpuViewModel::unit() const {
    switch (tab_) {
    case InsideTab::Branches:
        return "branch";
    case InsideTab::Cache:
        return "read";
    default:
        return "cycle";
    }
}

std::string InsideCpuViewModel::positionText() const {
    return capitalised(unit()) + " " + std::to_string(position_) + " of " + std::to_string(last());
}

// ---------------------------------------------------------------------------------------------
// Running the models

void InsideCpuViewModel::rebuild() {
    // Pipeline, with wrong-path rows added where a branch was guessed wrongly.
    std::vector<bool> noMistakes(trace_.size(), false);
    const auto result = microarch::simulatePipeline(trace_, {.forwarding = forwarding_},
                                                    perfectBranches_ ? &noMistakes : nullptr);
    std::map<Address, std::string> textAt;
    for (const auto& op : trace_) {
        textAt.emplace(op.pc, op.text);
    }
    pipe_.clear();
    for (std::size_t i = 0; i < result.rows.size(); ++i) {
        const auto& r = result.rows[i];
        if (r.flushedBefore && i > 0) {
            const auto& branch = result.rows[i - 1];
            const int start = branch.cycle[1]; // fetching went on while the branch was decoded
            const int resolved = branch.cycle[2];
            const int count = r.cycle[0] - start;
            for (int k = 0; k < count; ++k) {
                PipeRow w;
                w.wrongPath = true;
                const Address pc = branch.op.taken ? branch.op.pc + 4U * static_cast<Address>(k + 1)
                                                   : r.op.pc + 4U * static_cast<Address>(k);
                const auto found = textAt.find(pc);
                w.text = found != textAt.end() ? found->second : "wrong-path instruction";
                w.cycle = {start + k, start + k + 1, 0, 0, 0};
                w.flushAfter = resolved;
                pipe_.push_back(std::move(w));
            }
        }
        PipeRow row;
        row.text = r.op.text;
        row.cycle = r.cycle;
        row.reason = r.reason;
        for (const auto& f : r.forwards) {
            if (std::find(row.forwards.begin(), row.forwards.end(), f) == row.forwards.end()) {
                row.forwards.push_back(f); // "mul r4, r4, r4" reads r4 twice
            }
        }
        row.flushedBefore = r.flushedBefore;
        pipe_.push_back(std::move(row));
    }
    pipelineCycles_ = result.totalCycles;
    dataStalls_ = result.dataStallCycles;
    flushCycles_ = result.flushCycles;

    // Out of order.
    const auto ooo =
        microarch::simulateOutOfOrder(trace_, {.outOfOrder = outOfOrder_, .renaming = true});
    ooo_.clear();
    for (const auto& r : ooo.rows) {
        OooTableRow row;
        row.instruction = r.op.text;
        row.renamed = r.renamed.empty() ? "-" : r.renamed;
        row.waitedFor = r.waitedFor;
        row.dispatch = r.dispatch;
        row.issue = r.issue;
        row.complete = r.complete;
        row.commit = r.commit;
        ooo_.push_back(std::move(row));
    }
    oooCycles_ = ooo.totalCycles;

    // Branch prediction.
    predictions_ = microarch::predictTrace(trace_, {.kind = predictor_});

    clampPosition();
}

// ---------------------------------------------------------------------------------------------
// Options and numbers

std::vector<InsideOption> InsideCpuViewModel::options() const {
    switch (tab_) {
    case InsideTab::Pipeline:
        return {{"Forwarding on", forwarding_},
                {"Guess every branch right", perfectBranches_},
                {"Guess branches not taken", !perfectBranches_}};
    case InsideTab::OutOfOrder:
        return {{"Out of order", outOfOrder_}, {"Program order only", !outOfOrder_}};
    case InsideTab::Branches:
        return {{"Always not taken", predictor_ == PredictorKind::AlwaysNotTaken},
                {"1-bit", predictor_ == PredictorKind::OneBit},
                {"2-bit counter", predictor_ == PredictorKind::TwoBit}};
    case InsideTab::Cache:
        return {{"Direct-mapped", ways_ == 1}, {"2-way", ways_ == 2}};
    }
    return {};
}

void InsideCpuViewModel::pickOption(std::size_t index) {
    switch (tab_) {
    case InsideTab::Pipeline:
        if (index == 0) {
            forwarding_ = !forwarding_;
        } else if (index <= 2) {
            perfectBranches_ = index == 1;
        }
        break;
    case InsideTab::OutOfOrder:
        if (index <= 1) {
            outOfOrder_ = index == 0;
        }
        break;
    case InsideTab::Branches:
        if (index <= 2) {
            constexpr std::array<PredictorKind, 3> kinds = {
                PredictorKind::AlwaysNotTaken, PredictorKind::OneBit, PredictorKind::TwoBit};
            predictor_ = kinds[index];
        }
        break;
    case InsideTab::Cache:
        if (index <= 1) {
            ways_ = index + 1;
        }
        break;
    }
    rebuild();
    position_ = first();
}

std::vector<InsideStat> InsideCpuViewModel::stats() const {
    const int c = position_;
    auto ofLast = [&] { return std::to_string(c) + " of " + std::to_string(last()); };
    switch (tab_) {
    case InsideTab::Pipeline: {
        int done = 0;
        int total = 0;
        for (const auto& r : pipe_) {
            if (!r.wrongPath) {
                ++total;
                done += r.cycle[4] <= c ? 1 : 0;
            }
        }
        return {{"Cycle", ofLast()},
                {"Finished", std::to_string(done) + " of " + std::to_string(total)},
                {"Stall cycles (whole run)", std::to_string(dataStalls_)},
                {"Cycles lost to wrong guesses", std::to_string(flushCycles_)}};
    }
    case InsideTab::OutOfOrder: {
        int retired = 0;
        int running = 0;
        for (const auto& r : ooo_) {
            retired += r.commit != 0 && r.commit <= c ? 1 : 0;
            running += r.issue != 0 && r.issue <= c && c < r.complete ? 1 : 0;
        }
        std::string perCycle = "-";
        if (oooCycles_ > 0) {
            const int hundredths =
                static_cast<int>(ooo_.size()) * 100 / oooCycles_; // instructions per cycle
            perCycle = std::to_string(hundredths / 100) + "." + (hundredths % 100 < 10 ? "0" : "") +
                       std::to_string(hundredths % 100);
        }
        return {{"Cycle", ofLast()},
                {"Retired", std::to_string(retired) + " of " + std::to_string(ooo_.size())},
                {"Running now", std::to_string(running)},
                {"Instructions per cycle (whole run)", perCycle}};
    }
    case InsideTab::Branches: {
        int wrong = 0;
        for (int i = 0; i < c; ++i) {
            wrong += predictions_[static_cast<std::size_t>(i)].correct() ? 0 : 1;
        }
        return {{"Branches", ofLast()},
                {"Right", std::to_string(c - wrong)},
                {"Wrong", std::to_string(wrong)},
                {"Cycles lost", std::to_string(wrong * kMispredictCost)}};
    }
    case InsideTab::Cache: {
        auto cache = runCache(reads_, ways_, c, nullptr);
        const auto& s = cache.stats();
        const auto total = std::max<std::uint64_t>(1, s.hits + s.misses);
        return {{"Reads", ofLast()},
                {"Hits", std::to_string(s.hits)},
                {"Misses", std::to_string(s.misses)},
                {"Hit rate",
                 c == 0 ? "-" : std::to_string((s.hits * 200 + total) / (2 * total)) + "%"}};
    }
    }
    return {};
}

// ---------------------------------------------------------------------------------------------
// Pipeline

namespace {

/// The stage an instruction is in during cycle `k`, given the cycle it enters each stage.
/// (A Release build with GCC 13 lost the WB stage when this was an inline loop with a ternary.)
/// A stage lasts until the next one starts; the last one (WB) lasts one cycle.
std::optional<std::size_t> stageAt(const std::array<int, 5>& enter, int k) {
    std::optional<std::size_t> found;
    for (std::size_t j = 0; j < enter.size(); ++j) {
        if (k >= enter.at(j)) {
            found = j;
        }
    }
    if (found.has_value() && *found + 1 == enter.size() && k > enter.back()) {
        return std::nullopt; // finished: write-back took one cycle
    }
    return found;
}

} // namespace

std::vector<PipelineGridRow> InsideCpuViewModel::pipelineRows() const {
    const int c = position_;
    std::vector<PipelineGridRow> rows;
    for (const auto& r : pipe_) {
        PipelineGridRow row;
        row.instruction = r.text;
        row.wrongPath = r.wrongPath;
        row.note = r.wrongPath ? "wrong path" : "";
        row.cells.resize(static_cast<std::size_t>(std::max(0, pipelineCycles_)));
        for (int k = 1; k <= pipelineCycles_ && k <= c; ++k) {
            auto& cell = row.cells[static_cast<std::size_t>(k - 1)];
            if (r.wrongPath) {
                if (k < r.cycle[0] || k > r.flushAfter) {
                    continue;
                }
                const bool decoding = k >= r.cycle[1];
                cell.text = std::string(microarch::kStageNames[decoding ? 1 : 0]);
                cell.kind = CellKind::Flushed;
                continue;
            }
            const auto stage = stageAt(r.cycle, k);
            if (stage.has_value()) {
                cell.text = std::string(microarch::kStageNames.at(*stage));
                cell.kind = k == r.cycle.at(*stage) ? CellKind::Stage : CellKind::Waiting;
            }
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

// ---------------------------------------------------------------------------------------------
// Out of order

std::vector<OooTableRow> InsideCpuViewModel::oooRows() const {
    std::vector<OooTableRow> rows = ooo_;
    const int c = position_;
    for (auto& r : rows) {
        r.dispatched = r.dispatch != 0 && r.dispatch <= c;
        r.issued = r.issue != 0 && r.issue <= c;
        r.completed = r.complete != 0 && r.complete <= c;
        r.committed = r.commit != 0 && r.commit <= c;
    }
    return rows;
}

std::vector<RobSlot> InsideCpuViewModel::rob() const {
    constexpr std::size_t kRobSize = 8; // OutOfOrderConfig's default
    std::vector<RobSlot> slots;
    const int c = position_;
    for (const auto& r : ooo_) {
        if (r.dispatch == 0 || r.dispatch > c || (r.commit != 0 && r.commit <= c)) {
            continue;
        }
        RobSlot slot;
        slot.instruction = r.instruction;
        if (r.issue == 0 || c < r.issue) {
            slot.state = RobState::Waiting;
            slot.stateText = "waiting for its inputs";
        } else if (c < r.complete) {
            slot.state = RobState::Running;
            slot.stateText = "running";
        } else {
            slot.state = RobState::Done;
            slot.stateText = "done, waits to retire";
        }
        slots.push_back(std::move(slot));
    }
    while (slots.size() < kRobSize) {
        slots.push_back(RobSlot{"", RobState::Empty, "free"});
    }
    return slots;
}

// ---------------------------------------------------------------------------------------------
// Branch prediction

std::vector<BranchTableRow> InsideCpuViewModel::branchRows() const {
    std::vector<BranchTableRow> rows;
    for (std::size_t i = 0; i < predictions_.size(); ++i) {
        const auto& p = predictions_[i];
        BranchTableRow row;
        row.run = "Branch " + std::to_string(i + 1);
        row.shown = static_cast<int>(i) < position_;
        row.current = static_cast<int>(i) + 1 == position_;
        row.correct = p.correct();
        if (row.shown) {
            row.guess = p.predicted ? "taken" : "not taken";
            row.actual = p.actual ? "taken" : "not taken";
            row.result = p.correct() ? "right"
                                     : "wrong: " + std::to_string(kMispredictCost) + " cycles lost";
            row.after = std::string(microarch::stateName(predictor_, p.stateAfter));
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

std::vector<PredictorStateBox> InsideCpuViewModel::predictorStates() const {
    unsigned state = 0;
    if (!predictions_.empty()) {
        state = position_ == 0 ? predictions_.front().stateBefore
                               : predictions_[static_cast<std::size_t>(position_ - 1)].stateAfter;
    }
    std::vector<PredictorStateBox> boxes;
    switch (predictor_) {
    case PredictorKind::TwoBit:
        for (unsigned s = 0; s < 4; ++s) {
            boxes.push_back({std::string(microarch::stateName(predictor_, s)), s == state});
        }
        break;
    case PredictorKind::OneBit:
        for (unsigned s = 0; s < 2; ++s) {
            boxes.push_back({std::string(microarch::stateName(predictor_, s)), s == state});
        }
        break;
    default:
        boxes.push_back({std::string(microarch::stateName(predictor_, 0)), true});
        break;
    }
    return boxes;
}

std::string InsideCpuViewModel::predictorNote() const {
    switch (predictor_) {
    case PredictorKind::TwoBit:
        return "It needs two wrong guesses in a row to change its mind, so one loop exit costs "
               "only one miss.";
    case PredictorKind::OneBit:
        return "It repeats whatever happened last time, so a loop exit costs a miss at the exit "
               "and another when the loop starts again.";
    default:
        return "It never learns. A loop branch is taken almost every time, so this guess is "
               "usually wrong.";
    }
}

// ---------------------------------------------------------------------------------------------
// Cache

std::string InsideCpuViewModel::cacheShape() const {
    const std::string size = std::to_string(kCacheBytes / kLineBytes) + " lines of " +
                             std::to_string(kLineBytes) + " bytes. ";
    return size + (ways_ == 1 ? "Direct-mapped: each address has exactly one line it can go in."
                              : "2-way: each address can go in either of 2 lines in its set; "
                                "the one used longest ago is replaced.");
}

std::vector<CacheLineRow> InsideCpuViewModel::cacheLines() const {
    std::vector<microarch::CacheAccess> accesses;
    const auto cache = runCache(reads_, ways_, position_, &accesses);
    std::vector<CacheLineRow> rows;
    const auto& sets = cache.lines();
    for (std::size_t s = 0; s < sets.size(); ++s) {
        for (std::size_t w = 0; w < sets[s].size(); ++w) {
            const auto& line = sets[s][w];
            CacheLineRow row;
            row.set = s;
            row.way = w;
            row.valid = line.valid;
            if (line.valid) {
                const std::uint64_t start = ((line.tag << cache.indexBits()) | s)
                                            << cache.offsetBits();
                row.tag = hexAddress(line.tag);
                row.range = hexAddress(start) + " to " + hexAddress(start + kLineBytes - 1);
            } else {
                row.tag = "-";
                row.range = "empty";
            }
            row.lastUsed =
                !accesses.empty() && accesses.back().split.index == s && accesses.back().way == w;
            rows.push_back(std::move(row));
        }
    }
    return rows;
}

std::vector<CacheReadRow> InsideCpuViewModel::cacheReads() const {
    std::vector<microarch::CacheAccess> accesses;
    (void)runCache(reads_, ways_, position_, &accesses);
    std::vector<CacheReadRow> rows;
    for (std::size_t i = 0; i < reads_.size(); ++i) {
        CacheReadRow row;
        row.address = hexAddress(reads_[i]);
        row.shown = i < accesses.size();
        row.current = i + 1 == accesses.size();
        if (row.shown) {
            row.hit = accesses[i].hit;
            row.result = row.hit ? "hit" : "miss";
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

std::vector<InsideStat> InsideCpuViewModel::addressSplit() const {
    if (reads_.empty()) {
        return {};
    }
    const auto cache = runCache(reads_, ways_, 0, nullptr);
    const Address a = reads_[static_cast<std::size_t>(std::max(position_ - 1, 0))];
    const auto s = cache.split(a);
    return {{"Address", hexAddress(a)},
            {"Tag", hexAddress(s.tag)},
            {"Set", std::to_string(s.index)},
            {"Byte in line", std::to_string(s.offset)}};
}

// ---------------------------------------------------------------------------------------------
// What is happening

std::vector<std::string> InsideCpuViewModel::explanation() const {
    std::vector<std::string> say;
    const int c = position_;
    switch (tab_) {
    case InsideTab::Pipeline: {
        for (std::size_t i = 0; i < pipe_.size(); ++i) {
            const auto& r = pipe_[i];
            if (r.wrongPath) {
                continue;
            }
            if (r.flushedBefore && r.cycle[0] == c) {
                int thrown = 0;
                for (std::size_t j = i; j-- > 0 && pipe_[j].wrongPath;) {
                    ++thrown;
                }
                say.push_back("The branch before " + quoted(r.text) +
                              " was guessed wrongly. It is checked in the EX stage, so " +
                              std::to_string(thrown) +
                              " wrong-path instructions are thrown away and fetching starts "
                              "again here.");
            }
            for (std::size_t j = 0; j < 4; ++j) {
                if (c > r.cycle[j] && c < r.cycle[j + 1] && !r.reason.empty()) {
                    // Without forwarding the model keeps the instruction out of ID until it
                    // can read its registers there.
                    say.push_back(quoted(r.text) +
                                  (j == 0
                                       ? " cannot move into ID yet"
                                       : " is held in " + std::string(microarch::kStageNames[j])) +
                                  ": it " + r.reason + ".");
                }
            }
            if (c == r.cycle[2] && !r.forwards.empty()) {
                std::string list;
                for (const auto& f : r.forwards) {
                    list += (list.empty() ? "" : " and ") + f;
                }
                say.push_back(quoted(r.text) + " gets " + list +
                              " by forwarding, without waiting for write-back.");
            }
        }
        if (say.empty()) {
            say.push_back(c >= pipelineCycles_
                              ? "All instructions are finished. Turn forwarding off, or guess "
                                "branches not taken, to see what each costs."
                              : "Cycle " + std::to_string(c) +
                                    ": each instruction moves one stage along unless something "
                                    "holds it back.");
        }
        break;
    }
    case InsideTab::OutOfOrder: {
        std::vector<std::string> retiring;
        for (std::size_t i = 0; i < ooo_.size(); ++i) {
            const auto& r = ooo_[i];
            if (r.issue == c) {
                std::string line = quoted(r.instruction) + " starts running";
                for (std::size_t j = 0; j < i; ++j) {
                    if (ooo_[j].issue == 0 || ooo_[j].issue > c) {
                        line += ", ahead of " + quoted(ooo_[j].instruction) +
                                ", which is still waiting";
                        break;
                    }
                }
                say.push_back(line + ".");
            }
            if (r.dispatch != 0 && r.dispatch + 1 == c && r.issue > c && !r.waitedFor.empty()) {
                say.push_back(quoted(r.instruction) + " waits: it " + r.waitedFor + ".");
            }
            if (r.commit == c) {
                retiring.push_back(quoted(r.instruction));
            }
        }
        if (!retiring.empty()) {
            std::string list;
            for (std::size_t k = 0; k < retiring.size(); ++k) {
                list += (k == 0 ? "" : " and ") + retiring[k];
            }
            say.push_back(list + (retiring.size() == 1 ? " retires" : " retire") +
                          ", in program order.");
        }
        if (say.empty()) {
            say.push_back(outOfOrder_ ? "Cycle " + std::to_string(c) +
                                            ": instructions wait for their inputs, not for the "
                                            "instruction above them."
                                      : "Cycle " + std::to_string(c) +
                                            ": in program order, nobody may start before the "
                                            "instruction above it.");
        }
        if (c >= oooCycles_) {
            say.push_back("Finished in " + std::to_string(oooCycles_) + " cycles. " +
                          (outOfOrder_ ? "Pick Program order only to compare."
                                       : "Pick Out of order to compare."));
        }
        break;
    }
    case InsideTab::Branches: {
        if (c == 0) {
            say.push_back("The program runs " + std::to_string(predictions_.size()) +
                          " branches. A loop branch jumps back (taken) every time except the "
                          "last, when it falls through (not taken) to leave the loop.");
        } else {
            const auto& p = predictions_[static_cast<std::size_t>(c - 1)];
            say.push_back("Branch " + std::to_string(c) + ": the predictor guessed " +
                          (p.predicted ? "taken" : "not taken") + " and the branch was " +
                          (p.actual ? "taken" : "not taken") + ". " +
                          (p.correct() ? "Right, so no time is lost."
                                       : "Wrong, so the pipeline throws away what it fetched and "
                                         "starts again: " +
                                             std::to_string(kMispredictCost) + " cycles lost."));
        }
        break;
    }
    case InsideTab::Cache: {
        if (c == 0) {
            say.push_back("The program reads " + std::to_string(reads_.size()) +
                          " addresses. Each miss brings in a whole " + std::to_string(kLineBytes) +
                          "-byte line, so the next reads nearby are hits.");
        } else {
            std::vector<microarch::CacheAccess> accesses;
            (void)runCache(reads_, ways_, c, &accesses);
            const auto& a = accesses.back();
            say.push_back("Read " + hexAddress(a.address) + " goes to set " +
                          std::to_string(a.split.index) + ": " +
                          (a.hit ? "the line is already there, a hit."
                                 : "the line is not there, a miss, so it is loaded from "
                                   "memory."));
            if (a.evictedTag) {
                say.push_back("The line with tag " + hexAddress(*a.evictedTag) +
                              " had to make room. Two addresses that need the same set keep "
                              "pushing each other out." +
                              (ways_ == 1 ? " Try 2-way to see fewer of these." : ""));
            }
        }
        break;
    }
    }
    return say;
}

} // namespace cpulab::viewmodel
