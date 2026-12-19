// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/Assembler.hpp"
#include "cpulab/core/Machine.hpp"

#include <gtest/gtest.h>

namespace cpulab {
namespace {

std::unique_ptr<Machine> loaded(Mode mode, std::string_view source, AssembleOptions opt = {},
                                MachineOptions machineOptions = {}) {
    Assembler as(mode, opt);
    const Address base = mode == Mode::X86_16 ? 0x100 : MemoryLayout::kFlatCode;
    auto code = as.assemble(source, base);
    EXPECT_TRUE(code.ok()) << (code.ok() ? "" : code.error());
    auto m = Machine::create(mode, machineOptions);
    EXPECT_TRUE(m.ok());
    auto machine = std::move(m).value();
    EXPECT_TRUE(machine->loadProgram(code.ok() ? *code : Bytes{}));
    return machine;
}

TEST(Machine, DosHelloWorldPrintsAndExits) {
    // The classic DEBUG lab program: print a $-terminated string, then end with INT 20h.
    auto m = loaded(Mode::X86_16, "mov dx, 0x10b; mov ah, 9; int 0x21; int 0x20; nop; nop; nop");
    const char text[] = "Hello$";
    ASSERT_TRUE(m->writeMemory(MemoryLayout::linear(MemoryLayout::kDosSegment, 0x10B),
                               {reinterpret_cast<const std::uint8_t*>(text), 6}));
    const auto result = m->run();
    EXPECT_EQ(result.reason, StopReason::Exited) << result.message;
    EXPECT_EQ(m->takeConsoleOutput(), "Hello");
    EXPECT_TRUE(m->exited());
    EXPECT_FALSE(m->step().ok());
}

TEST(Machine, DosRetToPspEndsProgram) {
    auto m = loaded(Mode::X86_16, "mov dl, 0x41; mov ah, 2; int 0x21; ret");
    const auto result = m->run();
    EXPECT_EQ(result.reason, StopReason::Exited) << result.message;
    EXPECT_EQ(m->takeConsoleOutput(), "A");
}

TEST(Machine, InitialRegistersMatchDebugCom) {
    auto m = loaded(Mode::X86_16, "nop");
    const auto regs = m->registers();
    EXPECT_EQ(regs.value("SP"), 0xFFFEU);
    EXPECT_EQ(regs.value("IP"), 0x0100U);
    EXPECT_EQ(regs.value("CX"), 1U); // program size, as DEBUG does
    EXPECT_EQ(regs.debugFlagLine(), "NV UP EI PL NZ NA PO NC");
}

TEST(Machine, StepRecordsChangesAndUndoRestoresThem) {
    auto m = loaded(Mode::X86_16, "mov ax, 0x1234; push ax; mov ax, 0", {});
    ASSERT_TRUE(m->step().ok());
    auto push = m->step();
    ASSERT_TRUE(push.ok());
    ASSERT_EQ(push->memory.size(), 1U);
    EXPECT_EQ(push->memory[0].after, (Bytes{0x34, 0x12}));
    ASSERT_TRUE(m->step().ok());
    EXPECT_EQ(m->registers().value("AX"), 0U);
    EXPECT_EQ(m->historySize(), 3U);

    ASSERT_TRUE(m->undo());
    EXPECT_EQ(m->registers().value("AX"), 0x1234U);
    ASSERT_TRUE(m->undo());
    EXPECT_EQ(m->registers().value("SP"), 0xFFFEU);
    const auto stack = m->readMemory(MemoryLayout::linear(MemoryLayout::kDosSegment, 0xFFFC), 2);
    ASSERT_TRUE(stack.ok());
    EXPECT_EQ(*stack, (Bytes{0, 0}));
    ASSERT_TRUE(m->undo());
    EXPECT_EQ(m->registers().value("IP"), 0x100U);
    EXPECT_FALSE(m->undo());
}

TEST(Machine, BreakpointStopsBeforeInstruction) {
    auto m = loaded(Mode::X86_32, "inc eax; inc eax; inc eax; inc eax");
    m->addBreakpoint(MemoryLayout::kFlatCode + 2);
    auto result = m->run(100);
    EXPECT_EQ(result.reason, StopReason::Breakpoint);
    EXPECT_EQ(result.executed, 2U);
    EXPECT_EQ(m->pc(), MemoryLayout::kFlatCode + 2);
    // Running again from the breakpoint moves past it.
    result = m->run(2);
    EXPECT_EQ(result.reason, StopReason::Limit);
    EXPECT_EQ(m->registers().value("EAX"), 4U);
}

TEST(Machine, RunLimitStopsEndlessLoop) {
    auto m = loaded(Mode::X86_64, "spin: jmp spin");
    const auto result = m->run(5000);
    EXPECT_EQ(result.reason, StopReason::Limit);
    EXPECT_EQ(result.executed, 5000U);
}

TEST(Machine, FaultIsReportedNotCrashed) {
    auto m = loaded(Mode::X86_64, "mov rax, [0x7fff00000000]");
    const auto result = m->run();
    EXPECT_EQ(result.reason, StopReason::Fault);
    EXPECT_FALSE(result.message.empty());
}

TEST(Machine, X64LinuxWriteAndExit) {
    auto m =
        loaded(Mode::X86_64, "mov eax, 1; mov edi, 1; lea rsi, [rip + msg]; mov edx, 2;"
                             "syscall; mov eax, 60; mov edi, 7; syscall; msg: .byte 0x4f, 0x4b");
    const auto result = m->run();
    EXPECT_EQ(result.reason, StopReason::Exited) << result.message;
    EXPECT_EQ(m->takeConsoleOutput(), "OK");
    EXPECT_EQ(m->exitCode(), 7);
}

TEST(Machine, X86_32Int80WriteAndExit) {
    auto m = loaded(Mode::X86_32, "mov eax, 4; mov ebx, 1; mov ecx, 0x100020; mov edx, 1;"
                                  "int 0x80; mov eax, 1; xor ebx, ebx; int 0x80");
    const std::uint8_t c = 'Z';
    ASSERT_TRUE(m->writeMemory(0x100020, {&c, 1}));
    EXPECT_EQ(m->run().reason, StopReason::Exited);
    EXPECT_EQ(m->takeConsoleOutput(), "Z");
}

TEST(Machine, Arm32SvcWriteAndExit) {
    auto m = loaded(Mode::Arm32, "mov r0, #1; adr r1, msg; mov r2, #2; mov r7, #4; svc #0;"
                                 "mov r0, #3; mov r7, #1; svc #0; msg: .byte 0x48, 0x69");
    const auto result = m->run();
    EXPECT_EQ(result.reason, StopReason::Exited) << result.message;
    EXPECT_EQ(m->takeConsoleOutput(), "Hi");
    EXPECT_EQ(m->exitCode(), 3);
}

TEST(Machine, ThumbStartsInThumbState) {
    auto m = loaded(Mode::Thumb, "movs r0, #5; adds r0, r0, #1");
    EXPECT_EQ(m->registers().flag("T"), true);
    ASSERT_TRUE(m->step().ok());
    ASSERT_TRUE(m->step().ok());
    EXPECT_EQ(m->registers().value("R0"), 6U);
    EXPECT_EQ(m->pc(), MemoryLayout::kFlatCode + 4); // 16-bit instructions
}

TEST(Machine, Arm64SvcWriteAndExit) {
    auto m = loaded(Mode::Arm64, "mov x0, #1; adr x1, msg; mov x2, #1; mov x8, #64; svc #0;"
                                 "mov x0, #0; mov x8, #93; svc #0; msg: .byte 0x21");
    EXPECT_EQ(m->run().reason, StopReason::Exited);
    EXPECT_EQ(m->takeConsoleOutput(), "!");
}

TEST(Machine, SetRegisterRejectsUnknownAndOversized) {
    auto m = loaded(Mode::X86_16, "nop");
    EXPECT_FALSE(m->setRegister("RAX", 1).ok());
    EXPECT_FALSE(m->setRegister("AX", 0x10000).ok());
    EXPECT_TRUE(m->setRegister("ax", 0xFFFF).ok());
}

// Probe: which modern x86 extensions the sandbox can actually execute (not just decode).
// Phase 7 audit (S3, Q4): a hostile program must not be able to use up the computer's memory.
TEST(MachineLimits, ProgramThatPrintsForeverIsStopped) {
    MachineOptions options;
    options.consoleLimit = 1000;
    auto m =
        loaded(Mode::Arm64,
               "mov x1, #0x100000; mov x2, #300; mov x8, #64; loop: mov x0, #1; svc #0; b loop", {},
               options);
    const auto result = m->run();
    EXPECT_EQ(result.reason, StopReason::Limit);
    EXPECT_NE(result.message.find("printed more than"), std::string::npos) << result.message;
    EXPECT_EQ(m->takeConsoleOutput().size(), 1000U);
    // The limit counts again from zero once the output has been shown.
    EXPECT_EQ(m->run().reason, StopReason::Limit);
}

TEST(MachineLimits, DosPrintLoopIsStoppedToo) {
    MachineOptions options;
    options.consoleLimit = 100;
    auto m =
        loaded(Mode::X86_16, "again: mov dl, 0x41; mov ah, 2; int 0x21; jmp again", {}, options);
    EXPECT_EQ(m->run().reason, StopReason::Limit);
    EXPECT_EQ(m->takeConsoleOutput(), std::string(100, 'A'));
}

TEST(MachineLimits, RunThatChangesTooMuchMemoryCannotBeUndone) {
    MachineOptions options;
    options.recordByteLimit = 10'000;
    auto m =
        loaded(Mode::X86_64, "nop; mov rdi, 0x200000; mov rcx, 5000; rep stosb; nop", {}, options);
    ASSERT_TRUE(m->step().ok()); // the nop: one small step that can be undone
    EXPECT_EQ(m->historySize(), 1U);
    const auto result = m->run();
    EXPECT_NE(result.message.find("too much memory"), std::string::npos) << result.message;
    EXPECT_EQ(m->historySize(), 0U);
    EXPECT_FALSE(m->undo());
    // The memory itself was still written.
    const auto bytes = m->readMemory(0x200000 + 4999, 1);
    ASSERT_TRUE(bytes.ok());
    EXPECT_EQ((*bytes)[0], 0);
}

TEST(MachineLimits, HistoryDropsOldestStepsWhenItGrowsTooBig) {
    MachineOptions options;
    options.historyByteLimit = 4'000;
    auto m = loaded(Mode::X86_16, "again: mov [0x200], ax; inc ax; jmp again", {}, options);
    for (int i = 0; i < 300; ++i) {
        ASSERT_TRUE(m->step().ok());
    }
    EXPECT_GT(m->historySize(), 1U);
    EXPECT_LT(m->historySize(), 300U);
    while (m->undo()) {
    }
    EXPECT_EQ(m->historySize(), 0U);
}

// F-HIST and check 9: code changed after it has run must run in its new form.
TEST(Machine, CodeWrittenAfterItRanRunsInItsNewForm) {
    auto m = loaded(Mode::X86_16, "mov ax, 0x1234");
    ASSERT_TRUE(m->step().ok());
    const Address start = MemoryLayout::linear(MemoryLayout::kDosSegment, 0x100);
    ASSERT_TRUE(m->writeMemory(start, Bytes{0xB8, 0x01, 0x00})); // mov ax, 1
    ASSERT_TRUE(m->setPc(start));
    ASSERT_TRUE(m->step().ok());
    EXPECT_EQ(m->registers().value("AX"), 1U);
}

TEST(Machine, Arm64CodeWrittenAfterItRanRunsInItsNewForm) {
    auto m = loaded(Mode::Arm64, "mov x0, #5");
    ASSERT_TRUE(m->step().ok());
    Assembler as(Mode::Arm64);
    const auto code = as.assemble("mov x0, #7", MemoryLayout::kFlatCode);
    ASSERT_TRUE(code.ok()) << code.error();
    ASSERT_TRUE(m->writeMemory(MemoryLayout::kFlatCode, *code));
    ASSERT_TRUE(m->setPc(MemoryLayout::kFlatCode));
    ASSERT_TRUE(m->step().ok());
    EXPECT_EQ(m->registers().value("X0"), 7U);
}

TEST(Machine, UndoRestoresCodeThatTheProgramChanged) {
    // The program changes its own "mov ax, 1" into "mov ax, 2" and jumps back to it.
    auto m = loaded(Mode::X86_16, "mov ax, 1; mov byte ptr [0x101], 2; jmp 0x100");
    for (int i = 0; i < 4; ++i) {
        ASSERT_TRUE(m->step().ok());
    }
    ASSERT_EQ(m->registers().value("AX"), 2U);
    while (m->undo()) {
    }
    ASSERT_TRUE(m->step().ok());
    EXPECT_EQ(m->registers().value("AX"), 1U);
}

// M6: stepping a store to a variable that sits close to the code must run it.
void expectStepStores(Mode mode, std::string_view store, Address at) {
    auto m = loaded(mode, store);
    if (mode == Mode::Arm64) {
        ASSERT_TRUE(m->setRegister("X0", 7));
        ASSERT_TRUE(m->setRegister("X1", at));
    } else if (mode == Mode::Arm32 || mode == Mode::Thumb) {
        ASSERT_TRUE(m->setRegister("R0", 7));
        ASSERT_TRUE(m->setRegister("R1", at));
    }
    const Address start = m->pc();
    const auto step = m->step();
    ASSERT_TRUE(step.ok()) << step.error();
    EXPECT_NE(m->pc(), start);
    EXPECT_EQ(step->instructions, 1U);
    EXPECT_EQ(step->memory.size(), 1U); // recorded once, even if the engine started it twice
    const auto written = m->readMemory(at, 1);
    ASSERT_TRUE(written.ok());
    EXPECT_EQ((*written)[0], 7U);
}

TEST(Machine, StepStoresCloseToTheCodeX8616) {
    expectStepStores(Mode::X86_16, "mov byte ptr [0x200], 7",
                     MemoryLayout::linear(MemoryLayout::kDosSegment, 0x200));
}

TEST(Machine, StepStoresCloseToTheCodeX8632) {
    expectStepStores(Mode::X86_32, "mov byte ptr [0x100200], 7", MemoryLayout::kFlatCode + 0x200);
}

TEST(Machine, StepStoresCloseToTheCodeArm64) {
    expectStepStores(Mode::Arm64, "strb w0, [x1]", MemoryLayout::kFlatCode + 0x200);
}

TEST(Machine, StepStoresCloseToTheCodeX8664) {
    expectStepStores(Mode::X86_64, "mov byte ptr [0x100200], 7", MemoryLayout::kFlatCode + 0x200);
}

TEST(Machine, StepStoresCloseToTheCodeArm32) {
    expectStepStores(Mode::Arm32, "strb r0, [r1]", MemoryLayout::kFlatCode + 0x200);
}

TEST(Machine, StepStoresCloseToTheCodeThumb) {
    expectStepStores(Mode::Thumb, "strb r0, [r1]", MemoryLayout::kFlatCode + 0x200);
}

TEST(Machine, StepStoreCloseToTheCodeCanBeUndone) {
    auto m = loaded(Mode::X86_16, "mov byte ptr [0x200], 7");
    ASSERT_TRUE(m->step().ok());
    ASSERT_TRUE(m->undo());
    EXPECT_EQ(m->registers().value("IP"), 0x100U);
    const auto back = m->readMemory(MemoryLayout::linear(MemoryLayout::kDosSegment, 0x200), 1);
    ASSERT_TRUE(back.ok());
    EXPECT_EQ((*back)[0], 0U);
}

TEST(Machine, RunCountsAStoreCloseToTheCodeOnce) {
    auto m = loaded(Mode::X86_16, "mov ax, 7; mov word ptr [0x200], ax; nop; int 0x20");
    const auto result = m->run();
    EXPECT_EQ(result.reason, StopReason::Exited) << result.message;
    EXPECT_EQ(result.executed, 4U);
}

TEST(Machine, RepeatedStoreCloseToTheCodeRunsLikeOneFarAway) {
    auto near = loaded(Mode::X86_16, "mov cx, 3; mov di, 0x200; mov al, 7; rep stosb; int 0x20");
    auto far = loaded(Mode::X86_16, "mov cx, 3; mov di, 0xa00; mov al, 7; rep stosb; int 0x20");
    const auto a = near->run();
    const auto b = far->run();
    EXPECT_EQ(a.reason, StopReason::Exited) << a.message;
    EXPECT_EQ(a.executed, b.executed);
    const auto written =
        near->readMemory(MemoryLayout::linear(MemoryLayout::kDosSegment, 0x200), 4);
    ASSERT_TRUE(written.ok());
    EXPECT_EQ(*written, (Bytes{7, 7, 7, 0}));
}

TEST(MachineProbe, ModernX86Extensions) {
    struct Probe {
        const char* name;
        const char* code;
    };
    const Probe probes[] = {
        {"SSE2", "paddd xmm0, xmm1"},       {"SSSE3", "pshufb xmm0, xmm1"},
        {"SSE4.1", "pmulld xmm0, xmm1"},    {"SSE4.2", "crc32 eax, ebx"},
        {"POPCNT", "popcnt eax, ebx"},      {"AES-NI", "aesenc xmm0, xmm1"},
        {"AVX", "vaddps ymm0, ymm1, ymm2"}, {"AVX2", "vpaddd ymm0, ymm1, ymm2"},
        {"BMI1", "andn eax, ebx, ecx"},     {"AVX-512", "vaddps zmm0, zmm1, zmm2"},
    };
    for (const auto& p : probes) {
        auto m = loaded(Mode::X86_64, p.code);
        const auto step = m->step();
        std::cout << "[probe] " << p.name << ": "
                  << (step.ok() ? "runs in the sandbox" : "decode only (" + step.error() + ")")
                  << '\n';
    }
    SUCCEED();
}

} // namespace
} // namespace cpulab
