// SPDX-License-Identifier: GPL-2.0-only
// Tests for "explain the current instruction" (requirement F-EXPL, extended in version 1.1):
// plain words for what the instruction does, the address it uses, and why the flags changed.
#include "cpulab/viewmodel/DebuggerViewModel.hpp"
#include "cpulab/viewmodel/Explain.hpp"
#include "cpulab/viewmodel/Text.hpp"

#include <gtest/gtest.h>

namespace cpulab::viewmodel {
namespace {

std::unique_ptr<DebuggerViewModel> load(Mode mode, std::string_view source) {
    auto vm = DebuggerViewModel::create(mode);
    EXPECT_TRUE(vm.ok());
    auto d = std::move(vm).value();
    const auto r = d->loadSource(source);
    EXPECT_TRUE(r.ok) << r.message;
    return d;
}

std::unique_ptr<DebuggerViewModel> stepped(Mode mode, std::string_view source, int steps) {
    auto vm = load(mode, source);
    for (int i = 0; i < steps; ++i) {
        EXPECT_TRUE(vm->step().ok);
    }
    return vm;
}

bool has(const std::string& text, std::string_view part) {
    return text.find(part) != std::string::npos;
}

bool anyHas(const std::vector<std::string>& lines, std::string_view part) {
    for (const auto& line : lines) {
        if (has(line, part)) {
            return true;
        }
    }
    return false;
}

std::string joined(const Explanation& e) {
    std::string out = e.next + "\n" + e.what + "\n";
    for (const auto& line : e.address) {
        out += line + "\n";
    }
    out += e.last + "\n";
    for (const auto& line : e.flags) {
        out += line + "\n";
    }
    return out;
}

// --- operand parsing --------------------------------------------------------------------------

TEST(Explain, SplitOperandsKeepsBracketsTogether) {
    EXPECT_EQ(splitOperands("ax, word ptr [bx + si + 4]"),
              (std::vector<std::string>{"ax", "word ptr [bx + si + 4]"}));
    EXPECT_EQ(splitOperands("x0, [x1, x2, lsl #2]"),
              (std::vector<std::string>{"x0", "[x1, x2, lsl #2]"}));
    EXPECT_EQ(splitOperands("{r4, r5, lr}"), (std::vector<std::string>{"{r4, r5, lr}"}));
    EXPECT_TRUE(splitOperands("").empty());
}

TEST(Explain, X86MemoryOperand) {
    const auto m = memoryOperands(Mode::X86_16, "ax, word ptr es:[bx + si - 4]");
    ASSERT_EQ(m.size(), 1U);
    EXPECT_EQ(m[0].segment, "es");
    EXPECT_EQ(m[0].size, 2U);
    ASSERT_EQ(m[0].terms.size(), 3U);
    EXPECT_EQ(m[0].terms[0].reg, "bx");
    EXPECT_EQ(m[0].terms[1].reg, "si");
    EXPECT_EQ(m[0].terms[2].number, -4);

    const auto s = memoryOperands(Mode::X86_32, "eax, dword ptr [ebx + ecx*4 + 8]");
    ASSERT_EQ(s.size(), 1U);
    ASSERT_EQ(s[0].terms.size(), 3U);
    EXPECT_EQ(s[0].terms[1].reg, "ecx");
    EXPECT_EQ(s[0].terms[1].scale, 4U);
    EXPECT_EQ(s[0].terms[2].number, 8);
}

TEST(Explain, ArmMemoryOperands) {
    const auto pre = memoryOperands(Mode::Arm64, "x2, [sp, #-0x10]!");
    ASSERT_EQ(pre.size(), 1U);
    EXPECT_TRUE(pre[0].writeBack);
    ASSERT_EQ(pre[0].terms.size(), 2U);
    EXPECT_EQ(pre[0].terms[0].reg, "sp");
    EXPECT_EQ(pre[0].terms[1].number, -16);

    const auto post = memoryOperands(Mode::Arm64, "x0, [x1], #8");
    ASSERT_EQ(post.size(), 1U);
    EXPECT_TRUE(post[0].hasPostIndex);
    EXPECT_EQ(post[0].postIndex, 8);
    ASSERT_EQ(post[0].terms.size(), 1U);

    const auto index = memoryOperands(Mode::Arm64, "w0, [x1, x2, lsl #2]");
    ASSERT_EQ(index.size(), 1U);
    ASSERT_EQ(index[0].terms.size(), 2U);
    EXPECT_EQ(index[0].terms[1].reg, "x2");
    EXPECT_EQ(index[0].terms[1].scale, 4U);

    EXPECT_TRUE(memoryOperands(Mode::Arm64, "x0, x1, #8").empty());
}

TEST(Explain, RegisterNamesMapToTheMachineRegisters) {
    RegisterSet x86;
    x86.mode = Mode::X86_32;
    x86.registers = {{"EAX", 0x12345678U, 32}, {"ECX", 0xFFFFFFFFU, 32}};
    EXPECT_EQ(registerValue(Mode::X86_32, x86, "al"), 0x78U);
    EXPECT_EQ(registerValue(Mode::X86_32, x86, "ah"), 0x56U);
    EXPECT_EQ(registerValue(Mode::X86_32, x86, "ax"), 0x5678U);
    EXPECT_EQ(registerValue(Mode::X86_32, x86, "cx"), 0xFFFFU);
    EXPECT_EQ(registerBits(Mode::X86_64, "r8d"), 32U);
    EXPECT_EQ(registerBits(Mode::X86_16, "al"), 8U);

    RegisterSet arm;
    arm.mode = Mode::Arm64;
    arm.registers = {{"X0", 0x1122334455667788U, 64}, {"X29", 7U, 64}};
    EXPECT_EQ(registerValue(Mode::Arm64, arm, "w0"), 0x55667788U);
    EXPECT_EQ(registerValue(Mode::Arm64, arm, "fp"), 7U);
    EXPECT_EQ(registerValue(Mode::Arm64, arm, "xzr"), 0U);
    EXPECT_EQ(registerBits(Mode::Arm64, "w3"), 32U);
}

// --- what the instruction does ----------------------------------------------------------------

TEST(Explain, DescribesCommonInstructions) {
    EXPECT_TRUE(has(describeInstruction(Mode::X86_16, "add", "ax, bx"), "Adds"));
    EXPECT_TRUE(has(describeInstruction(Mode::X86_16, "je", "0x10a"), "ZF"));
    EXPECT_TRUE(has(describeInstruction(Mode::X86_16, "rep stosb", ""), "CX"));
    EXPECT_TRUE(has(describeInstruction(Mode::Arm64, "b.eq", "#0x1010"), "Z is 1"));
    const auto addeq = describeInstruction(Mode::Arm32, "addeq", "r1, r1, #2");
    EXPECT_TRUE(has(addeq, "Adds"));
    EXPECT_TRUE(has(addeq, "runs only if Z is 1"));
    EXPECT_TRUE(has(describeInstruction(Mode::Arm32, "adds", "r0, r0, #1"), "flags"));
    EXPECT_EQ(describeInstruction(Mode::X86_16, "frobnicate", "ax"),
              fill(text("explain.unknown"), {"FROBNICATE"}));
}

TEST(Explain, EveryKeyHasText) {
    // A missing text key shows the key itself, such as "explain.x86.add".
    const char* sources[][2] = {
        {"mov al, 0xFF\nadd al, 1\nint 0x20\n", "x86-16"},
        {"mov bx, 0x200\nmov si, 4\nmov [bx+si+4], ax\nint 0x20\n", "x86-16"},
    };
    for (const auto& s : sources) {
        auto vm = stepped(Mode::X86_16, s[0], 2);
        EXPECT_FALSE(has(joined(vm->explanation()), "explain.")) << s[0];
    }
    const char* mnemonics[] = {"mov", "add", "adc", "sub",  "sbb",  "cmp",   "inc",  "dec", "and",
                               "or",  "xor", "not", "neg",  "shl",  "shr",   "push", "pop", "call",
                               "ret", "jmp", "jne", "jb",   "loop", "movsb", "lea",  "mul", "div",
                               "int", "nop", "hlt", "xchg", "test", "cmpsb"};
    for (const char* m : mnemonics) {
        EXPECT_FALSE(has(describeInstruction(Mode::X86_16, m, "ax, bx"), "explain.")) << m;
    }
    const char* arm[] = {"mov", "add", "sub",  "subs", "cmp",  "ldr", "str", "b",   "bl",
                         "ret", "cbz", "cbnz", "and",  "orr",  "eor", "lsl", "mul", "ldp",
                         "stp", "adr", "csel", "cset", "b.ne", "nop", "svc", "movz"};
    for (const char* m : arm) {
        EXPECT_FALSE(has(describeInstruction(Mode::Arm64, m, "x0, x1, #1"), "explain.")) << m;
    }
}

// --- the address it uses ----------------------------------------------------------------------

TEST(Explain, ShowsTheEffectiveAddressInSixteenBitMode) {
    auto vm = stepped(Mode::X86_16,
                      "mov bx, 0x200\nmov si, 4\nmov ax, 0x1234\nmov [bx+si+4], ax\nint 0x20\n", 3);
    const auto e = vm->explanation();
    EXPECT_TRUE(has(e.next, "[bx + si + 4]"));
    EXPECT_TRUE(anyHas(e.address, "BX (0200) + SI (0004) + 4 = 0208"));
    EXPECT_TRUE(anyHas(e.address, "x 10h + 0208"));
    EXPECT_TRUE(anyHas(e.address, "2 bytes there hold"));
}

TEST(Explain, ShowsArmWriteBack) {
    auto vm = stepped(Mode::Arm64, "mov x1, #5\nsubs x0, x1, #7\nldr x2, [sp, #8]!\n", 2);
    const auto e = vm->explanation();
    EXPECT_TRUE(anyHas(e.address, "SP ("));
    EXPECT_TRUE(anyHas(e.address, fill(text("explain.address.writeBack"), {"SP"})));
}

// --- why the flags changed --------------------------------------------------------------------

TEST(Explain, CarryWhenTheSumIsTooBig) {
    auto vm = stepped(Mode::X86_16, "mov al, 0xFF\nadd al, 1\nint 0x20\n", 2);
    const auto e = vm->explanation();
    EXPECT_TRUE(has(e.last, "add al, 1"));
    EXPECT_TRUE(anyHas(e.flags, "CF is 1 because the unsigned sum 255 + 1 = 256"));
    EXPECT_TRUE(anyHas(e.flags, "OF is 0"));
    EXPECT_TRUE(anyHas(e.flags, "ZF is 1"));
}

TEST(Explain, OverflowWhenTheSignedSumIsTooBig) {
    auto vm = stepped(Mode::X86_16, "mov al, 127\nadd al, 1\nint 0x20\n", 2);
    const auto e = vm->explanation();
    EXPECT_TRUE(anyHas(e.flags, "CF is 0"));
    EXPECT_TRUE(anyHas(e.flags, "OF is 1 because, as signed numbers, 127 + 1 = 128"));
}

TEST(Explain, BorrowWhenSubtractingMore) {
    auto vm = stepped(Mode::X86_16, "mov al, 1\nsub al, 2\nint 0x20\n", 2);
    EXPECT_TRUE(anyHas(vm->explanation().flags, "CF is 1 because the unsigned subtraction 1 - 2"));
}

TEST(Explain, CompareOfEqualValues) {
    auto vm = stepped(Mode::X86_16, "mov ax, 5\ncmp ax, 5\nint 0x20\n", 2);
    EXPECT_TRUE(anyHas(vm->explanation().flags, fill(text("explain.flag.zero.equal"), {"ZF"})));
}

TEST(Explain, MemoryOperandUsesTheValueFromBeforeTheStep) {
    auto vm =
        stepped(Mode::X86_16,
                "mov bx, 0x200\nmov word ptr [bx], 0xFFFF\nadd word ptr [bx], 1\nint 0x20\n", 3);
    EXPECT_TRUE(anyHas(vm->explanation().flags, "65535 + 1 = 65536"));
}

TEST(Explain, IncKeepsCarry) {
    auto vm = stepped(Mode::X86_32, "mov eax, 0x7FFFFFFF\ninc eax\n", 2);
    const auto e = vm->explanation();
    EXPECT_TRUE(anyHas(e.flags, fill(text("explain.flag.incKeepsCarry"), {"CF"})));
    EXPECT_TRUE(anyHas(e.flags, "OF is 1"));
}

TEST(Explain, ArmBorrowClearsCarry) {
    auto vm = stepped(Mode::Arm64, "mov x1, #5\nsubs x0, x1, #7\nldr x2, [sp, #8]!\n", 2);
    const auto e = vm->explanation();
    EXPECT_TRUE(anyHas(e.flags, "C is 0 because the unsigned subtraction 5 - 7 needs a borrow"));
    EXPECT_TRUE(anyHas(e.flags, "N is 1"));
}

TEST(Explain, ArmNoBorrowSetsCarry) {
    auto vm = stepped(Mode::Arm32,
                      "mov r0, #1\nsubs r0, r0, #1\naddeq r1, r1, #2\nldr r2, [pc, #8]\n", 2);
    EXPECT_TRUE(anyHas(vm->explanation().flags, "C is 1 because the unsigned subtraction 1 - 1"));
}

TEST(Explain, MoveChangesNoFlags) {
    auto vm = stepped(Mode::X86_16, "mov ax, 1\nmov bx, 2\nint 0x20\n", 2);
    const auto e = vm->explanation();
    ASSERT_EQ(e.flags.size(), 1U);
    EXPECT_EQ(e.flags[0], text("explain.flag.none"));
}

TEST(Explain, ManualTestM46Scenario) {
    // The same program as manual test M46 in docs/06-manual-tests.md.
    auto vm = stepped(Mode::X86_16,
                      "mov al, 0FFh\nadd al, 1\nmov bx, 200h\nmov si, 4\nmov [bx+si+4], al\n"
                      "int 20h\n",
                      4);
    const auto e = vm->explanation();
    EXPECT_TRUE(anyHas(e.address, "BX (0200) + SI (0004) + 4 = 0208")) << joined(e);
    EXPECT_TRUE(anyHas(e.address, fill(text("explain.address.holdsOne"), {"00"}))) << joined(e);

    auto arm = stepped(Mode::Arm64, "mov x1, #5\nsubs x0, x1, #7\nstr x1, [sp, #-16]!\n", 2);
    const auto a = arm->explanation();
    EXPECT_TRUE(anyHas(a.address, fill(text("explain.address.writeBack"), {"SP"}))) << joined(a);
    EXPECT_TRUE(anyHas(a.flags, "5 - 7 needs a borrow")) << joined(a);
}

TEST(Explain, NoLastStepBeforeStepOrAfterRun) {
    auto vm = load(Mode::X86_16, "mov ax, 1\nadd ax, 1\nint 0x20\n");
    EXPECT_TRUE(vm->explanation().last.empty());
    EXPECT_TRUE(vm->explanation().flags.empty());
    vm->step();
    EXPECT_FALSE(vm->explanation().last.empty());
    vm->run();
    EXPECT_TRUE(vm->explanation().last.empty());
}

} // namespace
} // namespace cpulab::viewmodel
