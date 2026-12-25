// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/viewmodel/InsideCpuViewModel.hpp"

#include "cpulab/core/microarch/Cache.hpp"
#include "cpulab/core/microarch/OutOfOrder.hpp"
#include "cpulab/core/microarch/Pipeline.hpp"
#include "cpulab/viewmodel/Format.hpp"
#include "cpulab/viewmodel/Text.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <map>
#include <optional>

namespace cpulab::viewmodel {

namespace {

using microarch::PredictorKind;
using microarch::Replacement;
using microarch::TargetBuffer;
using microarch::WritePolicy;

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

// The choices in the drop-down lists, in list order.
constexpr std::array<unsigned, 4> kWidths = {1, 2, 3, 4};
constexpr std::array<unsigned, 4> kRobSizes = {4, 8, 16, 32};
constexpr std::array<unsigned, 3> kUnits = {1, 2, 0};
constexpr std::array<PredictorKind, 5> kPredictors = {
    PredictorKind::AlwaysNotTaken, PredictorKind::AlwaysTaken, PredictorKind::OneBit,
    PredictorKind::TwoBit, PredictorKind::Gshare};
constexpr std::array<TargetBuffer, 3> kTargets = {TargetBuffer::Perfect, TargetBuffer::Buffer,
                                                  TargetBuffer::None};
constexpr std::array<std::size_t, 4> kCacheSizes = {32, 64, 128, 256};
constexpr std::array<std::size_t, 3> kLineSizes = {8, 16, 32};
constexpr std::array<std::size_t, 4> kWays = {1, 2, 4, 0};
constexpr std::array<Replacement, 3> kReplacements = {Replacement::Lru, Replacement::Fifo,
                                                      Replacement::Random};
constexpr std::array<WritePolicy, 2> kWrites = {WritePolicy::WriteBackAllocate,
                                                WritePolicy::WriteThroughNoAllocate};
constexpr std::array<PipelineBranches, 3> kPipelineBranches = {
    PipelineBranches::AllRight, PipelineBranches::NotTaken, PipelineBranches::Predictor};

/// Where `value` is in `list`, or 0 when it is not there.
template <typename T, std::size_t N>
std::size_t indexOf(const std::array<T, N>& list, const T& value) {
    const auto it = std::find(list.begin(), list.end(), value);
    return it == list.end() ? 0 : static_cast<std::size_t>(it - list.begin());
}

/// The cache the settings describe. Ways are capped at the number of lines.
microarch::CacheConfig cacheConfig(const InsideSettings& s) {
    const std::size_t lines = std::max<std::size_t>(1, s.cacheBytes / s.lineBytes);
    const std::size_t ways = s.ways == 0 ? lines : std::min(s.ways, lines);
    return {.sizeBytes = s.cacheBytes,
            .lineBytes = s.lineBytes,
            .ways = ways,
            .replacement = s.replacement,
            .writePolicy = s.writes};
}

std::string predictorName(PredictorKind kind) {
    switch (kind) {
    case PredictorKind::AlwaysNotTaken:
        return std::string(text("inside.predictor.notTaken"));
    case PredictorKind::AlwaysTaken:
        return std::string(text("inside.predictor.taken"));
    case PredictorKind::OneBit:
        return std::string(text("inside.predictor.oneBit"));
    case PredictorKind::TwoBit:
        return std::string(text("inside.predictor.twoBit"));
    case PredictorKind::Gshare:
        return std::string(text("inside.predictor.gshare"));
    }
    return "?";
}

std::string waysName(std::size_t ways) {
    switch (ways) {
    case 0:
        return std::string(text("inside.ways.full"));
    case 1:
        return std::string(text("inside.ways.direct"));
    default:
        return fill(text("inside.ways.n"), {std::to_string(ways)});
    }
}

std::string unitsName(unsigned units) {
    return units == 0 ? std::string(text("inside.units.any"))
                      : fill(text("inside.units.n"), {std::to_string(units)});
}

std::string bytes(std::size_t n) {
    return fill(text("inside.bytes"), {std::to_string(n)});
}

std::vector<std::string> onOff() {
    return {std::string(text("inside.on")), std::string(text("inside.off"))};
}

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

} // namespace

microarch::Cache InsideCpuViewModel::runCache(const InsideSettings& settings, int count,
                                              std::vector<microarch::CacheAccess>* accesses) const {
    auto made = microarch::Cache::create(cacheConfig(settings));
    microarch::Cache cache = std::move(made).value(); // every choice in the lists is valid
    for (int i = 0; i < count && static_cast<std::size_t>(i) < reads_.size(); ++i) {
        const auto& r = reads_[static_cast<std::size_t>(i)];
        auto a = cache.access(r.address, r.write);
        if (accesses != nullptr) {
            accesses->push_back(a);
        }
    }
    return cache;
}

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
    std::vector<Access> reads;
    std::string token;
    auto flush = [&]() -> Status {
        if (token.empty()) {
            return {};
        }
        std::string t = token;
        token.clear();
        std::string digits = t;
        const bool write = digits.size() > 1 && (digits[0] == 'w' || digits[0] == 'W');
        if (write) {
            digits = digits.substr(1);
        }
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
                         "\" is not a hex address. Write addresses like 1000 or 0x1004, and w1004 "
                         "for a write."};
        }
        if (reads.size() == kMaxReads) {
            return Error{"Please give at most " + std::to_string(kMaxReads) + " addresses."};
        }
        reads.push_back({value, write});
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
    for (const auto& a : reads_) {
        if (!out.empty()) {
            out += ' ';
        }
        out += (a.write ? "w" : "") + hexAddress(a.address).substr(2);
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
    case InsideTab::Compare:
        return 0;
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
    case InsideTab::Compare:
        return "run";
    default:
        return "cycle";
    }
}

