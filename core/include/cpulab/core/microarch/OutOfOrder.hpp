// SPDX-License-Identifier: GPL-2.0-only
// Out-of-order execution: register renaming, a reservation station pool and a reorder
// buffer that commits in program order (F-UA12, F-UA13). A teaching model, not a real core.
#pragma once

#include "cpulab/core/microarch/MicroOp.hpp"

namespace cpulab::microarch {

struct OutOfOrderConfig {
    bool outOfOrder = true; ///< false = issue strictly in program order
    bool renaming = true;   ///< false = false dependencies (WAR, WAW) also make instructions wait
    unsigned width = 2;     ///< instructions dispatched, issued and committed per cycle
    unsigned robSize = 8;   ///< reorder buffer entries
    /// Execution units of each kind (ALU, multiply, memory) that can start an instruction in the
    /// same cycle (F-UA4). 0 = as many as needed, so only `width` limits it.
    unsigned unitsPerKind = 0;
    unsigned aluLatency = 1;
    unsigned mulLatency = 3;
    unsigned loadLatency = 3;
};

/// The kind of execution unit an instruction needs: "ALU", "multiply" or "memory".
[[nodiscard]] std::string_view unitName(OpKind kind) noexcept;

struct OutOfOrderRow {
    MicroOp op;
    int dispatch = 0;      ///< entered the reorder buffer and a reservation station
    int issue = 0;         ///< started executing (all inputs ready)
    int complete = 0;      ///< result ready
    int commit = 0;        ///< retired, always in program order
    std::string renamed;   ///< e.g. "r1 -> p33"
    std::string waitedFor; ///< plain-language reason it did not issue right away
};

struct OutOfOrderResult {
    std::vector<OutOfOrderRow> rows;
    int totalCycles = 0;
    [[nodiscard]] double ipc() const {
        return totalCycles == 0
                   ? 0.0
                   : static_cast<double>(rows.size()) / static_cast<double>(totalCycles);
    }
};

[[nodiscard]] OutOfOrderResult simulateOutOfOrder(const std::vector<MicroOp>& trace,
                                                  const OutOfOrderConfig& config);

} // namespace cpulab::microarch
