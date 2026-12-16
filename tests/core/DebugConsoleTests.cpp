// SPDX-License-Identifier: GPL-2.0-only
// A classic DEBUG.COM lab session, typed into the CPU Lab console.
#include "cpulab/core/DebugConsole.hpp"

#include <gtest/gtest.h>

namespace cpulab {
namespace {

class DebugConsoleTest : public ::testing::Test {
  protected:
    void SetUp() override {
        auto m = Machine::create(Mode::X86_16);
        ASSERT_TRUE(m.ok());
        machine = std::move(m).value();
        console = std::make_unique<DebugConsole>(*machine);
    }
    std::unique_ptr<Machine> machine;
    std::unique_ptr<DebugConsole> console;
};

TEST_F(DebugConsoleTest, AssembleUnassembleTrace) {
    EXPECT_EQ(console->execute("a 100"), "");
    EXPECT_EQ(console->prompt(), "075A:0100 ");
    EXPECT_EQ(console->execute("mov ax,1234"), "");
    EXPECT_EQ(console->prompt(), "075A:0103 ");
    EXPECT_EQ(console->execute("add ax,1"), "");
    EXPECT_EQ(console->execute(""), "");
    EXPECT_EQ(console->prompt(), "-");

    const auto u = console->execute("u 100 L2");
    EXPECT_EQ(u, "075A:0100 B83412        MOV     AX,1234\n"
                 "075A:0103 83C001        ADD     AX,1\n");

    const auto t = console->execute("t");
    EXPECT_NE(t.find("AX=1234"), std::string::npos) << t;
    EXPECT_NE(t.find("IP=0103"), std::string::npos) << t;
    EXPECT_NE(t.find("NV UP EI PL NZ NA PO NC"), std::string::npos) << t;
    EXPECT_NE(t.find("075A:0103 83C001"), std::string::npos) << t;
}

TEST_F(DebugConsoleTest, RegisterShowAndChange) {
    const auto r = console->execute("r");
    EXPECT_EQ(r.substr(0, 70),
              "AX=0000  BX=0000  CX=0000  DX=0000  SP=FFFE  BP=0000  SI=0000  DI=0000");
    EXPECT_EQ(console->execute("r ax 00ff"), "");
    EXPECT_EQ(console->execute("r ax"), "AX 00FF\n");
    EXPECT_EQ(console->execute(""), "") << "an empty line keeps the value";
    EXPECT_NE(console->execute("r zz").find("^ Error"), std::string::npos);
}

// A9, found in Phase 6 manual-test review: old lab sheets type R AX, then the value on the next
// line after DEBUG's ":" prompt.
TEST_F(DebugConsoleTest, RegisterValueOnTheNextLineLikeDebug) {
    EXPECT_EQ(console->execute("r bx"), "BX 0000\n");
    EXPECT_EQ(console->prompt(), ":");
    EXPECT_EQ(console->execute("ffff"), "");
    EXPECT_EQ(console->prompt(), "-");
    EXPECT_EQ(console->execute("r bx"), "BX FFFF\n");
    EXPECT_EQ(console->execute(""), "");
    EXPECT_EQ(console->execute("r bx"), "BX FFFF\n");
    EXPECT_NE(console->execute("xyz").find("^ Error"), std::string::npos)
        << "a bad value is an error, not a command";
    EXPECT_EQ(console->prompt(), "-");
}

TEST_F(DebugConsoleTest, EnterDumpFillSearchCompareMove) {
    EXPECT_EQ(console->execute("e 200 'Hello' 0d 0a"), "");
    const auto d = console->execute("d 200 L10");
    EXPECT_EQ(d, "075A:0200  48 65 6C 6C 6F 0D 0A 00-00 00 00 00 00 00 00 00   Hello...........\n");
    EXPECT_EQ(console->execute("s 200 L10 'llo'"), "075A:0202\n");
    EXPECT_EQ(console->execute("m 200 L5 300"), "");
    EXPECT_EQ(console->execute("c 200 L5 300"), "");
    EXPECT_EQ(console->execute("f 300 L2 41"), "");
    EXPECT_EQ(console->execute("c 200 L2 300"),
              "075A:0200  48  41  075A:0300\n075A:0201  65  41  075A:0301\n");
}

TEST_F(DebugConsoleTest, HexArithmetic) {
    EXPECT_EQ(console->execute("h 5 7"), "000C  FFFE\n");
}

TEST_F(DebugConsoleTest, GoRunsHelloWorldToTheEnd) {
    console->execute("a");
    console->execute("mov ah,9");
    console->execute("mov dx,109");
    console->execute("int 21");
    console->execute("int 20");
    console->execute("");
    console->execute("e 109 'Hi there$'");
    const auto g = console->execute("g");
    EXPECT_EQ(g, "Hi there\nProgram terminated normally\n");
}

TEST_F(DebugConsoleTest, ProceedRunsInterruptAsOneStep) {
    console->execute("a");
    console->execute("mov dl,41");
    console->execute("mov ah,2");
    console->execute("int 21");
    console->execute("nop");
    console->execute("");
    console->execute("t 2");
    const auto p = console->execute("p");
    EXPECT_EQ(p.substr(0, 2), "A\n") << p;
    EXPECT_NE(p.find("IP=0106"), std::string::npos) << p;
}

TEST_F(DebugConsoleTest, BackUndoesTheLastStep) {
    console->execute("a");
    console->execute("mov ax,1");
    console->execute("");
    console->execute("t");
    const auto back = console->execute("back");
    EXPECT_NE(back.find("AX=0000"), std::string::npos);
    EXPECT_NE(back.find("IP=0100"), std::string::npos);
    EXPECT_NE(console->execute("back").find("nothing to undo"), std::string::npos);
}

TEST_F(DebugConsoleTest, BadInputGivesFriendlyErrors) {
    EXPECT_NE(console->execute("z").find("Type ? for the list"), std::string::npos);
    console->execute("a");
    EXPECT_NE(console->execute("mov ax,bx,cx").find("^ Error: Cannot assemble"), std::string::npos);
    console->execute("");
    EXPECT_NE(console->execute("d zzzz").find("^ Error"), std::string::npos);
    console->execute("q");
    EXPECT_TRUE(console->quitRequested());
}

TEST(DebugConsoleArm, WorksInArm64Mode) {
    auto m = Machine::create(Mode::Arm64);
    ASSERT_TRUE(m.ok());
    DebugConsole c(**m);
    c.execute("a");
    c.execute("mov x0, #5");
    c.execute("");
    const auto t = c.execute("t");
    EXPECT_NE(t.find("X0=0000000000000005"), std::string::npos) << t;
    EXPECT_NE(t.find("Z=0"), std::string::npos) << t;
}

} // namespace
} // namespace cpulab
