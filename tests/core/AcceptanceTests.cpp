// SPDX-License-Identifier: GPL-2.0-only
// The acceptance checks from docs/01-requirements.md, section 9.
#include "cpulab/core/Assembler.hpp"
#include "cpulab/core/Disassembler.hpp"
#include "cpulab/core/Machine.hpp"

#include <gtest/gtest.h>

namespace cpulab {
namespace {

std::unique_ptr<Machine> makeMachine(Mode mode) {
    auto m = Machine::create(mode);
    EXPECT_TRUE(m.ok()) << (m.ok() ? "" : m.error());
    return std::move(m).value();
}

// Check 1: "A 100" then "MOV AX,1234" gives B8 34 12; after T, AX=1234 and IP=0103.
TEST(Acceptance, Check1_DebugAssembleAndTrace) {
    Assembler as(Mode::X86_16, {.hexNumbersByDefault = true});
    auto code = as.assemble("MOV AX,1234", 0x100);
    ASSERT_TRUE(code.ok()) << code.error();
    EXPECT_EQ(*code, (Bytes{0xB8, 0x34, 0x12}));

    auto m = makeMachine(Mode::X86_16);
    ASSERT_TRUE(m->loadProgram(*code));
    auto step = m->step();
    ASSERT_TRUE(step.ok()) << step.error();
    const auto regs = m->registers();
    EXPECT_EQ(regs.value("AX"), 0x1234U);
    EXPECT_EQ(regs.value("IP"), 0x0103U);
    EXPECT_EQ(regs.value("CS"), 0x075AU);
}

// Check 2: ADD RAX,RBX sets ZF and CF.
TEST(Acceptance, Check2_X64AddSetsZeroAndCarry) {
    Assembler as(Mode::X86_64);
    auto code = as.assemble("add rax, rbx");
    ASSERT_TRUE(code.ok()) << code.error();
    auto m = makeMachine(Mode::X86_64);
    ASSERT_TRUE(m->loadProgram(*code));
    ASSERT_TRUE(m->setRegister("RAX", 0xFFFF'FFFF'FFFF'FFFFULL));
    ASSERT_TRUE(m->setRegister("RBX", 1));
    ASSERT_TRUE(m->step().ok());
    const auto regs = m->registers();
    EXPECT_EQ(regs.value("RAX"), 0U);
    EXPECT_EQ(regs.flag("ZF"), true);
    EXPECT_EQ(regs.flag("CF"), true);
}

// Check 3: ARM64 ADDS X0,X1,X2 sets Z and C.
TEST(Acceptance, Check3_Arm64AddsSetsZeroAndCarry) {
    Assembler as(Mode::Arm64);
    auto code = as.assemble("adds x0, x1, x2");
    ASSERT_TRUE(code.ok()) << code.error();
    auto m = makeMachine(Mode::Arm64);
    ASSERT_TRUE(m->loadProgram(*code));
    ASSERT_TRUE(m->setRegister("X1", 0xFFFF'FFFF'FFFF'FFFFULL));
    ASSERT_TRUE(m->setRegister("X2", 1));
    auto step = m->step();
    ASSERT_TRUE(step.ok()) << step.error();
    const auto regs = m->registers();
    EXPECT_EQ(regs.value("X0"), 0U);
    EXPECT_EQ(regs.flag("Z"), true);
    EXPECT_EQ(regs.flag("C"), true);
    EXPECT_EQ(regs.value("PC"), MemoryLayout::kFlatCode + 4);
}

// Check 4: 8B 44 24 08 splits into opcode, ModRM, SIB and displacement.
TEST(Acceptance, Check4_InstructionAnatomy) {
    Disassembler dis(Mode::X86_32);
    const Bytes code{0x8B, 0x44, 0x24, 0x08};
    auto parts = dis.anatomy(code, 0);
    ASSERT_TRUE(parts.ok()) << parts.error();
    ASSERT_EQ(parts->size(), 4U);
    EXPECT_EQ((*parts)[0].name, "Opcode");
    EXPECT_EQ((*parts)[1].name, "ModRM");
    EXPECT_EQ((*parts)[2].name, "SIB");
    EXPECT_EQ((*parts)[3].name, "Displacement");
    EXPECT_EQ((*parts)[3].offset, 3U);
    auto insn = dis.decodeOne(code, 0);
    ASSERT_TRUE(insn.ok());
    EXPECT_EQ(insn->text(), "mov eax, dword ptr [esp + 8]");
}

} // namespace
} // namespace cpulab
