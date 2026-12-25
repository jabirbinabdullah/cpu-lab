// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/microarch/BranchPredictor.hpp"

#include <algorithm>

namespace cpulab::microarch {

std::string_view stateName(PredictorKind kind, unsigned state) noexcept {
    switch (kind) {
    case PredictorKind::AlwaysNotTaken:
        return "always not taken";
    case PredictorKind::AlwaysTaken:
        return "always taken";
    case PredictorKind::OneBit:
        return state != 0 ? "taken" : "not taken";
    case PredictorKind::TwoBit:
    case PredictorKind::Gshare:
        switch (state) {
        case 0:
            return "strongly not taken";
        case 1:
            return "weakly not taken";
        case 2:
            return "weakly taken";
        default:
            return "strongly taken";
        }
    }
    return "?";
}

BranchPredictor::BranchPredictor(PredictorConfig config) : config_(config) {
    config_.tableBits = std::clamp(config_.tableBits, 1U, 16U);
    config_.historyBits = std::clamp(config_.historyBits, 1U, 16U);
    // Two-bit counters start at "weakly not taken" (1); one-bit entries at "not taken".
    const std::uint8_t start =
        (config_.kind == PredictorKind::TwoBit || config_.kind == PredictorKind::Gshare) ? 1 : 0;
    table_.assign(std::size_t{1} << config_.tableBits, start);
    config_.targetBits = std::clamp(config_.targetBits, 1U, 16U);
    if (config_.target == TargetBuffer::Buffer) {
        targets_.resize(std::size_t{1} << config_.targetBits);
    }
}

unsigned BranchPredictor::indexFor(Address pc) const noexcept {
    const unsigned mask = (1U << config_.tableBits) - 1U;
    const auto word = static_cast<unsigned>(pc >> 2U); // instructions are 4 bytes apart
    if (config_.kind == PredictorKind::Gshare) {
        return (word ^ history_) & mask;
    }
    return word & mask;
}

Prediction BranchPredictor::predictAndUpdate(Address pc, bool taken, Address target) {
    Prediction p;
    p.pc = pc;
    p.actual = taken;
    p.history = history_;
    p.index = indexFor(pc);
    auto& entry = table_[p.index];
    p.stateBefore = entry;
    switch (config_.kind) {
    case PredictorKind::AlwaysNotTaken:
        p.predicted = false;
        break;
    case PredictorKind::AlwaysTaken:
        p.predicted = true;
        break;
    case PredictorKind::OneBit:
        p.predicted = entry != 0;
        entry = taken ? 1 : 0;
        break;
    case PredictorKind::TwoBit:
    case PredictorKind::Gshare:
        p.predicted = entry >= 2;
        if (taken && entry < 3) {
            ++entry;
        } else if (!taken && entry > 0) {
            --entry;
        }
        break;
    }
    p.stateAfter = entry;
    if (!targets_.empty()) {
        auto& slot = targets_[static_cast<std::size_t>(pc >> 2U) & (targets_.size() - 1)];
        p.targetKnown = slot.valid && slot.pc == pc && slot.target == target;
        if (taken) {
            slot = {true, pc, target};
        }
    } else {
        p.targetKnown = config_.target == TargetBuffer::Perfect;
    }
    if (config_.kind == PredictorKind::Gshare) {
        history_ = ((history_ << 1U) | (taken ? 1U : 0U)) & ((1U << config_.historyBits) - 1U);
    }
    return p;
}

std::vector<Prediction> predictTrace(const std::vector<MicroOp>& trace, PredictorConfig config) {
    BranchPredictor predictor(config);
    std::vector<Prediction> out;
    for (std::size_t i = 0; i < trace.size(); ++i) {
        const auto& op = trace[i];
        if (op.kind == OpKind::Branch) {
            // A taken branch's target is where the next instruction in the trace came from.
            const Address target = op.taken && i + 1 < trace.size() ? trace[i + 1].pc : 0;
            out.push_back(predictor.predictAndUpdate(op.pc, op.taken, target));
        }
    }
    return out;
}

std::vector<bool> mispredictionMask(const std::vector<MicroOp>& trace, PredictorConfig config) {
    BranchPredictor predictor(config);
    std::vector<bool> mask(trace.size(), false);
    for (std::size_t i = 0; i < trace.size(); ++i) {
        if (trace[i].kind == OpKind::Branch) {
            mask[i] = !predictor.predictAndUpdate(trace[i].pc, trace[i].taken).correct();
        }
    }
    return mask;
}

} // namespace cpulab::microarch
