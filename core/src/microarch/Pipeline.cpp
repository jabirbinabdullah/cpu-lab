// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/microarch/Pipeline.hpp"

#include <algorithm>

namespace cpulab::microarch {

namespace {
constexpr auto IF = static_cast<std::size_t>(Stage::Fetch);
constexpr auto ID = static_cast<std::size_t>(Stage::Decode);
constexpr auto EX = static_cast<std::size_t>(Stage::Execute);
constexpr auto MEM = static_cast<std::size_t>(Stage::Memory);
constexpr auto WB = static_cast<std::size_t>(Stage::WriteBack);

std::string regName(int r) {
    return "r" + std::to_string(r);
}
} // namespace

PipelineResult simulatePipeline(const std::vector<MicroOp>& trace, const PipelineConfig& config,
                                const std::vector<bool>* mispredicted) {
    PipelineResult result;
    result.rows.reserve(trace.size());
    for (std::size_t i = 0; i < trace.size(); ++i) {
        PipelineRow row;
        row.op = trace[i];
        const PipelineRow* prev = i == 0 ? nullptr : &result.rows[i - 1];

        // Fetch: after the previous instruction moved on to decode, and after a wrongly
        // guessed branch has been resolved in execute.
        int fetch = prev == nullptr ? 1 : prev->cycle[ID];
        if (prev != nullptr && prev->op.kind == OpKind::Branch) {
            const bool wrong = mispredicted != nullptr
                                   ? (i - 1 < mispredicted->size() && (*mispredicted)[i - 1])
                                   : prev->op.taken;
            if (wrong) {
                const int redirect = prev->cycle[EX] + 1;
                if (redirect > fetch) {
                    row.flushedBefore = true;
                    result.flushCycles += redirect - fetch;
                    fetch = redirect;
                }
            }
        }
        row.cycle[IF] = fetch;

        int decode = std::max(fetch + 1, prev == nullptr ? 0 : prev->cycle[EX]);
        int execute = 0;
        std::string reason;
        int dataReadyExecute = 0;
        for (const int src : row.op.sources) {
            if (src == 0) {
                continue; // r0 is always zero, nobody writes it
            }
            const PipelineRow* producer = nullptr;
            for (std::size_t j = i; j-- > 0;) {
                if (result.rows[j].op.dest == src) {
                    producer = &result.rows[j];
                    break;
                }
            }
            if (producer == nullptr) {
                continue;
            }
            if (!config.forwarding) {
                // Without forwarding the value is read from the register file in decode,
                // which works in the same cycle the producer writes it back.
                if (producer->cycle[WB] > decode) {
                    decode = producer->cycle[WB];
                    reason = "waits for " + regName(src) + " from \"" + producer->op.text +
                             "\" to be written back";
                }
            } else {
                const bool fromLoad = producer->op.kind == OpKind::Load;
                const int ready = fromLoad ? producer->cycle[MEM] + 1 : producer->cycle[EX] + 1;
                if (producer->cycle[WB] > decode) {
                    row.forwards.push_back(regName(src) +
                                           (fromLoad ? " from MEM/WB" : " from EX/MEM"));
                }
                if (ready > dataReadyExecute) {
                    dataReadyExecute = ready;
                    if (fromLoad) {
                        reason = "waits for " + regName(src) + " from the load \"" +
                                 producer->op.text + "\" (load-use hazard)";
                    } else {
                        reason =
                            "waits for " + regName(src) + " from \"" + producer->op.text + "\"";
                    }
                }
            }
        }
        row.cycle[ID] = decode;
        execute = std::max({decode + 1, prev == nullptr ? 0 : prev->cycle[MEM], dataReadyExecute});
        row.cycle[EX] = execute;
        row.cycle[MEM] = std::max(execute + 1, prev == nullptr ? 0 : prev->cycle[WB]);
        row.cycle[WB] = std::max(row.cycle[MEM] + 1, prev == nullptr ? 0 : prev->cycle[WB] + 1);

        const int expectedFinish = prev == nullptr ? 5 : prev->cycle[WB] + 1;
        const int extra = row.cycle[WB] - expectedFinish;
        const int flush =
            row.flushedBefore ? row.cycle[IF] - (prev != nullptr ? prev->cycle[ID] : 1) : 0;
        row.stallCycles = std::max(0, extra);
        if (row.stallCycles > 0) {
            const int dataPart = std::max(0, row.stallCycles - flush);
            result.dataStallCycles += dataPart;
            if (row.flushedBefore && dataPart == 0) {
                row.reason = "the branch before it was guessed wrongly, so the wrong-path "
                             "instructions were thrown away";
            } else {
                row.reason = reason;
            }
        }
        result.rows.push_back(std::move(row));
    }
    result.totalCycles = result.rows.empty() ? 0 : result.rows.back().cycle[WB];
    return result;
}

} // namespace cpulab::microarch
