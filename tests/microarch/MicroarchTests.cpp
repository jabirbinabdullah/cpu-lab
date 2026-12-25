// SPDX-License-Identifier: GPL-2.0-only
// Acceptance checks 10 to 13 and the behaviour of the "Inside the CPU" teaching model.
#include "cpulab/core/microarch/BranchPredictor.hpp"
#include "cpulab/core/microarch/Cache.hpp"
#include "cpulab/core/microarch/OutOfOrder.hpp"
#include "cpulab/core/microarch/Pipeline.hpp"

#include <gtest/gtest.h>

namespace cpulab::microarch {
namespace {

std::vector<MicroOp> trace(std::string_view source) {
    auto t = traceTeachingProgram(source);
    EXPECT_TRUE(t.ok()) << (t.ok() ? "" : t.error());
    return t.ok() ? *t : std::vector<MicroOp>{};
}

constexpr std::string_view kLoadUse = "lw r1, 0(r2)\nadd r3, r1, r4\n";

// Check 10: a load followed by an instruction that uses it costs exactly 1 stall with forwarding.
TEST(Acceptance, Check10_LoadUseWithForwardingIsOneStall) {
    const auto result = simulatePipeline(trace(kLoadUse), {.forwarding = true});
    ASSERT_EQ(result.rows.size(), 2U);
    EXPECT_EQ(result.rows[1].stallCycles, 1);
    EXPECT_EQ(result.dataStallCycles, 1);
    EXPECT_EQ(result.rows[1].cycle[2], 5); // EX in cycle 5, right after the load's MEM in 4
    EXPECT_NE(result.rows[1].reason.find("load-use"), std::string::npos);
    EXPECT_EQ(result.rows[1].forwards, std::vector<std::string>{"r1 from MEM/WB"});
}

TEST(Pipeline, WithoutForwardingDependentInstructionsWaitTwoCycles) {
    const auto alu =
        simulatePipeline(trace("add r1, r2, r3\nsub r4, r1, r5\n"), {.forwarding = false});
    EXPECT_EQ(alu.rows[1].stallCycles, 2);
    const auto withFwd = simulatePipeline(trace("add r1, r2, r3\nsub r4, r1, r5\n"), {});
    EXPECT_EQ(withFwd.rows[1].stallCycles, 0);
    EXPECT_EQ(withFwd.rows[1].forwards, std::vector<std::string>{"r1 from EX/MEM"});
    EXPECT_EQ(simulatePipeline(trace(kLoadUse), {.forwarding = false}).rows[1].stallCycles, 2);
}

TEST(Pipeline, IndependentInstructionsFlowOnePerCycle) {
    const auto r = simulatePipeline(trace("add r1, r2, r3\nadd r4, r5, r6\nadd r7, r8, r9\n"), {});
    EXPECT_EQ(r.totalCycles, 7); // 3 instructions + 4 cycles to fill the pipeline
    EXPECT_DOUBLE_EQ(r.cpi(), 1.0);
    EXPECT_EQ(r.rows[2].cycle, (std::array<int, 5>{3, 4, 5, 6, 7}));
}

TEST(Pipeline, TakenBranchFlushesTwoInstructionsWhenPredictedNotTaken) {
    const auto t = trace("beq r0, r0, target\naddi r1, r1, 1\ntarget: addi r2, r2, 1\n");
    ASSERT_EQ(t.size(), 2U); // the skipped addi never runs
    const auto r = simulatePipeline(t, {});
    EXPECT_TRUE(r.rows[1].flushedBefore);
    EXPECT_EQ(r.flushCycles, 2);
    EXPECT_EQ(r.rows[1].cycle[0], 4); // fetched after the branch resolves in EX (cycle 3)
}

constexpr std::string_view kLoop10 = "      addi r1, r0, 10\n"
                                     "loop: addi r2, r2, 1\n"
                                     "      addi r1, r1, -1\n"
                                     "      bne r1, r0, loop\n";

// Check 11: a 10-iteration loop with a 2-bit predictor mispredicts at most 2 times.
TEST(Acceptance, Check11_TwoBitPredictorOnLoop) {
    const auto predictions = predictTrace(trace(kLoop10), {.kind = PredictorKind::TwoBit});
    ASSERT_EQ(predictions.size(), 10U);
    const auto wrong = std::count_if(predictions.begin(), predictions.end(),
                                     [](const Prediction& p) { return !p.correct(); });
    EXPECT_LE(wrong, 2);
    EXPECT_EQ(wrong, 2); // the first guess (weakly not taken) and the loop exit
    EXPECT_EQ(stateName(PredictorKind::TwoBit, predictions[0].stateBefore), "weakly not taken");
}

TEST(BranchPredictor, CompareSimplePredictorsOnTheSameLoop) {
    auto wrong = [](PredictorKind kind) {
        const auto p = predictTrace(trace(kLoop10), {.kind = kind});
        return std::count_if(p.begin(), p.end(), [](const Prediction& x) { return !x.correct(); });
    };
    EXPECT_EQ(wrong(PredictorKind::AlwaysNotTaken), 9);
    EXPECT_EQ(wrong(PredictorKind::AlwaysTaken), 1);
    EXPECT_EQ(wrong(PredictorKind::OneBit), 2);
}

TEST(BranchPredictor, GshareLearnsAnAlternatingPattern) {
    // A branch that goes taken, not taken, taken, ... defeats a 2-bit counter but not gshare.
    std::vector<MicroOp> t;
    for (int i = 0; i < 64; ++i) {
        t.push_back(MicroOp{"bne", OpKind::Branch, -1, {}, 0x40, i % 2 == 0, 0});
    }
    auto lateWrong = [&](PredictorKind kind) {
        const auto p = predictTrace(t, {.kind = kind, .tableBits = 6, .historyBits = 4});
        return std::count_if(p.begin() + 32, p.end(),
                             [](const Prediction& x) { return !x.correct(); });
    };
    EXPECT_EQ(lateWrong(PredictorKind::Gshare), 0);
    EXPECT_GE(lateWrong(PredictorKind::TwoBit), 16);
}

TEST(Pipeline, BetterPredictionMeansFewerFlushCycles) {
    const auto t = trace(kLoop10);
    const auto naive = simulatePipeline(t, {});
    const auto mask = mispredictionMask(t, {.kind = PredictorKind::TwoBit});
    const auto predicted = simulatePipeline(t, {}, &mask);
    EXPECT_EQ(naive.flushCycles, 9 * 2);
    EXPECT_EQ(predicted.flushCycles,
              1 * 2); // only the loop exit flushes (the first guess falls through)
    EXPECT_LT(predicted.totalCycles, naive.totalCycles);
}

// Check 12: 64 sequential bytes, 16-byte lines, cold cache: 4 misses and 60 hits.
TEST(Acceptance, Check12_SequentialBytesHitAfterFirstOfEachLine) {
    auto cache = Cache::create({.sizeBytes = 256, .lineBytes = 16, .ways = 1});
    ASSERT_TRUE(cache.ok()) << cache.error();
    Cache c = *cache;
    for (Address a = 0x1000; a < 0x1040; ++a) {
        c.access(a);
    }
    EXPECT_EQ(c.stats().misses, 4U);
    EXPECT_EQ(c.stats().hits, 60U);
}

TEST(Cache, AddressSplitsIntoTagIndexOffset) {
    Cache c = *Cache::create({.sizeBytes = 256, .lineBytes = 16, .ways = 1}); // 16 sets
    EXPECT_EQ(c.offsetBits(), 4U);
    EXPECT_EQ(c.indexBits(), 4U);
    const auto s = c.split(0x1234);
    EXPECT_EQ(s.offset, 0x4U);
    EXPECT_EQ(s.index, 0x3U);
    EXPECT_EQ(s.tag, 0x12U);
}

TEST(Cache, DirectMappedConflictVersusTwoWay) {
    // Two addresses that map to the same set keep evicting each other when direct-mapped.
    auto run = [](std::size_t ways) {
        Cache c = *Cache::create({.sizeBytes = 256, .lineBytes = 16, .ways = ways});
        for (int i = 0; i < 8; ++i) {
            c.access(0x0000);
            c.access(0x0100);
        }
        return c.stats();
    };
    EXPECT_EQ(run(1).hits, 0U);
    EXPECT_EQ(run(2).hits, 14U);
}

TEST(Cache, LruAndFifoChooseDifferentVictims) {
    auto victim = [](Replacement policy) {
        Cache c =
            *Cache::create({.sizeBytes = 32, .lineBytes = 16, .ways = 2, .replacement = policy});
        c.access(0x00);                   // A
        c.access(0x10);                   // B
        c.access(0x00);                   // A used again
        return c.access(0x20).evictedTag; // C must evict someone
    };
    EXPECT_EQ(victim(Replacement::Lru), 1U);  // B was least recently used
    EXPECT_EQ(victim(Replacement::Fifo), 0U); // A was loaded first
}

TEST(Cache, WriteBackVersusWriteThrough) {
    Cache wb = *Cache::create({.sizeBytes = 16, .lineBytes = 16, .ways = 1});
    wb.access(0x00, true);
    const auto evict = wb.access(0x10);
    EXPECT_TRUE(evict.writeBack);
    EXPECT_EQ(wb.stats().writeBacks, 1U);

    Cache wt = *Cache::create({.sizeBytes = 16,
                               .lineBytes = 16,
                               .ways = 1,
                               .writePolicy = WritePolicy::WriteThroughNoAllocate});
    const auto miss = wt.access(0x00, true);
    EXPECT_TRUE(miss.memoryWrite);
    EXPECT_FALSE(wt.lines()[0][0].valid); // no-write-allocate
    EXPECT_FALSE(wt.access(0x10).writeBack);
}

TEST(Cache, RejectsImpossibleConfigurations) {
    EXPECT_FALSE(Cache::create({.sizeBytes = 100}).ok());
    EXPECT_FALSE(Cache::create({.sizeBytes = 256, .lineBytes = 16, .ways = 3}).ok());
    EXPECT_FALSE(Cache::create({.sizeBytes = 256, .lineBytes = 16, .ways = 32}).ok());
}

constexpr std::string_view kOooProgram = "lw r1, 0(r9)\n"    // slow load
                                         "add r2, r1, r1\n"  // needs the load
                                         "mul r3, r4, r5\n"  // independent
                                         "add r6, r4, r5\n"  // independent
                                         "sub r7, r6, r4\n"; // needs r6

// Check 13: out-of-order takes fewer cycles than in-order and still commits in program order.
TEST(Acceptance, Check13_OutOfOrderIsFasterAndCommitsInOrder) {
    const auto t = trace(kOooProgram);
    const auto inOrder = simulateOutOfOrder(t, {.outOfOrder = false});
    const auto ooo = simulateOutOfOrder(t, {.outOfOrder = true});
    ASSERT_GT(inOrder.totalCycles, 0);
    ASSERT_GT(ooo.totalCycles, 0);
    EXPECT_LT(ooo.totalCycles, inOrder.totalCycles);
    for (std::size_t i = 1; i < ooo.rows.size(); ++i) {
        EXPECT_GT(ooo.rows[i].commit, ooo.rows[i - 1].commit - 1)
            << "commit must keep program order";
        EXPECT_GE(ooo.rows[i].commit, ooo.rows[i - 1].commit);
    }
    // The independent multiply started before the add that waits for the load.
    EXPECT_LT(ooo.rows[2].issue, ooo.rows[1].issue);
    EXPECT_NE(ooo.rows[1].waitedFor.find("r1"), std::string::npos);
    EXPECT_EQ(ooo.rows[0].renamed, "r1 -> p32");
}

TEST(OutOfOrder, RenamingRemovesFalseDependencies) {
    // r2 is reused as a destination: only a write-after-write problem, no real data flow.
    const auto t = trace("lw r1, 0(r9)\nadd r2, r1, r1\naddi r2, r0, 7\n");
    const auto renamed = simulateOutOfOrder(t, {.renaming = true});
    const auto plain = simulateOutOfOrder(t, {.renaming = false});
    EXPECT_LT(renamed.rows[2].issue, plain.rows[2].issue);
    EXPECT_NE(plain.rows[2].waitedFor.find("false dependency"), std::string::npos);
}

TEST(OutOfOrder, SmallReorderBufferLimitsHowFarAheadItCanLook) {
    std::string src = "lw r1, 0(r9)\nadd r2, r1, r1\n";
    for (int i = 0; i < 6; ++i) {
        src += "addi r" + std::to_string(10 + i) + ", r0, 1\n";
    }
    const auto t = trace(src);
    const auto big = simulateOutOfOrder(t, {.robSize = 16});
    const auto tiny = simulateOutOfOrder(t, {.robSize = 2});
    EXPECT_LT(big.totalCycles, tiny.totalCycles);
}

// F-UA4: with one unit of each kind, two independent multiplies cannot start together.
TEST(OutOfOrder, ExecutionUnitsLimitWhatStartsTogether) {
    const auto t = trace("mul r1, r2, r3\nmul r4, r5, r6\naddi r7, r0, 1\n");
    const auto plenty = simulateOutOfOrder(t, {.width = 4});
    const auto one = simulateOutOfOrder(t, {.width = 4, .unitsPerKind = 1});
    EXPECT_EQ(plenty.rows[0].issue, plenty.rows[1].issue);
    EXPECT_EQ(one.rows[1].issue, one.rows[0].issue + 1);
    EXPECT_NE(one.rows[1].waitedFor.find("free multiply unit"), std::string::npos);
    // The add uses an ALU, so the busy multiply unit does not hold it back.
    EXPECT_EQ(one.rows[2].issue, one.rows[0].issue);
    EXPECT_LT(plenty.totalCycles, one.totalCycles);
    EXPECT_EQ(unitName(OpKind::Load), "memory");
}

TEST(OutOfOrder, WiderIssueIsFasterOnIndependentWork) {
    std::string src;
    for (int i = 0; i < 8; ++i) {
        src += "addi r" + std::to_string(10 + i) + ", r0, 1\n";
    }
    const auto t = trace(src);
    const auto narrow = simulateOutOfOrder(t, {.width = 1});
    const auto wide = simulateOutOfOrder(t, {.width = 4, .robSize = 32});
    EXPECT_LT(wide.totalCycles, narrow.totalCycles);
    EXPECT_GE(wide.ipc(), 2 * narrow.ipc());
}

// F-UA6: a branch target buffer knows a taken branch's target after the first time.
TEST(BranchPredictor, TargetBufferRemembersWhereBranchesGo) {
    const auto t = trace(kLoop10);
    auto lost = [&](TargetBuffer target) {
        int sum = 0;
        for (const auto& p :
             predictTrace(t, {.kind = PredictorKind::AlwaysTaken, .target = target})) {
            sum += p.cyclesLost(2);
        }
        return sum;
    };
    // Always taken: 9 right "taken" guesses and 1 wrong guess at the loop exit (2 cycles).
    EXPECT_EQ(lost(TargetBuffer::Perfect), 2);
    EXPECT_EQ(lost(TargetBuffer::Buffer), 3); // only the first taken branch misses the buffer
    EXPECT_EQ(lost(TargetBuffer::None), 11);  // every right "taken" guess waits for decode
    const auto p =
        predictTrace(t, {.kind = PredictorKind::AlwaysTaken, .target = TargetBuffer::Buffer});
    EXPECT_FALSE(p[0].targetKnown);
    EXPECT_TRUE(p[1].targetKnown);
}

TEST(TeachingProgram, ReportsMistakesWithLineNumbers) {
    auto bad = traceTeachingProgram("addi r1, r0, 1\nfoo r1\n");
    ASSERT_FALSE(bad.ok());
    EXPECT_NE(bad.error().find("Line 2"), std::string::npos);
    auto endless = traceTeachingProgram("top: j top\n", 100);
    ASSERT_FALSE(endless.ok());
    EXPECT_NE(endless.error().find("loop"), std::string::npos);
    auto memory = traceTeachingProgram("addi r1, r0, 42\nsw r1, 8(r0)\nlw r2, 8(r0)\n");
    ASSERT_TRUE(memory.ok());
    EXPECT_EQ((*memory)[2].memoryAddress, 8U);
}

TEST(TeachingProgram, RegistersWrapAroundLikeRealSixtyFourBitRegisters) {
    // Found by fuzzing: 2^32 * 2^32 used to overflow a signed number.
    // A 64-bit register keeps only the low 64 bits, so the result is 0.
    auto t = traceTeachingProgram("addi r1, r0, 4294967296\n"
                                  "mul r2, r1, r1\n"
                                  "beq r2, r0, done\n"
                                  "addi r3, r0, 1\n"
                                  "done: addi r4, r0, 9223372036854775807\n"
                                  "addi r4, r4, 1\n"
                                  "sub r5, r4, r1\n"
                                  "sw r1, -9223372036854775808(r4)\n");
    ASSERT_TRUE(t.ok()) << t.error();
    ASSERT_GE(t->size(), 3U);
    EXPECT_TRUE((*t)[2].taken);
    EXPECT_EQ(t->back().memoryAddress, 0U);
}

} // namespace
} // namespace cpulab::microarch
