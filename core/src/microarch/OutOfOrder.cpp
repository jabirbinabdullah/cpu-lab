// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/microarch/OutOfOrder.hpp"

#include <algorithm>
#include <array>

namespace cpulab::microarch {

namespace {
unsigned latencyOf(const MicroOp& op, const OutOfOrderConfig& c) {
    switch (op.kind) {
    case OpKind::Mul:
        return std::max(1U, c.mulLatency);
    case OpKind::Load:
        return std::max(1U, c.loadLatency);
    default:
        return std::max(1U, c.aluLatency);
    }
}
std::string regName(int r) {
    return "r" + std::to_string(r);
}
std::size_t unitIndex(OpKind kind) noexcept {
    switch (kind) {
    case OpKind::Mul:
        return 1;
    case OpKind::Load:
    case OpKind::Store:
        return 2;
    default:
        return 0;
    }
}
} // namespace

std::string_view unitName(OpKind kind) noexcept {
    constexpr std::array<std::string_view, 3> names = {"ALU", "multiply", "memory"};
    return names.at(unitIndex(kind));
}

OutOfOrderResult simulateOutOfOrder(const std::vector<MicroOp>& trace,
                                    const OutOfOrderConfig& config) {
    OutOfOrderResult result;
    const std::size_t n = trace.size();
    result.rows.resize(n);
    const unsigned width = std::max(1U, config.width);
    const std::size_t robSize = std::max(1U, config.robSize);
    int physical = 32; // architectural registers r0..r31 map to p0..p31 at the start
    for (std::size_t i = 0; i < n; ++i) {
        result.rows[i].op = trace[i];
        if (config.renaming && trace[i].dest > 0) {
            result.rows[i].renamed = regName(trace[i].dest) + " -> p" + std::to_string(physical++);
        }
    }

    std::size_t dispatched = 0;
    std::size_t committed = 0;
    const int cycleCap = static_cast<int>(n) * 64 + 64;
    int cycle = 1;
    for (; committed < n && cycle < cycleCap; ++cycle) {
        // 1. Commit, oldest first, only results finished in an earlier cycle.
        for (unsigned k = 0; k < width && committed < dispatched; ++k) {
            auto& row = result.rows[committed];
            if (row.issue == 0 || row.complete >= cycle) {
                break;
            }
            row.commit = cycle;
            ++committed;
        }
        // 2. Issue the instructions whose inputs are ready.
        unsigned issued = 0;
        std::array<unsigned, 3> busy{}; // instructions started this cycle, per kind of unit
        for (std::size_t i = committed; i < dispatched && issued < width; ++i) {
            auto& row = result.rows[i];
            if (row.issue != 0) {
                continue;
            }
            bool ready = row.dispatch < cycle;
            std::string why;
            for (std::size_t j = i; ready && j-- > 0;) {
                const auto& earlier = result.rows[j];
                const bool raw =
                    earlier.op.dest > 0 && std::find(row.op.sources.begin(), row.op.sources.end(),
                                                     earlier.op.dest) != row.op.sources.end();
                if (raw) {
                    // True dependency: wait for the newest earlier writer of each source.
                    bool newest = true;
                    for (std::size_t k = j + 1; k < i; ++k) {
                        if (result.rows[k].op.dest == earlier.op.dest) {
                            newest = false;
                        }
                    }
                    if (newest && (earlier.issue == 0 || earlier.complete > cycle)) {
                        ready = false;
                        why = "needs " + regName(earlier.op.dest) + " from \"" + earlier.op.text +
                              "\"";
                    }
                }
                if (ready && !config.renaming && row.op.dest > 0) {
                    const bool waw = earlier.op.dest == row.op.dest &&
                                     (earlier.issue == 0 || earlier.complete > cycle);
                    const bool war = earlier.issue == 0 &&
                                     std::find(earlier.op.sources.begin(), earlier.op.sources.end(),
                                               row.op.dest) != earlier.op.sources.end();
                    if (waw || war) {
                        ready = false;
                        why = std::string(waw ? "write-after-write" : "write-after-read") + " on " +
                              regName(row.op.dest) +
                              " (a false dependency that renaming would remove)";
                    }
                }
            }
            if (ready && config.unitsPerKind != 0 &&
                busy.at(unitIndex(row.op.kind)) >= config.unitsPerKind) {
                ready = false;
                why = "needs a free " + std::string(unitName(row.op.kind)) + " unit";
            }
            if (!ready) {
                if (row.waitedFor.empty() && !why.empty()) {
                    row.waitedFor = why;
                }
                if (!config.outOfOrder) {
                    break; // in-order: nobody may overtake a waiting instruction
                }
                continue;
            }
            row.issue = cycle;
            row.complete = cycle + static_cast<int>(latencyOf(row.op, config));
            ++busy.at(unitIndex(row.op.kind));
            ++issued;
        }
        // 3. Dispatch new instructions into the reorder buffer while there is room.
        for (unsigned k = 0; k < width && dispatched < n && dispatched - committed < robSize; ++k) {
            result.rows[dispatched].dispatch = cycle;
            ++dispatched;
        }
    }
    result.totalCycles = committed == n && n > 0 ? result.rows.back().commit : 0;
    return result;
}

} // namespace cpulab::microarch
