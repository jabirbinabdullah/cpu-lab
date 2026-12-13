// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/Assembler.hpp"
#include "cpulab/core/Disassembler.hpp"

#include <gtest/gtest.h>

namespace cpulab {
namespace {

// Regression: Keystone 0.9.2 kept a hex default between assemblers (see vcpkg-overlay/keystone).
TEST(Assembler, DecimalStaysDecimalAfterHexAssembler) {
    {
        Assembler hex(Mode::X86_16, {.hexNumbersByDefault = true});
        EXPECT_EQ(*hex.assemble("mov ax, 10"), (Bytes{0xB8, 0x10, 0x00}));
    }
    Assembler x64(Mode::X86_64);
    EXPECT_EQ(*x64.assemble("mov eax, 60"), (Bytes{0xB8, 60, 0, 0, 0}));
    Assembler arm(Mode::Arm64);
    Disassembler dis(Mode::Arm64);
    auto code = arm.assemble("add x0, x1, #10");
    ASSERT_TRUE(code.ok());
    EXPECT_EQ(dis.decodeOne(*code, 0)->text(), "add x0, x1, #0xa");
}

TEST(Assembler, ReportsErrorsInPlainWords) {
    Assembler as(Mode::X86_64);
    auto bad = as.assemble("mov rax, rbx, rcx");
    ASSERT_FALSE(bad.ok());
    EXPECT_NE(bad.error().find("Cannot assemble"), std::string::npos);
    EXPECT_FALSE(as.assemble("   ").ok());
}

TEST(Assembler, RelativeJumpUsesAddress) {
    Assembler as(Mode::X86_16, {.hexNumbersByDefault = true});
    // DEBUG: "A 100" then "JMP 105" is a short jump of +3.
    EXPECT_EQ(*as.assemble("jmp 105", 0x100), (Bytes{0xEB, 0x03}));
}

TEST(Disassembler, DecodesEveryModeAndModernExtensions) {
    EXPECT_EQ(Disassembler(Mode::X86_16).decodeOne(Bytes{0xCD, 0x21}, 0x100)->text(), "int 0x21");
    EXPECT_EQ(Disassembler(Mode::Thumb).decodeOne(Bytes{0x05, 0x20}, 0)->text(), "movs r0, #5");
    EXPECT_EQ(Disassembler(Mode::Arm32).decodeOne(Bytes{0x01, 0x00, 0xA0, 0xE3}, 0)->text(),
              "mov r0, #1");
    // AVX-512: vaddps zmm0, zmm1, zmm2
    const Bytes avx512{0x62, 0xF1, 0x74, 0x48, 0x58, 0xC2};
    auto insn = Disassembler(Mode::X86_64).decodeOne(avx512, 0);
    ASSERT_TRUE(insn.ok());
    EXPECT_EQ(insn->text(), "vaddps zmm0, zmm1, zmm2");
    auto parts = Disassembler(Mode::X86_64).anatomy(avx512, 0);
    ASSERT_TRUE(parts.ok());
    EXPECT_EQ(parts->front().name, "EVEX prefix");
    EXPECT_FALSE(Disassembler(Mode::X86_64).decodeOne(Bytes{0x06}, 0).ok())
        << "PUSH ES does not exist in 64-bit mode";
}

TEST(Disassembler, ReportsRegistersReadAndWritten) {
    auto insn = Disassembler(Mode::X86_64).decodeOne(Bytes{0x48, 0x01, 0xD8}, 0); // add rax, rbx
    ASSERT_TRUE(insn.ok());
    EXPECT_NE(std::find(insn->regsRead.begin(), insn->regsRead.end(), "rbx"), insn->regsRead.end());
    EXPECT_NE(std::find(insn->regsWritten.begin(), insn->regsWritten.end(), "rflags"),
              insn->regsWritten.end());
}

} // namespace
} // namespace cpulab
