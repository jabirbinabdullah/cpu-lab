// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/Assembler.hpp"
#include "cpulab/core/Disassembler.hpp"

#include <algorithm>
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

// Found while writing the Phase 8 lab sheets: DEBUG users type hex with letters ("MOV AL,FF").
// Keystone's hex option only read numbers made of the digits 0-9.
TEST(Assembler, HexNumbersWithLettersAssembleLikeDebug) {
    Assembler as(Mode::X86_16, {.hexNumbersByDefault = true});
    EXPECT_EQ(*as.assemble("MOV AL,FF"), (Bytes{0xB0, 0xFF}));
    EXPECT_EQ(*as.assemble("MOV AL,7F"), (Bytes{0xB0, 0x7F}));
    EXPECT_EQ(*as.assemble("MOV AX,ABCD"), (Bytes{0xB8, 0xCD, 0xAB}));
    EXPECT_EQ(*as.assemble("MOV AX,1234"), (Bytes{0xB8, 0x34, 0x12}));
    EXPECT_EQ(*as.assemble("MOV BYTE PTR [BX+1A],C"), (Bytes{0xC6, 0x47, 0x1A, 0x0C}));
    EXPECT_EQ(*as.assemble("ADC AL,BL"), (Bytes{0x10, 0xD8})) << "ADC is a word, not a number";
    EXPECT_EQ(*as.assemble("LOCK ADD [BX],AL"), (Bytes{0xF0, 0x00, 0x07}));
    EXPECT_EQ(*as.assemble("MOV AL,'F'"), (Bytes{0xB0, 'F'}))
        << "a letter in quotes stays a letter";
    EXPECT_EQ(*as.assemble("MOV AL,0FFh"), (Bytes{0xB0, 0xFF}));
    EXPECT_EQ(*as.assemble("JMP 10A", 0x100), (Bytes{0xEB, 0x08}));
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

// Found by the robustness tests (Phase 6): Keystone 0.9.2 never returns when a statement starts
// with punctuation. Each of these must come back with an error at once, in every mode.
TEST(Assembler, PunctuationAtStatementStartIsAnErrorNotAFreeze) {
    for (const Mode mode :
         {Mode::X86_16, Mode::X86_32, Mode::X86_64, Mode::Arm32, Mode::Thumb, Mode::Arm64}) {
        const Assembler as(mode);
        for (const char* text : {"+8]", "-", "[", "]", "  +1", "nop\n+1", "nop; +1", "x: -1", "$+",
                                 ".1", "~0", "nop\n\n]"}) {
            auto result = as.assemble(text, 0x100);
            ASSERT_FALSE(result.ok()) << text;
            EXPECT_NE(result.error().find("cannot"), std::string::npos) << text;
        }
    }
}

// These get past our own checks and reach Keystone, so they test patch 0110 itself.
TEST(Assembler, KeystoneStopsAtTheFirstError) {
    for (const char* text : {".asci/ to the screen", "nop\n.ascii/", "nop\njmp )"}) {
        EXPECT_FALSE(Assembler(Mode::X86_16).assemble(text, 0x100).ok()) << text;
        EXPECT_FALSE(Assembler(Mode::Arm64).assemble(text, 0).ok()) << text;
    }
}

TEST(Assembler, ZeroByteInsideQuotesIsAnErrorNotAFreeze) {
    using namespace std::string_view_literals;
    auto result = Assembler(Mode::Arm64).assemble("nop\n.ascii \"ab\0cd\""sv, 0);
    ASSERT_FALSE(result.ok());
    EXPECT_NE(result.error().find("00h"), std::string::npos);
}

TEST(Assembler, CommentsDirectivesAndLabelsStillWork) {
    EXPECT_TRUE(Assembler(Mode::Arm64).assemble("// note\nmov x0, #1", 0).ok());
    EXPECT_TRUE(Assembler(Mode::Arm64).assemble("/* note */ nop", 0).ok());
    EXPECT_TRUE(Assembler(Mode::X86_16).assemble("x: nop\ny: z: jmp x", 0x100).ok());
    EXPECT_TRUE(Assembler(Mode::X86_16).assemble(".byte 1,2", 0x100).ok());
    EXPECT_TRUE(Assembler(Mode::X86_16).assemble(".ascii \"a;+b\"", 0x100).ok())
        << "a ';' inside quotes does not start a new statement";
    EXPECT_TRUE(Assembler(Mode::X86_16).assemble("mov ax,[bx+si+2]", 0x100).ok());
    EXPECT_TRUE(Assembler(Mode::X86_16).assemble("mov al,'A'", 0x100).ok());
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
