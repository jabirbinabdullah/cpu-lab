// SPDX-License-Identifier: GPL-2.0-only
// Tests for the screen logic (Phase 4). These cover what the Windows screens show, without
// needing Windows.
#include "../inspect/SampleFiles.hpp"
#include "cpulab/platform/Settings.hpp"
#include "cpulab/viewmodel/CpuInfoViewModel.hpp"
#include "cpulab/viewmodel/DebuggerViewModel.hpp"
#include "cpulab/viewmodel/Format.hpp"
#include "cpulab/viewmodel/InspectorViewModel.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>

namespace cpulab::viewmodel {
namespace {

std::unique_ptr<DebuggerViewModel> makeEmpty(Mode mode) {
    auto vm = DebuggerViewModel::create(mode);
    EXPECT_TRUE(vm.ok()) << (vm.ok() ? "" : vm.error());
    return vm.ok() ? std::move(vm).value() : nullptr;
}

/// A view model with the CPU's sample program loaded, as after pressing Example.
std::unique_ptr<DebuggerViewModel> make(Mode mode) {
    auto vm = makeEmpty(mode);
    if (vm) {
        const auto r = vm->loadSource(DebuggerViewModel::sampleProgram(mode));
        EXPECT_TRUE(r.ok) << r.message;
    }
    return vm;
}

const RegisterRow* reg(const std::vector<RegisterRow>& rows, std::string_view name) {
    const auto it =
        std::find_if(rows.begin(), rows.end(), [&](const auto& r) { return r.name == name; });
    return it == rows.end() ? nullptr : &*it;
}

class EveryMode : public ::testing::TestWithParam<Mode> {};

// F-CLS2: code in memory can become source again, byte for byte, so that it can be saved.
TEST_P(EveryMode, SourceFromMemoryRunsLikeTheOriginal) {
    auto vm = make(GetParam());
    ASSERT_TRUE(vm);
    const auto copied = vm->sourceFromMemory();
    ASSERT_TRUE(copied.ok()) << copied.error();
    auto again = makeEmpty(GetParam());
    const auto loaded = again->loadSource(*copied);
    ASSERT_TRUE(loaded.ok) << loaded.message << "\n" << *copied;
    EXPECT_TRUE(again->run().ok);
    EXPECT_NE(again->programOutput().find("Hello, world!"), std::string::npos) << *copied;
}

// F-CLS5: the examples are offered, not loaded, so the Debugger starts empty.
TEST_P(EveryMode, StartsEmptyAndSaysHowToBegin) {
    auto vm = makeEmpty(GetParam());
    ASSERT_TRUE(vm);
    EXPECT_TRUE(vm->source().empty());
    EXPECT_TRUE(vm->code().empty());
    EXPECT_NE(vm->status().find("No program yet"), std::string::npos) << vm->status();
    for (const auto& result : {vm->step(), vm->run()}) {
        EXPECT_TRUE(result.ok) << result.message;
        EXPECT_NE(result.message.find("No program yet"), std::string::npos) << result.message;
    }
    EXPECT_EQ(vm->instructionsRun(), 0U);
}

TEST_P(EveryMode, SampleProgramPrintsHelloAndEnds) {
    auto vm = make(GetParam());
    ASSERT_TRUE(vm);
    EXPECT_FALSE(vm->code().empty());
    EXPECT_TRUE(vm->code().front().current);
    const auto result = vm->run();
    EXPECT_TRUE(result.ok) << result.message;
    EXPECT_TRUE(vm->finished());
    EXPECT_NE(vm->programOutput().find("Hello, world!"), std::string::npos) << vm->programOutput();
    EXPECT_GT(vm->instructionsRun(), 3U);
    EXPECT_FALSE(vm->step().ok); // ended programs do not run on
    EXPECT_TRUE(vm->reset().ok);
    EXPECT_TRUE(vm->programOutput().empty());
    EXPECT_FALSE(vm->finished());
}

TEST_P(EveryMode, StepThenBackRestoresRegisters) {
    auto vm = make(GetParam());
    ASSERT_TRUE(vm);
    const auto before = vm->registers();
    const Address startPc = vm->pc();
    EXPECT_FALSE(vm->canStepBack());
    ASSERT_TRUE(vm->step().ok);
    EXPECT_NE(vm->pc(), startPc);
    const auto after = vm->registers();
    EXPECT_TRUE(std::any_of(after.begin(), after.end(), [](const auto& r) { return r.changed; }));
    ASSERT_TRUE(vm->canStepBack());
    ASSERT_TRUE(vm->stepBack().ok);
    EXPECT_EQ(vm->pc(), startPc);
    const auto restored = vm->registers();
    ASSERT_EQ(restored.size(), before.size());
    for (std::size_t i = 0; i < before.size(); ++i) {
        EXPECT_EQ(restored[i].value, before[i].value) << restored[i].name;
    }
    EXPECT_FALSE(vm->anatomy().empty());
    EXPECT_FALSE(vm->stack().empty());
}

INSTANTIATE_TEST_SUITE_P(
    Modes, EveryMode,
    ::testing::Values(Mode::X86_16, Mode::X86_32, Mode::X86_64, Mode::Arm32, Mode::Thumb,
                      Mode::Arm64),
    [](const auto& param) {
        std::string n(modeName(param.param));
        n.erase(std::remove_if(n.begin(), n.end(),
                               [](char c) { return !std::isalnum(static_cast<unsigned char>(c)); }),
                n.end());
        return n;
    });

TEST(DebuggerViewModel, HighlightsOnlyWhatChanged) {
    auto vm = make(Mode::X86_16);
    ASSERT_TRUE(vm->loadSource("mov ax, 1\nsub ax, 1\nint 0x20\n").ok);
    ASSERT_TRUE(vm->step().ok);
    auto regs = vm->registers();
    EXPECT_TRUE(reg(regs, "AX")->changed);
    EXPECT_EQ(reg(regs, "AX")->value, "0001");
    EXPECT_FALSE(reg(regs, "BX")->changed);
    EXPECT_TRUE(reg(regs, "IP")->changed);
    ASSERT_TRUE(vm->step().ok); // AX becomes 0, so the zero flag turns on
    const auto flags = vm->flags();
    const auto zf =
        std::find_if(flags.begin(), flags.end(), [](const auto& f) { return f.symbol == "ZF"; });
    ASSERT_NE(zf, flags.end());
    EXPECT_TRUE(zf->set);
    EXPECT_TRUE(zf->changed);
    EXPECT_NE(vm->flagsLine().find("ZR"), std::string::npos);
}

TEST(DebuggerViewModel, MemoryRowsMarkWrittenBytes) {
    auto vm = make(Mode::X86_16);
    ASSERT_TRUE(vm->loadSource("mov word ptr [0x200], 0x1234\nint 0x20\n").ok);
    ASSERT_TRUE(vm->step().ok);
    const auto rows = vm->memory(MemoryLayout::linear(MemoryLayout::kDosSegment, 0x200), 2);
    ASSERT_EQ(rows.size(), 2U);
    EXPECT_EQ(rows[0].addressText, "075A:0200");
    EXPECT_EQ(rows[0].cells[0], "34");
    EXPECT_EQ(rows[0].cells[1], "12");
    EXPECT_TRUE(rows[0].changed[0]);
    EXPECT_TRUE(rows[0].changed[1]);
    EXPECT_FALSE(rows[0].changed[2]);
    ASSERT_TRUE(vm->stepBack().ok); // going back highlights the bytes it put back
    const auto back = vm->memory(MemoryLayout::linear(MemoryLayout::kDosSegment, 0x200), 1);
    EXPECT_EQ(back[0].cells[0], "00");
    EXPECT_TRUE(back[0].changed[0]);
}

TEST(DebuggerViewModel, StackShowsPushedValue) {
    auto vm = make(Mode::X86_16);
    ASSERT_TRUE(vm->loadSource("mov ax, 0xBEEF\npush ax\nint 0x20\n").ok);
    ASSERT_TRUE(vm->step().ok);
    ASSERT_TRUE(vm->step().ok);
    const auto stack = vm->stack(2);
    ASSERT_FALSE(stack.empty());
    EXPECT_TRUE(stack[0].top);
    EXPECT_EQ(stack[0].valueText, "BEEF");
    EXPECT_EQ(stack[0].addressText, "075A:FFFC");
}

TEST(DebuggerViewModel, BreakpointStopsRun) {
    auto vm = make(Mode::X86_64);
    ASSERT_TRUE(
        vm->loadSource("mov rax, 1\nmov rbx, 2\nmov rcx, 3\nmov rax, 60\nxor rdi, rdi\nsyscall\n")
            .ok);
    const auto code = vm->code();
    ASSERT_GE(code.size(), 3U);
    vm->toggleBreakpoint(code[2].address);
    EXPECT_TRUE(vm->code()[2].breakpoint);
    const auto result = vm->run();
    EXPECT_TRUE(result.ok);
    EXPECT_EQ(vm->pc(), code[2].address);
    EXPECT_FALSE(vm->finished());
    vm->toggleBreakpoint(code[2].address);
    EXPECT_TRUE(vm->breakpoints().empty());
    EXPECT_TRUE(vm->run().ok);
    EXPECT_TRUE(vm->finished());
}

TEST(DebuggerViewModel, BadSourceKeepsTheOldProgram) {
    auto vm = make(Mode::X86_32);
    const auto oldSource = vm->source();
    const auto result = vm->loadSource("this is not an instruction");
    EXPECT_FALSE(result.ok);
    EXPECT_FALSE(result.message.empty());
    EXPECT_EQ(vm->status(), result.message);
    EXPECT_EQ(vm->source(), oldSource);
    EXPECT_TRUE(vm->run().ok);
    EXPECT_TRUE(vm->finished());
}

// S3: output is kept across runs, so the limit has to count across runs as well.
TEST(DebuggerViewModel, ProgramOutputStopsGrowingAtTheLimit) {
    auto vm = make(Mode::X86_16);
    ASSERT_TRUE(vm);
    // Each Run prints 10 x 64 KB of text and then stops at INT 3.
    ASSERT_TRUE(
        vm->loadSource("mov dx, 0x200\nmov ah, 9\ny: mov cx, 10\nx: int 0x21\nloop x\nint3\njmp y")
            .ok);
    constexpr std::size_t limit = 1024 * 1024;
    const auto first = vm->run();
    EXPECT_EQ(first.message.find("printed more than"), std::string::npos) << first.message;
    EXPECT_EQ(vm->programOutput().size(), 10U * 0x10000U);
    const auto second = vm->run();
    EXPECT_NE(second.message.find("printed more than 1024 KB"), std::string::npos)
        << second.message;
    EXPECT_EQ(vm->programOutput().size(), limit);
    ASSERT_TRUE(vm->reset().ok);
    EXPECT_EQ(vm->run().message.find("printed more than"), std::string::npos);
}

TEST(DebuggerViewModel, SwitchingCpuLeavesTheSourceEmpty) {
    auto vm = make(Mode::X86_16);
    ASSERT_TRUE(vm);
    ASSERT_TRUE(vm->setMode(Mode::Arm64).ok);
    EXPECT_TRUE(vm->source().empty());
    EXPECT_TRUE(vm->code().empty());
}

TEST(DebuggerViewModel, ProgramTypedInTheConsoleRunsWithoutSource) {
    auto vm = makeEmpty(Mode::X86_16);
    ASSERT_TRUE(vm);
    for (const char* line : {"A 100", "MOV AX,5", ""}) {
        vm->console(line);
    }
    EXPECT_FALSE(vm->code().empty());
    ASSERT_TRUE(vm->step().ok);
    EXPECT_EQ(vm->instructionsRun(), 1U);
}

// G: the console says what it expects, since leaving A is not obvious.
// G: a hint that does not fit its box is cut off, and the student loses the end of it.
TEST(DebuggerViewModel, HintsAreShortEnoughToBeReadInFull) {
    auto vm = makeEmpty(Mode::X86_16);
    ASSERT_TRUE(vm);
    for (const char* line : {"", "A 100", "", "R AX"}) {
        vm->console(line);
        EXPECT_LE(vm->consoleHint().size(), 45U) << vm->consoleHint();
    }
    std::istringstream lines(DebuggerViewModel::sourceHint());
    for (std::string line; std::getline(lines, line);) {
        EXPECT_LE(line.size(), 20U) << line;
    }
}

TEST(DebuggerViewModel, ConsoleHintFollowsWhatTheConsoleWaitsFor) {
    auto vm = makeEmpty(Mode::X86_16);
    ASSERT_TRUE(vm);
    EXPECT_EQ(vm->consolePrompt(), "-");
    EXPECT_NE(vm->consoleHint().find("?"), std::string::npos) << vm->consoleHint();
    vm->console("A 100");
    EXPECT_NE(vm->consoleHint().find("Empty line + Enter to finish"), std::string::npos)
        << vm->consoleHint();
    vm->console("");
    vm->console("R AX");
    EXPECT_EQ(vm->consolePrompt(), ":");
    EXPECT_NE(vm->consoleHint().find("keep"), std::string::npos) << vm->consoleHint();
}

TEST(DebuggerViewModel, ProgramTypedWithACanBeCopiedToSource) {
    auto vm = makeEmpty(Mode::X86_16);
    ASSERT_TRUE(vm);
    EXPECT_FALSE(vm->sourceFromMemory().ok()); // nothing typed yet
    for (const char* line : {"A 100", "MOV AX,5", "ADD AX,A", "MOV [200],AX", "JMP 100", ""}) {
        vm->console(line);
    }
    const auto copied = vm->sourceFromMemory();
    ASSERT_TRUE(copied.ok()) << copied.error();
    EXPECT_EQ(copied->find(".byte"), std::string::npos) << *copied;
    auto again = makeEmpty(Mode::X86_16);
    ASSERT_TRUE(again->loadSource(*copied).ok) << *copied;
    const auto mine = vm->code();
    const auto theirs = again->code();
    ASSERT_GE(theirs.size(), 4U);
    for (std::size_t i = 0; i < 4; ++i) {
        EXPECT_EQ(theirs[i].bytesText, mine[i].bytesText) << *copied;
    }
}

TEST(DebuggerViewModel, DataEnteredWithEIsCopiedToSourceToo) {
    auto vm = makeEmpty(Mode::X86_16);
    ASSERT_TRUE(vm);
    for (const char* line :
         {"A 100", "MOV DX,200", "MOV AH,9", "INT 21", "INT 20", "", "E 200 \"Halo!$\""}) {
        vm->console(line);
    }
    const auto copied = vm->sourceFromMemory();
    ASSERT_TRUE(copied.ok()) << copied.error();
    // The empty space between the code and the text takes one line, not a hundred.
    EXPECT_LT(std::count(copied->begin(), copied->end(), '\n'), 20) << *copied;
    auto again = makeEmpty(Mode::X86_16);
    ASSERT_TRUE(again->loadSource(*copied).ok) << *copied;
    EXPECT_TRUE(again->run().ok);
    EXPECT_EQ(again->programOutput(), "Halo!") << *copied;
}

TEST(DebuggerViewModel, CommentsAreIgnoredButTextKeepsThem) {
    auto vm = make(Mode::X86_16);
    ASSERT_TRUE(
        vm->loadSource("# heading\nmov dl, 0x3B ; ';' is a semicolon\nmov ah, 2 // print it\n"
                       "int 0x21\nint 0x20\nmsg: .ascii \"a;b\"\n")
            .ok);
    EXPECT_TRUE(vm->run().ok);
    EXPECT_EQ(vm->programOutput(), ";");
    EXPECT_EQ(vm->programBytes().back(), 'b'); // the ';' inside quotes stayed text
    ASSERT_TRUE(vm->setMode(Mode::Arm32).ok);
    EXPECT_TRUE(vm->loadSource("mov r0, #1 @ one\nmov r7, #1 ; exit\nsvc #0\n").ok);
    EXPECT_TRUE(vm->run().ok);
    EXPECT_TRUE(vm->finished());
}

TEST(DebuggerViewModel, ModeSwitchChangesTheCpu) {
    auto vm = make(Mode::X86_16);
    ASSERT_TRUE(vm->setMode(Mode::Arm64).ok);
    EXPECT_EQ(vm->mode(), Mode::Arm64);
    EXPECT_NE(reg(vm->registers(), "X0"), nullptr);
}

TEST(DebuggerViewModel, ComFileLoadsAndRuns) {
    auto vm = make(Mode::X86_16);
    const std::vector<std::uint8_t> com{0xB2, 0x41, 0xB4, 0x02,
                                        0xCD, 0x21, 0xCD, 0x20}; // print 'A'
    ASSERT_TRUE(vm->loadBinary(com).ok);
    EXPECT_TRUE(vm->source().empty());
    EXPECT_TRUE(vm->run().ok);
    EXPECT_EQ(vm->programOutput(), "A");
    EXPECT_FALSE(vm->loadBinary({}).ok);
}

TEST(DebuggerViewModel, ClassicConsoleWorks) {
    auto vm = make(Mode::X86_16);
    const auto out = vm->console("r");
    EXPECT_NE(out.find("AX=0000"), std::string::npos) << out;
    EXPECT_NE(vm->console("zz").find("Error"), std::string::npos);
    EXPECT_EQ(vm->consolePrompt(), "-");
    (void)vm->console("r ax");
    EXPECT_EQ(vm->consolePrompt(), ":") << "DEBUG asks for the new value on the next line";
    (void)vm->console("");
    (void)vm->console("a 100");
    EXPECT_EQ(vm->consolePrompt(), "075A:0100 ");
}

TEST(Format, WritesNumbersLikeDebug) {
    EXPECT_EQ(hex(0x2A, 4), "002A");
    EXPECT_EQ(hex(0xFFFFFFFFFFFFFFFFULL, 16), "FFFFFFFFFFFFFFFF");
    EXPECT_EQ(hexBytes(std::vector<std::uint8_t>{0xB8, 0x34, 0x12}), "B8 34 12");
    EXPECT_EQ(asciiColumn(std::vector<std::uint8_t>{'H', 'i', 0, 0x7F}), "Hi..");
    EXPECT_EQ(address(Mode::X86_16, MemoryLayout::linear(0x075A, 0x100)), "075A:0100");
    EXPECT_EQ(address(Mode::X86_32, 0x100000), "00100000");
    EXPECT_EQ(address(Mode::Arm64, 0x100000), "0000000000100000");
    EXPECT_EQ(fileSize(512), "512 bytes");
    EXPECT_EQ(fileSize(1536), "1.5 KB");
}

TEST(Format, ReadsTypedAddresses) {
    const Address base = MemoryLayout::linear(0x075A, 0);
    EXPECT_EQ(parseAddress(Mode::X86_16, "075A:0100"), MemoryLayout::linear(0x075A, 0x100));
    EXPECT_EQ(parseAddress(Mode::X86_16, " 100 "), base + 0x100);
    EXPECT_EQ(parseAddress(Mode::X86_16, "0x200"), base + 0x200);
    EXPECT_EQ(parseAddress(Mode::X86_16, "1FFh"), base + 0x1FF);
    EXPECT_FALSE(parseAddress(Mode::X86_16, "12345").has_value()); // more than 16 bits
    EXPECT_FALSE(parseAddress(Mode::X86_16, "075A:").has_value());
    EXPECT_FALSE(parseAddress(Mode::X86_16, "").has_value());
    EXPECT_EQ(parseAddress(Mode::X86_32, "100000"), Address{0x100000});
    EXPECT_FALSE(parseAddress(Mode::X86_32, "075A:0100").has_value()); // no segments in flat modes
    EXPECT_FALSE(parseAddress(Mode::Arm32, "1FFFFFFFF").has_value());
    EXPECT_EQ(parseAddress(Mode::Arm64, "FFFF0000FFFF"), Address{0xFFFF0000FFFFULL});
    EXPECT_FALSE(parseAddress(Mode::X86_64, "xyz").has_value());
}

TEST(DebuggerViewModel, AcceptsWindowsLineEndings) {
    auto vm = DebuggerViewModel::create(Mode::X86_64).value();
    // A WinUI text box hands over "\r" between lines.
    ASSERT_TRUE(vm->loadSource("mov rax, 1\rmov rbx, 2\r\nnop").ok);
    EXPECT_EQ(vm->code().size(), 3U);
}

TEST(Format, FixesLineEndings) {
    EXPECT_EQ(normalizeNewlines("a\r\nb\rc\nd"), "a\nb\nc\nd");
    EXPECT_EQ(windowsNewlines("a\nb\rc"), "a\r\nb\r\nc");
    EXPECT_EQ(normalizeNewlines(""), "");
}

TEST(InspectorViewModel, ShowsPeLayoutAndFinds) {
    InspectorViewModel vm;
    EXPECT_FALSE(vm.hasFile());
    vm.open("tiny.exe", inspect::samples::minimalPe64());
    EXPECT_TRUE(vm.hasFile());
    const auto& summary = vm.summary();
    const auto format = std::find_if(summary.begin(), summary.end(),
                                     [](const auto& r) { return r.label == "Format"; });
    ASSERT_NE(format, summary.end());
    EXPECT_EQ(format->value, "PE32+ (64-bit)");
    EXPECT_FALSE(vm.layout().empty());
    EXPECT_FALSE(vm.headerFields().empty());
    EXPECT_FALSE(vm.sections().empty());
    auto found = vm.search("MZ", true);
    ASSERT_TRUE(found.ok());
    ASSERT_FALSE(found->empty());
    EXPECT_EQ(found->front(), 0U);
    EXPECT_TRUE(vm.search("4D 5A ??", false).ok());
    EXPECT_FALSE(vm.search("ZZ", false).ok());
    EXPECT_FALSE(vm.search("", true).ok());
    const auto hexRows = vm.hexRows(0, 2);
    ASSERT_FALSE(hexRows.empty());
    EXPECT_EQ(hexRows[0].hexText.substr(0, 5), "4D 5A");
    EXPECT_EQ(hexRows[0].offsetText, "00000000");
    EXPECT_FALSE(vm.entropy().empty());
    double total = 0;
    for (const auto& r : vm.layout()) {
        total += r.share;
    }
    EXPECT_LE(total, 1.0001);
}

TEST(InspectorViewModel, DamagedAndEmptyFilesNeverCrash) {
    InspectorViewModel vm;
    auto pe = inspect::samples::minimalPe64();
    for (std::size_t cut = 0; cut < pe.size(); cut += 7) {
        vm.open("cut.exe", std::vector<std::uint8_t>(
                               pe.begin(), pe.begin() + static_cast<std::ptrdiff_t>(cut)));
        (void)vm.strings();
        (void)vm.hexRows(cut, 4);
        (void)vm.entropy();
    }
    vm.open("empty.bin", {});
    EXPECT_TRUE(vm.hasFile());
    EXPECT_TRUE(vm.hexRows(0).empty());
    EXPECT_TRUE(vm.layout().empty());
}

TEST(CpuInfoViewModel, GroupsFeaturesAndMarksSandboxSupport) {
    platform::CpuInfo info;
    info.architecture = "x86-64";
    info.vendor = "GenuineIntel";
    info.brand = "Test CPU";
    info.family = 6;
    info.features = {{"SSE2", "Vector (SIMD)", "", true},
                     {"AVX2", "Vector (SIMD)", "", true},
                     {"RDRAND", "Security", "", false}};
    const CpuInfoViewModel vm(info);
    ASSERT_EQ(vm.groups().size(), 2U);
    EXPECT_EQ(vm.groups()[0].name, "Vector (SIMD)");
    EXPECT_EQ(vm.groups()[0].features[0].sandbox, "Runs in CPU Lab");
    EXPECT_EQ(vm.groups()[0].features[1].sandbox, "Shown, not run");
    EXPECT_EQ(vm.groups()[1].features[0].sandbox, "");
    EXPECT_EQ(vm.summary().front().second, "Test CPU");
    const CpuInfoViewModel real; // the machine running the tests
    EXPECT_FALSE(real.summary().empty());
}

TEST(Settings, SavesAndLoads) {
    const auto dir = std::filesystem::temp_directory_path() / "cpulab-settings-test";
    std::filesystem::remove_all(dir);
    const auto path = dir / "settings.ini";
    EXPECT_EQ(platform::Settings::load(path).get("theme", "system"), "system");
    platform::Settings s;
    s.set("theme", "dark");
    s.set("mode", "x86-64\ninjected=1");
    ASSERT_TRUE(s.save(path).ok());
    const auto loaded = platform::Settings::load(path);
    EXPECT_EQ(loaded.get("theme"), "dark");
    EXPECT_EQ(loaded.get("mode"), "x86-64injected=1");
    EXPECT_EQ(loaded.get("injected", "none"), "none");
    EXPECT_FALSE(platform::Settings::defaultPath().empty());
    std::filesystem::remove_all(dir);
}

} // namespace
} // namespace cpulab::viewmodel
