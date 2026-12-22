// SPDX-License-Identifier: GPL-2.0-only
// Tests for saving and opening a whole session (F-CLS2) and exporting the screen as text
// (F-CLS3), version 1.1.
#include "cpulab/core/Machine.hpp"
#include "cpulab/viewmodel/DebuggerViewModel.hpp"

#include <algorithm>
#include <gtest/gtest.h>

namespace cpulab::viewmodel {
namespace {

std::unique_ptr<DebuggerViewModel> fresh(Mode mode) {
    auto vm = DebuggerViewModel::create(mode);
    EXPECT_TRUE(vm.ok());
    return std::move(vm).value();
}

std::unique_ptr<DebuggerViewModel> load(Mode mode, std::string_view source) {
    auto vm = fresh(mode);
    const auto r = vm->loadSource(source);
    EXPECT_TRUE(r.ok) << r.message;
    return vm;
}

/// Everything a student sees: registers, flags, code, memory near the program, and the stack.
void expectSameScreen(const DebuggerViewModel& a, const DebuggerViewModel& b) {
    ASSERT_EQ(a.mode(), b.mode());
    EXPECT_EQ(a.source(), b.source());
    const auto ra = a.registers();
    const auto rb = b.registers();
    ASSERT_EQ(ra.size(), rb.size());
    for (std::size_t i = 0; i < ra.size(); ++i) {
        EXPECT_EQ(ra[i].name, rb[i].name);
        EXPECT_EQ(ra[i].value, rb[i].value) << ra[i].name;
    }
    EXPECT_EQ(a.flagsLine(), b.flagsLine());
    EXPECT_EQ(a.breakpoints(), b.breakpoints());
    const auto ca = a.code();
    const auto cb = b.code();
    ASSERT_EQ(ca.size(), cb.size());
    for (std::size_t i = 0; i < ca.size(); ++i) {
        EXPECT_EQ(ca[i].text, cb[i].text);
        EXPECT_EQ(ca[i].current, cb[i].current);
    }
    const auto start = DebuggerViewModel::programStart(a.mode());
    const auto ma = a.memory(start, 64);
    const auto mb = b.memory(start, 64);
    ASSERT_EQ(ma.size(), mb.size());
    for (std::size_t i = 0; i < ma.size(); ++i) {
        EXPECT_EQ(ma[i].cells, mb[i].cells) << ma[i].addressText;
    }
    const auto sa = a.stack(8);
    const auto sb = b.stack(8);
    ASSERT_EQ(sa.size(), sb.size());
    for (std::size_t i = 0; i < sa.size(); ++i) {
        EXPECT_EQ(sa[i].valueText, sb[i].valueText);
    }
}

class EverySessionMode : public ::testing::TestWithParam<Mode> {};

// F-CLS2: halfway through the sample program, save, open in a new Debugger, and carry on.
TEST_P(EverySessionMode, ReopensUnchangedAndRunsOn) {
    auto vm = load(GetParam(), DebuggerViewModel::sampleProgram(GetParam()));
    ASSERT_TRUE(vm->step().ok);
    ASSERT_TRUE(vm->step().ok);
    const auto code = vm->code();
    ASSERT_GE(code.size(), 3U);
    vm->toggleBreakpoint(code.back().address);
    const auto saved = vm->saveSession();
    ASSERT_TRUE(saved.ok()) << saved.error();

    auto other = fresh(GetParam() == Mode::X86_16 ? Mode::Arm64 : Mode::X86_16);
    const auto opened = other->openSession(*saved);
    ASSERT_TRUE(opened.ok) << opened.message;
    expectSameScreen(*vm, *other);

    // Both run on to the same end.
    vm->toggleBreakpoint(code.back().address);
    other->toggleBreakpoint(code.back().address);
    ASSERT_TRUE(vm->run().ok);
    ASSERT_TRUE(other->run().ok);
    EXPECT_EQ(vm->programOutput(), other->programOutput());
    EXPECT_NE(other->programOutput().find("Hello, world!"), std::string::npos);
}

INSTANTIATE_TEST_SUITE_P(AllModes, EverySessionMode,
                         ::testing::Values(Mode::X86_16, Mode::X86_32, Mode::X86_64, Mode::Arm32,
                                           Mode::Thumb, Mode::Arm64),
                         [](const ::testing::TestParamInfo<Mode>& param) {
                             std::string n(modeName(param.param));
                             n.erase(std::remove(n.begin(), n.end(), '-'), n.end());
                             return n;
                         });

// Memory written by the program and by the DEBUG console both come back.
TEST(Session, KeepsChangedMemory) {
    auto vm = load(Mode::X86_16, "mov word ptr [0x200], 0x1234\nmov ax, 5\nint 0x20\n");
    ASSERT_TRUE(vm->step().ok);
    (void)vm->console("E 300 41 42 43");
    const auto saved = vm->saveSession();
    ASSERT_TRUE(saved.ok()) << saved.error();
    auto other = fresh(Mode::X86_16);
    ASSERT_TRUE(other->openSession(*saved).ok);
    const auto rows = other->memory(MemoryLayout::linear(MemoryLayout::kDosSegment, 0x200), 2);
    EXPECT_EQ(rows[0].cells[0], "34");
    EXPECT_EQ(rows[0].cells[1], "12");
    const auto typed = other->memory(MemoryLayout::linear(MemoryLayout::kDosSegment, 0x300), 1);
    EXPECT_EQ(typed[0].cells[0], "41");
    EXPECT_EQ(typed[0].cells[2], "43");
}

// The file is plain text that a lecturer can read, with the source as written.
TEST(Session, FileIsReadableText) {
    auto vm = load(Mode::X86_16, "; my program\nmov ax, 5\nint 0x20\n");
    const auto saved = vm->saveSession();
    ASSERT_TRUE(saved.ok());
    EXPECT_NE(saved->find("cpulab-session 1"), std::string::npos);
    EXPECT_NE(saved->find("cpu x86-16"), std::string::npos);
    EXPECT_NE(saved->find("| ; my program\n| mov ax, 5\n"), std::string::npos) << *saved;
    EXPECT_NE(saved->find("register AX "), std::string::npos);
}

// A machine-code program (a .COM file) has no source; its bytes are kept instead.
TEST(Session, KeepsMachineCodeWithoutSource) {
    auto vm = fresh(Mode::X86_16);
    const std::vector<std::uint8_t> com{0xB8, 0x05, 0x00, 0xCD, 0x20};
    ASSERT_TRUE(vm->loadBinary(com).ok);
    ASSERT_TRUE(vm->step().ok);
    const auto saved = vm->saveSession();
    ASSERT_TRUE(saved.ok());
    auto other = fresh(Mode::X86_16);
    ASSERT_TRUE(other->openSession(*saved).ok);
    EXPECT_EQ(other->programBytes(), com);
    expectSameScreen(*vm, *other);
}

// A damaged or foreign file is refused, and what was on screen stays as it was.
TEST(Session, BadFilesAreRefusedAndNothingChanges) {
    for (const std::string& bad : {
             std::string{},
             std::string{"hello"},
             std::string{"cpulab-session 9\ncpu x86-16\n"},
             std::string{"cpulab-session 1\ncpu Z80\n"},
             std::string{"cpulab-session 1\n"}, // no CPU
             std::string{"cpulab-session 1\ncpu x86-16\nprogram B8G\n"},
             std::string{"cpulab-session 1\ncpu x86-16\nprogram B805\nregister QQ 1\n"},
             std::string{"cpulab-session 1\ncpu x86-16\nprogram B805\nmemory FFFFFFFFFF 00\n"},
             std::string{"cpulab-session 1\ncpu x86-16\nprogram B805\nmemory 300 0\n"},
             std::string{"cpulab-session 1\ncpu x86-16\nprogram B805\nbreakpoint xyz\n"},
             std::string{"cpulab-session 1\ncpu x86-16\nprogram B805\nfly away\n"},
         }) {
        auto vm = load(Mode::Arm64, "mov x0, #7\nmov x8, #93\nsvc #0\n");
        ASSERT_TRUE(vm->step().ok);
        auto before = vm->saveSession();
        ASSERT_TRUE(before.ok());
        const auto result = vm->openSession(bad);
        EXPECT_FALSE(result.ok) << bad;
        EXPECT_FALSE(result.message.empty());
        EXPECT_EQ(vm->mode(), Mode::Arm64) << bad;
        auto after = vm->saveSession();
        ASSERT_TRUE(after.ok());
        EXPECT_EQ(*before, *after) << bad;
    }
}

// Windows line endings and a UTF-8 mark from Notepad do not matter.
TEST(Session, OpensAfterNotepadEdits) {
    auto vm = load(Mode::X86_16, "mov ax, 5\nint 0x20\n");
    auto saved = vm->saveSession();
    ASSERT_TRUE(saved.ok());
    std::string edited = "\xEF\xBB\xBF";
    for (const char c : *saved) {
        if (c == '\n') {
            edited += '\r';
        }
        edited += c;
    }
    auto other = fresh(Mode::X86_16);
    EXPECT_TRUE(other->openSession(edited).ok);
    EXPECT_EQ(other->source(), vm->source());
}

// F-CLS3: the export holds what the screen shows, as text for a lab report.
TEST(Export, HoldsRegistersFlagsCodeMemoryAndStack) {
    auto vm = load(Mode::X86_16, "mov ax, 5\nmov word ptr [0x200], 0x1234\nint 0x20\n");
    ASSERT_TRUE(vm->step().ok);
    const auto text = vm->exportText(MemoryLayout::linear(MemoryLayout::kDosSegment, 0x200));
    EXPECT_NE(text.find("x86-16"), std::string::npos);
    EXPECT_NE(text.find("AX=0005"), std::string::npos) << text;
    EXPECT_NE(text.find(vm->flagsLine()), std::string::npos) << text;
    EXPECT_NE(text.find("mov ax, 5"), std::string::npos) << text;
    EXPECT_NE(text.find("> "), std::string::npos) << text; // the next instruction is marked
    EXPECT_NE(text.find("075A:0200"), std::string::npos) << text;
    EXPECT_NE(text.find("075A:FFFE"), std::string::npos) << text; // stack
}

TEST(Export, ArmShowsFlagsAsDigits) {
    auto vm = load(Mode::Arm64, "mov x0, #7\nmov x8, #93\nsvc #0\n");
    ASSERT_TRUE(vm->step().ok);
    const auto text = vm->exportText(DebuggerViewModel::programStart(Mode::Arm64));
    EXPECT_NE(text.find("X0=0000000000000007"), std::string::npos) << text;
    EXPECT_NE(text.find("Z=0"), std::string::npos) << text;
}

TEST(Export, EmptyDebuggerSaysSo) {
    auto vm = fresh(Mode::X86_16);
    const auto text = vm->exportText(DebuggerViewModel::programStart(Mode::X86_16));
    EXPECT_FALSE(text.empty());
}

} // namespace
} // namespace cpulab::viewmodel