std::string InsideCpuViewModel::positionText() const {
    if (tab_ == InsideTab::Compare) {
        return std::string(text("inside.compare.position"));
    }
    return capitalised(unit()) + " " + std::to_string(position_) + " of " + std::to_string(last());
}

// ---------------------------------------------------------------------------------------------
// Running the models

void InsideCpuViewModel::rebuild() {
    // Pipeline, with wrong-path rows added where a branch was guessed wrongly.
    std::vector<bool> mistakes(trace_.size(), false);
    if (settings_.pipelineBranches == PipelineBranches::Predictor) {
        mistakes = microarch::mispredictionMask(trace_, {.kind = settings_.predictor});
    }
    const auto result = microarch::simulatePipeline(
        trace_, {.forwarding = settings_.forwarding},
        settings_.pipelineBranches == PipelineBranches::NotTaken ? nullptr : &mistakes);
    std::map<Address, std::string> textAt;
    std::map<Address, Address> targetOf; // where each branch goes when it is taken
    for (std::size_t i = 0; i < trace_.size(); ++i) {
        textAt.emplace(trace_[i].pc, trace_[i].text);
        if (trace_[i].kind == microarch::OpKind::Branch && trace_[i].taken &&
            i + 1 < trace_.size()) {
            targetOf.emplace(trace_[i].pc, trace_[i + 1].pc);
        }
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
                // Taken but guessed not taken: the wrong path is the next lines. Not taken but
                // guessed taken: the wrong path starts at the branch's target.
                Address start0 = branch.op.pc + 4U;
                if (!branch.op.taken) {
                    const auto target = targetOf.find(branch.op.pc);
                    start0 = target != targetOf.end() ? target->second : 0;
                }
                const Address pc = start0 + 4U * static_cast<Address>(k);
                const auto found = start0 == 0 ? textAt.end() : textAt.find(pc);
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
    const auto ooo = microarch::simulateOutOfOrder(trace_, {.outOfOrder = settings_.outOfOrder,
                                                            .renaming = settings_.renaming,
                                                            .width = settings_.width,
                                                            .robSize = settings_.robSize,
                                                            .unitsPerKind = settings_.units});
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
    predictions_ =
        microarch::predictTrace(trace_, {.kind = settings_.predictor, .target = settings_.target});

    clampPosition();
}

// ---------------------------------------------------------------------------------------------
// Options and numbers

std::vector<InsideOption> InsideCpuViewModel::options() const {
    const auto& st = settings_;
    switch (tab_) {
    case InsideTab::Pipeline:
        return {{"Forwarding on", st.forwarding},
                {"Guess every branch right", st.pipelineBranches == PipelineBranches::AllRight},
                {"Guess branches not taken", st.pipelineBranches == PipelineBranches::NotTaken}};
    case InsideTab::OutOfOrder:
        return {{"Out of order", st.outOfOrder}, {"Program order only", !st.outOfOrder}};
    case InsideTab::Branches:
        return {{"Always not taken", st.predictor == PredictorKind::AlwaysNotTaken},
                {"1-bit", st.predictor == PredictorKind::OneBit},
                {"2-bit counter", st.predictor == PredictorKind::TwoBit}};
    case InsideTab::Cache:
        return {{"Direct-mapped", st.ways == 1}, {"2-way", st.ways == 2}};
    case InsideTab::Compare:
        return {};
    }
    return {};
}

void InsideCpuViewModel::pickOption(std::size_t index) {
    auto& st = settings_;
    switch (tab_) {
    case InsideTab::Pipeline:
        if (index == 0) {
            st.forwarding = !st.forwarding;
        } else if (index <= 2) {
            st.pipelineBranches =
                index == 1 ? PipelineBranches::AllRight : PipelineBranches::NotTaken;
        }
        break;
    case InsideTab::OutOfOrder:
        if (index <= 1) {
            st.outOfOrder = index == 0;
        }
        break;
    case InsideTab::Branches:
        if (index <= 2) {
            constexpr std::array<PredictorKind, 3> kinds = {
                PredictorKind::AlwaysNotTaken, PredictorKind::OneBit, PredictorKind::TwoBit};
            st.predictor = kinds.at(index);
        }
        break;
    case InsideTab::Cache:
        if (index <= 1) {
            st.ways = index + 1;
        }
        break;
    case InsideTab::Compare:
        break;
    }
    rebuild();
    position_ = first();
}

// ---------------------------------------------------------------------------------------------
// Settings and presets

void InsideCpuViewModel::setSettings(const InsideSettings& settings) {
    InsideSettings s = settings;
    // Keep every value to one the drop-down lists offer.
    s.width = kWidths.at(indexOf(kWidths, s.width));
    s.robSize = kRobSizes.at(indexOf(kRobSizes, s.robSize));
    s.units = kUnits.at(indexOf(kUnits, s.units));
    s.cacheBytes = kCacheSizes.at(indexOf(kCacheSizes, s.cacheBytes));
    s.lineBytes = kLineSizes.at(indexOf(kLineSizes, s.lineBytes));
    s.ways = kWays.at(indexOf(kWays, s.ways));
    settings_ = s;
    rebuild();
    position_ = first();
}

std::vector<InsideSetting> InsideCpuViewModel::settingLists() const {
    const auto& st = settings_;
    auto label = [](std::string_view key) { return std::string(text(key)); };
    std::vector<InsideSetting> lists;
    switch (tab_) {
    case InsideTab::Pipeline:
        lists.push_back({label("inside.setting.forwarding"), onOff(), st.forwarding ? 0U : 1U});
        lists.push_back({label("inside.setting.pipelineBranches"),
                         {label("inside.branches.allRight"), label("inside.branches.notTaken"),
                          label("inside.branches.predictor")},
                         indexOf(kPipelineBranches, st.pipelineBranches)});
        break;
    case InsideTab::OutOfOrder: {
        lists.push_back({label("inside.setting.order"),
                         {label("inside.order.ooo"), label("inside.order.program")},
                         st.outOfOrder ? 0U : 1U});
        InsideSetting width{label("inside.setting.width"), {}, indexOf(kWidths, st.width)};
        for (const auto w : kWidths) {
            width.choices.push_back(std::to_string(w));
        }
        lists.push_back(std::move(width));
        InsideSetting rob{label("inside.setting.rob"), {}, indexOf(kRobSizes, st.robSize)};
        for (const auto r : kRobSizes) {
            rob.choices.push_back(fill(text("inside.entries"), {std::to_string(r)}));
        }
        lists.push_back(std::move(rob));
        InsideSetting units{label("inside.setting.units"), {}, indexOf(kUnits, st.units)};
        for (const auto u : kUnits) {
            units.choices.push_back(unitsName(u));
        }
        lists.push_back(std::move(units));
        lists.push_back({label("inside.setting.renaming"), onOff(), st.renaming ? 0U : 1U});
        break;
    }
    case InsideTab::Branches: {
        InsideSetting predictor{
            label("inside.setting.predictor"), {}, indexOf(kPredictors, st.predictor)};
        for (const auto k : kPredictors) {
            predictor.choices.push_back(predictorName(k));
        }
        lists.push_back(std::move(predictor));
        lists.push_back({label("inside.setting.target"),
                         {label("inside.target.perfect"), label("inside.target.buffer"),
                          label("inside.target.none")},
                         indexOf(kTargets, st.target)});
        break;
    }
    case InsideTab::Cache: {
        InsideSetting size{
            label("inside.setting.cacheSize"), {}, indexOf(kCacheSizes, st.cacheBytes)};
        for (const auto b : kCacheSizes) {
            size.choices.push_back(bytes(b));
        }
        lists.push_back(std::move(size));
        InsideSetting line{label("inside.setting.lineSize"), {}, indexOf(kLineSizes, st.lineBytes)};
        for (const auto b : kLineSizes) {
            line.choices.push_back(bytes(b));
        }
        lists.push_back(std::move(line));
        InsideSetting ways{label("inside.setting.ways"), {}, indexOf(kWays, st.ways)};
        for (const auto w : kWays) {
            ways.choices.push_back(waysName(w));
        }
        lists.push_back(std::move(ways));
        lists.push_back({label("inside.setting.replacement"),
                         {label("inside.replacement.lru"), label("inside.replacement.fifo"),
                          label("inside.replacement.random")},
                         indexOf(kReplacements, st.replacement)});
        lists.push_back({label("inside.setting.writes"),
                         {label("inside.writes.back"), label("inside.writes.through")},
                         indexOf(kWrites, st.writes)});
        break;
    }
    case InsideTab::Compare:
        break;
    }
    return lists;
}

void InsideCpuViewModel::pickSetting(std::size_t list, std::size_t choice) {
    InsideSettings& st = settings_;
    auto pick = [choice](const auto& options, auto& field) {
        if (choice < options.size()) {
            field = options[choice];
        }
    };
    switch (tab_) {
    case InsideTab::Pipeline:
        if (list == 0 && choice <= 1) {
            st.forwarding = choice == 0;
        } else if (list == 1) {
            pick(kPipelineBranches, st.pipelineBranches);
        }
        break;
    case InsideTab::OutOfOrder:
        if (list == 0 && choice <= 1) {
            st.outOfOrder = choice == 0;
        } else if (list == 1) {
            pick(kWidths, st.width);
        } else if (list == 2) {
            pick(kRobSizes, st.robSize);
        } else if (list == 3) {
            pick(kUnits, st.units);
        } else if (list == 4 && choice <= 1) {
            st.renaming = choice == 0;
        }
        break;
    case InsideTab::Branches:
        if (list == 0) {
            pick(kPredictors, st.predictor);
        } else if (list == 1) {
            pick(kTargets, st.target);
        }
        break;
    case InsideTab::Cache:
        if (list == 0) {
            pick(kCacheSizes, st.cacheBytes);
        } else if (list == 1) {
            pick(kLineSizes, st.lineBytes);
        } else if (list == 2) {
            pick(kWays, st.ways);
        } else if (list == 3) {
            pick(kReplacements, st.replacement);
        } else if (list == 4) {
            pick(kWrites, st.writes);
        }
        break;
    case InsideTab::Compare:
        break;
    }
    rebuild();
    position_ = first();
}

InsideSettings InsideCpuViewModel::presetSettings(InsidePreset preset) {
    InsideSettings s;
    if (preset == InsidePreset::SimpleRisc) {
        // The textbook 5-stage core: one instruction at a time, in program order, guessing
        // "not taken", with a small direct-mapped cache.
        s.forwarding = true;
        s.pipelineBranches = PipelineBranches::NotTaken;
        s.outOfOrder = false;
        s.renaming = false;
        s.width = 1;
        s.robSize = 4;
        s.units = 1;
        s.predictor = PredictorKind::AlwaysNotTaken;
        s.target = TargetBuffer::None;
        s.cacheBytes = 64;
        s.lineBytes = 16;
        s.ways = 1;
        s.replacement = Replacement::Lru;
        s.writes = WritePolicy::WriteThroughNoAllocate;
    } else {
        // A modern core in miniature: 4 wide, out of order, a 2-bit predictor with a target
        // buffer, and a bigger 4-way cache. (gshare needs a longer program than the example
        // to learn its patterns, so it is a choice in the list, not part of the preset.)
        s.forwarding = true;
        s.pipelineBranches = PipelineBranches::Predictor;
        s.outOfOrder = true;
        s.renaming = true;
        s.width = 4;
        s.robSize = 32;
        s.units = 2;
        s.predictor = PredictorKind::TwoBit;
        s.target = TargetBuffer::Buffer;
        s.cacheBytes = 256;
        s.lineBytes = 16;
        s.ways = 4;
        s.replacement = Replacement::Lru;
        s.writes = WritePolicy::WriteBackAllocate;
    }
    return s;
}

std::string InsideCpuViewModel::presetName(InsidePreset preset) {
    return std::string(
        text(preset == InsidePreset::SimpleRisc ? "inside.preset.simple" : "inside.preset.modern"));
}

void InsideCpuViewModel::applyPreset(InsidePreset preset) {
    setSettings(presetSettings(preset));
}

std::optional<InsidePreset> InsideCpuViewModel::matchingPreset() const {
    for (const auto p : {InsidePreset::SimpleRisc, InsidePreset::ModernOutOfOrder}) {
        if (settings_ == presetSettings(p)) {
            return p;
        }
    }
    return std::nullopt;
}

std::vector<std::string> InsideCpuViewModel::describe(const InsideSettings& st) {
    std::vector<std::string> out;
    std::string branches;
    switch (st.pipelineBranches) {
    case PipelineBranches::AllRight:
        branches = std::string(text("inside.branches.allRight"));
        break;
    case PipelineBranches::NotTaken:
        branches = std::string(text("inside.branches.notTaken"));
        break;
    case PipelineBranches::Predictor:
        branches = std::string(text("inside.branches.predictor"));
        break;
    }
    out.push_back(fill(text("inside.describe.pipeline"),
                       {std::string(text(st.forwarding ? "inside.on" : "inside.off")), branches}));
    out.push_back(fill(text(st.outOfOrder ? "inside.describe.ooo" : "inside.describe.inOrder"),
                       {std::to_string(st.width), std::to_string(st.robSize), unitsName(st.units),
                        std::string(text(st.renaming ? "inside.on" : "inside.off"))}));
    std::string target;
    switch (st.target) {
    case TargetBuffer::Perfect:
        target = std::string(text("inside.target.perfect"));
        break;
    case TargetBuffer::Buffer:
        target = std::string(text("inside.target.buffer"));
        break;
    case TargetBuffer::None:
        target = std::string(text("inside.target.none"));
        break;
    }
    out.push_back(fill(text("inside.describe.branches"), {predictorName(st.predictor), target}));
    out.push_back(fill(text("inside.describe.cache"),
                       {bytes(st.cacheBytes), bytes(st.lineBytes), waysName(st.ways),
                        std::string(text(st.writes == WritePolicy::WriteBackAllocate
                                             ? "inside.writes.back"
                                             : "inside.writes.through"))}));
    return out;
}

// ---------------------------------------------------------------------------------------------
// Compare runs

void InsideCpuViewModel::keepAsRunA() {
    runA_ = settings_;
}

void InsideCpuViewModel::clearRunA() {
    runA_.reset();
}

void InsideCpuViewModel::comparePresets() {
    runA_ = presetSettings(InsidePreset::SimpleRisc);
    applyPreset(InsidePreset::ModernOutOfOrder);
}

InsideCpuViewModel::Totals InsideCpuViewModel::totals(const InsideSettings& st) const {
    Totals t;
    std::vector<bool> mistakes(trace_.size(), false);
    if (st.pipelineBranches == PipelineBranches::Predictor) {
        mistakes = microarch::mispredictionMask(trace_, {.kind = st.predictor});
    }
    t.pipelineCycles = microarch::simulatePipeline(
                           trace_, {.forwarding = st.forwarding},
                           st.pipelineBranches == PipelineBranches::NotTaken ? nullptr : &mistakes)
                           .totalCycles;
    t.oooCycles = microarch::simulateOutOfOrder(trace_, {.outOfOrder = st.outOfOrder,
                                                         .renaming = st.renaming,
                                                         .width = st.width,
                                                         .robSize = st.robSize,
                                                         .unitsPerKind = st.units})
                      .totalCycles;
    for (const auto& p :
         microarch::predictTrace(trace_, {.kind = st.predictor, .target = st.target})) {
        t.branchCyclesLost += p.cyclesLost(kMispredictCost);
    }
    const auto cache = runCache(st, static_cast<int>(reads_.size()), nullptr);
    t.hits = cache.stats().hits;
    t.misses = cache.stats().misses;
    return t;
}

std::vector<CompareRow> InsideCpuViewModel::compareRows() const {
    if (!runA_) {
        return {};
    }
    const Totals a = totals(*runA_);
    const Totals b = totals(settings_);
    auto cycles = [](std::string_view key, int va, int vb) {
        CompareRow row;
        row.label = std::string(text(key));
        row.a = fill(text("inside.compare.cycles"), {std::to_string(va)});
        row.b = fill(text("inside.compare.cycles"), {std::to_string(vb)});
        row.aValue = va;
        row.bValue = vb;
        if (va != vb) {
            row.verdict = fill(text(vb < va ? "inside.compare.bFewer" : "inside.compare.aFewer"),
                               {std::to_string(vb < va ? va - vb : vb - va)});
        } else {
            row.verdict = std::string(text("inside.compare.same"));
        }
        return row;
    };
    std::vector<CompareRow> rows;
    rows.push_back(cycles("inside.compare.pipeline", a.pipelineCycles, b.pipelineCycles));
    rows.push_back(cycles("inside.compare.ooo", a.oooCycles, b.oooCycles));
    rows.push_back(cycles("inside.compare.branches", a.branchCyclesLost, b.branchCyclesLost));
    CompareRow hits;
    hits.label = std::string(text("inside.compare.cache"));
    const auto total = static_cast<std::uint64_t>(reads_.size());
    hits.a = fill(text("inside.compare.hits"), {std::to_string(a.hits), std::to_string(total)});
    hits.b = fill(text("inside.compare.hits"), {std::to_string(b.hits), std::to_string(total)});
    hits.aValue = static_cast<double>(a.hits);
    hits.bValue = static_cast<double>(b.hits);
    if (a.hits != b.hits) {
        hits.verdict = fill(text(b.hits > a.hits ? "inside.compare.bHits" : "inside.compare.aHits"),
                            {std::to_string(b.hits > a.hits ? b.hits - a.hits : a.hits - b.hits)});
    } else {
        hits.verdict = std::string(text("inside.compare.same"));
    }
    rows.push_back(std::move(hits));
    return rows;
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
        int lost = 0;
        for (int i = 0; i < c; ++i) {
            const auto& p = predictions_[static_cast<std::size_t>(i)];
            wrong += p.correct() ? 0 : 1;
            lost += p.cyclesLost(kMispredictCost);
        }
        return {{"Branches", ofLast()},
                {"Right", std::to_string(c - wrong)},
                {"Wrong", std::to_string(wrong)},
                {"Cycles lost", std::to_string(lost)}};
    }
    case InsideTab::Cache: {
        auto cache = runCache(settings_, c, nullptr);
        const auto& s = cache.stats();
        const auto total = std::max<std::uint64_t>(1, s.hits + s.misses);
        std::vector<InsideStat> out = {
            {"Reads", ofLast()},
            {"Hits", std::to_string(s.hits)},
            {"Misses", std::to_string(s.misses)},
            {"Hit rate",
             c == 0 ? "-" : std::to_string((s.hits * 200 + total) / (2 * total)) + "%"}};
        if (std::any_of(reads_.begin(), reads_.end(), [](const Access& a) { return a.write; })) {
            out.push_back(
                {std::string(text("inside.stat.writeBacks")), std::to_string(s.writeBacks)});
        }
        return out;
    }
    case InsideTab::Compare:
        return {};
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
    const std::size_t robSize = settings_.robSize;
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
    while (slots.size() < robSize) {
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
            if (!p.correct()) {
                row.result = "wrong: " + std::to_string(kMispredictCost) + " cycles lost";
            } else if (p.cyclesLost(kMispredictCost) > 0) {
                row.result = std::string(text("inside.branch.targetUnknown"));
            } else {
                row.result = "right";
            }
            row.after = std::string(microarch::stateName(settings_.predictor, p.stateAfter));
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
    const auto kind = settings_.predictor;
    std::vector<PredictorStateBox> boxes;
    switch (kind) {
    case PredictorKind::TwoBit:
    case PredictorKind::Gshare: // gshare: the counter it used for this branch
        for (unsigned s = 0; s < 4; ++s) {
            boxes.push_back({std::string(microarch::stateName(kind, s)), s == state});
        }
        break;
    case PredictorKind::OneBit:
        for (unsigned s = 0; s < 2; ++s) {
            boxes.push_back({std::string(microarch::stateName(kind, s)), s == state});
        }
        break;
    default:
        boxes.push_back({std::string(microarch::stateName(kind, 0)), true});
        break;
    }
    return boxes;
}

std::string InsideCpuViewModel::predictorNote() const {
    std::string note;
    switch (settings_.predictor) {
    case PredictorKind::TwoBit:
        note = "It needs two wrong guesses in a row to change its mind, so one loop exit costs "
               "only one miss.";
        break;
    case PredictorKind::OneBit:
        note = "It repeats whatever happened last time, so a loop exit costs a miss at the exit "
               "and another when the loop starts again.";
        break;
    case PredictorKind::AlwaysTaken:
        note = std::string(text("inside.note.alwaysTaken"));
        break;
    case PredictorKind::Gshare:
        note = std::string(text("inside.note.gshare"));
        break;
    default:
        note = "It never learns. A loop branch is taken almost every time, so this guess is "
               "usually wrong.";
        break;
    }
    if (settings_.target == TargetBuffer::Buffer) {
        note += " " + std::string(text("inside.note.targetBuffer"));
    } else if (settings_.target == TargetBuffer::None) {
        note += " " + std::string(text("inside.note.noTargetBuffer"));
    }
    return note;
}

std::string InsideCpuViewModel::outOfOrderNote() const {
    const auto& st = settings_;
    std::string note = fill(text(st.outOfOrder ? "inside.note.ooo" : "inside.note.inOrder"),
                            {std::to_string(st.width)});
    if (st.renaming) {
        note += " " + std::string(text("inside.note.renaming"));
    }
    if (st.units != 0) {
        note += " " + fill(text("inside.note.units"), {std::to_string(st.units)});
    }
    return note;
}

// ---------------------------------------------------------------------------------------------
// Cache

std::string InsideCpuViewModel::cacheShape() const {
    const auto config = cacheConfig(settings_);
    const std::size_t lines = config.sizeBytes / config.lineBytes;
    std::string out =
        std::to_string(lines) + " lines of " + std::to_string(config.lineBytes) + " bytes. ";
    if (config.ways == 1) {
        out += "Direct-mapped: each address has exactly one line it can go in.";
    } else {
        std::string_view rule = "inside.replace.lru";
        if (config.replacement == Replacement::Fifo) {
            rule = "inside.replace.fifo";
        } else if (config.replacement == Replacement::Random) {
            rule = "inside.replace.random";
        }
        out += fill(text(config.ways == lines ? "inside.shape.full" : "inside.shape.ways"),
                    {std::to_string(config.ways)}) +
               " " + std::string(text(rule));
    }
    out += " " + std::string(text(config.writePolicy == WritePolicy::WriteBackAllocate
                                      ? "inside.shape.writeBack"
                                      : "inside.shape.writeThrough"));
    return out;
}

std::vector<CacheLineRow> InsideCpuViewModel::cacheLines() const {
    std::vector<microarch::CacheAccess> accesses;
    const auto cache = runCache(settings_, position_, &accesses);
    const std::size_t lineBytes = cache.config().lineBytes;
    // A write-through write miss does not load a line, so no line was used.
    const bool lineUsed =
        !accesses.empty() && !(accesses.back().write && !accesses.back().hit &&
                               cache.config().writePolicy == WritePolicy::WriteThroughNoAllocate);
    std::vector<CacheLineRow> rows;
    const auto& sets = cache.lines();
    for (std::size_t s = 0; s < sets.size(); ++s) {
        for (std::size_t w = 0; w < sets[s].size(); ++w) {
            const auto& line = sets[s][w];
            CacheLineRow row;
            row.set = s;
            row.way = w;
            row.valid = line.valid;
            row.dirty = line.valid && line.dirty;
            if (line.valid) {
                const std::uint64_t start = ((line.tag << cache.indexBits()) | s)
                                            << cache.offsetBits();
                row.tag = hexAddress(line.tag);
                row.range = hexAddress(start) + " to " + hexAddress(start + lineBytes - 1);
            } else {
                row.tag = "-";
                row.range = "empty";
            }
            row.lastUsed = lineUsed && accesses.back().split.index == s && accesses.back().way == w;
            rows.push_back(std::move(row));
        }
    }
    return rows;
}

std::vector<CacheReadRow> InsideCpuViewModel::cacheReads() const {
    std::vector<microarch::CacheAccess> accesses;
    (void)runCache(settings_, position_, &accesses);
    std::vector<CacheReadRow> rows;
    for (std::size_t i = 0; i < reads_.size(); ++i) {
        CacheReadRow row;
        row.address = hexAddress(reads_[i].address);
        row.write = reads_[i].write;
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
    const auto cache = runCache(settings_, 0, nullptr);
    const Address a = reads_[static_cast<std::size_t>(std::max(position_ - 1, 0))].address;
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
            say.push_back(settings_.outOfOrder
                              ? "Cycle " + std::to_string(c) +
                                    ": instructions wait for their inputs, not for the "
                                    "instruction above them."
                              : "Cycle " + std::to_string(c) +
                                    ": in program order, nobody may start before the "
                                    "instruction above it.");
        }
        if (c >= oooCycles_) {
            say.push_back("Finished in " + std::to_string(oooCycles_) + " cycles. " +
                          (settings_.outOfOrder ? "Pick Program order only to compare."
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
            std::string verdict;
            if (!p.correct()) {
                verdict = "Wrong, so the pipeline throws away what it fetched and starts again: " +
                          std::to_string(kMispredictCost) + " cycles lost.";
            } else if (p.cyclesLost(kMispredictCost) > 0) {
                verdict = std::string(text(settings_.target == TargetBuffer::Buffer
                                               ? "inside.explain.targetMiss"
                                               : "inside.explain.noTarget"));
            } else {
                verdict = "Right, so no time is lost.";
            }
            say.push_back("Branch " + std::to_string(c) + ": the predictor guessed " +
                          (p.predicted ? "taken" : "not taken") + " and the branch was " +
                          (p.actual ? "taken" : "not taken") + ". " + verdict);
        }
        break;
    }
    case InsideTab::Cache: {
        if (c == 0) {
            say.push_back("The program reads " + std::to_string(reads_.size()) +
                          " addresses. Each miss brings in a whole " +
                          std::to_string(settings_.lineBytes) +
                          "-byte line, so the next reads nearby are hits.");
        } else {
            std::vector<microarch::CacheAccess> accesses;
            (void)runCache(settings_, c, &accesses);
            const auto& a = accesses.back();
            const bool through = settings_.writes == WritePolicy::WriteThroughNoAllocate;
            if (a.write) {
                std::string_view key = "inside.explain.writeHitBack";
                if (a.hit && through) {
                    key = "inside.explain.writeHitThrough";
                } else if (!a.hit) {
                    key = through ? "inside.explain.writeMissThrough"
                                  : "inside.explain.writeMissBack";
                }
                say.push_back(
                    fill(text(key), {hexAddress(a.address), std::to_string(a.split.index)}));
            } else {
                say.push_back("Read " + hexAddress(a.address) + " goes to set " +
                              std::to_string(a.split.index) + ": " +
                              (a.hit ? "the line is already there, a hit."
                                     : "the line is not there, a miss, so it is loaded from "
                                       "memory."));
            }
            if (a.evictedTag) {
                say.push_back(
                    "The line with tag " + hexAddress(*a.evictedTag) +
                    " had to make room. Two addresses that need the same set keep "
                    "pushing each other out." +
                    (cacheConfig(settings_).ways == 1 ? " Try 2-way to see fewer of these." : ""));
            }
            if (a.writeBack) {
                say.push_back(std::string(text("inside.explain.writeBack")));
            }
        }
        break;
    }
    case InsideTab::Compare: {
        if (!runA_) {
            say.push_back(std::string(text("inside.explain.compareStart")));
        } else {
            say.push_back(std::string(text("inside.explain.compareSame")));
            for (const auto& row : compareRows()) {
                say.push_back(row.label + ": " + row.verdict);
            }
        }
        break;
    }
    }
    return say;
}

} // namespace cpulab::viewmodel
