// SPDX-License-Identifier: GPL-2.0-only
#include "Targets.hpp"

#include "../tests/inspect/SampleFiles.hpp"
#include "cpulab/core/Assembler.hpp"
#include "cpulab/core/DebugConsole.hpp"
#include "cpulab/core/Disassembler.hpp"
#include "cpulab/core/Machine.hpp"
#include "cpulab/core/NumberTools.hpp"
#include "cpulab/inspect/Executable.hpp"
#include "cpulab/inspect/FileView.hpp"
#include "cpulab/inspect/Formats.hpp"
#include "cpulab/inspect/Strings.hpp"
#include "cpulab/viewmodel/DebuggerViewModel.hpp"
#include "cpulab/viewmodel/Explain.hpp"
#include "cpulab/viewmodel/InsideCpuViewModel.hpp"
#include "cpulab/viewmodel/InspectorViewModel.hpp"
#include "cpulab/viewmodel/Predict.hpp"
#include "cpulab/viewmodel/Text.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace cpulab::fuzz {
namespace {

using namespace std::string_view_literals;

constexpr std::array kModes{Mode::X86_16, Mode::X86_32, Mode::X86_64,
                            Mode::Arm32,  Mode::Thumb,  Mode::Arm64};

std::string_view asText(Input data) {
    return {reinterpret_cast<const char*>(data.data()), data.size()};
}

std::vector<std::uint8_t> bytesOf(std::string_view text) {
    return {text.begin(), text.end()};
}

/// First byte picks a mode; the rest is the payload.
Mode pickMode(Input& data) {
    if (data.empty()) {
        return Mode::X86_16;
    }
    const Mode mode = kModes.at(data[0] % kModes.size());
    data = data.subspan(1);
    return mode;
}

std::vector<std::uint8_t> withMode(std::uint8_t mode, std::string_view text) {
    std::vector<std::uint8_t> out{mode};
    out.insert(out.end(), text.begin(), text.end());
    return out;
}

} // namespace

void fuzzInspector(Input data) {
    const inspect::FileView file(data);
    (void)inspect::detectFormat(file);
    (void)inspect::findEmbeddedHeaders(file);
    (void)inspect::parseExecutable(file);

    viewmodel::InspectorViewModel vm;
    vm.open("fuzz.bin", {data.begin(), data.end()});
    (void)vm.strings(4, 200);
    (void)vm.entropy();
    (void)vm.hexRows(0, 4);
    (void)vm.hexRows(data.size() > 8 ? data.size() - 8 : 0, 4);
    (void)vm.hexRows(~std::uint64_t{0} - 4, 2); // far past the end
    if (data.size() >= 2) {
        // Search for the file's own first bytes, as hex and as text.
        (void)vm.search(toHex(data[0], 2) + " ?? " + toHex(data[1], 2), false);
        (void)vm.search(std::string(asText(data.first(2))), true);
    }
}

void fuzzDisassembler(Input data) {
    for (const Mode mode : kModes) {
        const Disassembler dis(mode);
        (void)dis.disassemble(data, 0x1000, 64);
        (void)dis.decodeOne(data, 0x1000);
        (void)dis.anatomy(data, 0x1000);
    }
}

void fuzzAssembler(Input data) {
    const Mode mode = pickMode(data);
    const Assembler as(mode);
    (void)as.assemble(asText(data), 0x100);
}

void fuzzConsole(Input data) {
    auto machine = Machine::create(Mode::X86_16, MachineOptions{2'000, 200});
    if (!machine.ok()) {
        return;
    }
    DebugConsole console(*machine.value());
    std::string_view text = asText(data);
    for (int lines = 0; !text.empty() && lines < 64 && !console.quitRequested(); ++lines) {
        const auto end = text.find('\n');
        (void)console.execute(text.substr(0, end));
        (void)console.prompt();
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    }
}

void fuzzDebugger(Input data) {
    const Mode mode = pickMode(data);
    auto vm = viewmodel::DebuggerViewModel::create(mode);
    if (!vm.ok()) {
        return;
    }
    auto& d = *vm.value();
    (void)d.loadBinary(data.first(std::min<std::size_t>(data.size(), 4096)));
    for (int i = 0; i < 16; ++i) {
        (void)d.step();
    }
    (void)d.reset();
    (void)d.loadSource(asText(data));
}

void fuzzInsideCpu(Input data) {
    // Text before the first 0 byte is the program, the rest is the list of reads (a "w" in
    // front of an address makes it a write). The first byte also picks the settings (F-UA4,
    // F-UA6, F-UA8, F-UA12).
    const std::string_view text = asText(data);
    const auto split = text.find('\0');
    viewmodel::InsideCpuViewModel vm;
    (void)vm.setProgram(text.substr(0, split));
    if (split != std::string_view::npos) {
        (void)vm.setReads(text.substr(split + 1));
    }
    const unsigned pick = data.empty() ? 0U : data[0];
    vm.applyPreset((pick & 1U) != 0 ? viewmodel::InsidePreset::ModernOutOfOrder
                                    : viewmodel::InsidePreset::SimpleRisc);
    vm.keepAsRunA();
    for (const auto tab : {viewmodel::InsideTab::Pipeline, viewmodel::InsideTab::OutOfOrder,
                           viewmodel::InsideTab::Branches, viewmodel::InsideTab::Cache,
                           viewmodel::InsideTab::Compare}) {
        vm.setTab(tab);
        const auto lists = vm.settingLists();
        for (std::size_t list = 0; list < lists.size(); ++list) {
            // A choice from the data, and one past the end, which must be ignored.
            vm.pickSetting(list, (pick >> 1U) % (lists[list].choices.size() + 1));
        }
        for (std::size_t option = 0; option < vm.options().size(); ++option) {
            vm.pickOption(option);
            vm.toLast();
            (void)vm.explanation();
            (void)vm.stats();
            (void)vm.cacheLines();
            (void)vm.rob();
            vm.previous();
            (void)vm.explanation();
        }
        (void)vm.compareRows();
        (void)vm.explanation();
    }
    (void)viewmodel::InsideCpuViewModel::describe(vm.settings());
    (void)vm.matchingPreset();
}

// F-CLS7: the target name and the guess are typed by students. The sample program is loaded,
// then each line "TARGET=GUESS" is checked (and steps the program when the guess is good).
void fuzzPredict(Input data) {
    const Mode mode = pickMode(data);
    auto vm = viewmodel::DebuggerViewModel::create(mode);
    if (!vm.ok()) {
        return;
    }
    auto& d = *vm.value();
    (void)d.loadSource(viewmodel::DebuggerViewModel::sampleProgram(mode));
    viewmodel::PredictionQuiz quiz;
    std::string_view text = asText(data);
    for (int i = 0; i < 32 && !text.empty(); ++i) {
        const auto end = text.find('\n');
        const auto line = text.substr(0, end);
        const auto eq = line.find('=');
        (void)quiz.stepAndCheck(d, line.substr(0, eq),
                                eq == std::string_view::npos ? ""sv : line.substr(eq + 1));
        (void)quiz.scoreText();
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    }
    (void)viewmodel::fill(asText(data), {"a", "b"});
}

// F-CLS2/F-CLS3: a session file can come from anyone, so opening a damaged one must be safe.
void fuzzSession(Input data) {
    const Mode mode = pickMode(data);
    auto vm = viewmodel::DebuggerViewModel::create(mode);
    if (!vm.ok()) {
        return;
    }
    auto& d = *vm.value();
    (void)d.openSession(asText(data));
    (void)d.step();
    (void)d.saveSession();
    (void)d.exportText(viewmodel::DebuggerViewModel::programStart(d.mode()));
}

std::vector<std::uint8_t> savedSession(Mode mode) {
    auto vm = viewmodel::DebuggerViewModel::create(mode);
    if (!vm.ok()) {
        return {};
    }
    auto& d = *vm.value();
    (void)d.loadSource(viewmodel::DebuggerViewModel::sampleProgram(mode));
    (void)d.step();
    (void)d.console(isX86(mode) ? "E 300 41 42" : "E 100100 41 42");
    const auto text = d.saveSession();
    std::vector<std::uint8_t> out{static_cast<std::uint8_t>(mode)};
    if (text.ok()) {
        out.insert(out.end(), text->begin(), text->end());
    }
    return out;
}

// F-EXPL: the explanation reads the disassembler's text and any program's bytes, so odd operand
// text and random machine code must never crash it.
void fuzzExplain(Input data) {
    const Mode mode = pickMode(data);
    std::string_view text = asText(data);
    for (int i = 0; i < 32 && !text.empty(); ++i) {
        const auto end = text.find('\n');
        const auto line = text.substr(0, end);
        const auto space = line.find(' ');
        const auto mnemonic = line.substr(0, space);
        const auto operands = space == std::string_view::npos ? ""sv : line.substr(space + 1);
        (void)viewmodel::describeInstruction(mode, mnemonic, operands);
        (void)viewmodel::memoryOperands(mode, operands);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    }
    auto vm = viewmodel::DebuggerViewModel::create(mode);
    if (!vm.ok()) {
        return;
    }
    auto& d = *vm.value();
    if (!d.loadBinary(data.first(std::min<std::size_t>(data.size(), 4096))).ok) {
        return;
    }
    for (int i = 0; i < 8; ++i) {
        (void)d.explanation();
        if (!d.step().ok) {
            break;
        }
    }
    (void)d.explanation();
}

void fuzzParsers(Input data) {
    const std::string_view text = asText(data);
    (void)parseHex(text);
    (void)inspect::parsePattern(text);
    (void)microarch::traceTeachingProgram(text, 200);
}

const std::vector<Target>& allTargets() {
    static const std::vector<Target> targets{
        {"inspector", fuzzInspector,
         [] {
             namespace s = inspect::samples;
             return std::vector{s::minimalPe64(), s::minimalElf64(), s::minimalMz(),
                                bytesOf("PK\x03\x04 hello world MZ inside")};
         }},
        {"disassembler", fuzzDisassembler,
         [] {
             return std::vector<std::vector<std::uint8_t>>{
                 {0xB8, 0x34, 0x12, 0x05, 0x01, 0x00, 0xCD, 0x20},
                 {0x48, 0x89, 0xE5, 0x62, 0xF1, 0x7C, 0x48, 0x58, 0xC1},
                 {0x20, 0x00, 0x80, 0xD2, 0xC0, 0x03, 0x5F, 0xD6}};
         }},
        {"assembler", fuzzAssembler,
         [] {
             return std::vector{withMode(0, "mov ax,1234\nadd ax,[bx+si+2]\nint 21"),
                                withMode(2, "lea rax,[rip+8]\nvaddps zmm0,zmm1,zmm2"),
                                withMode(5, "mov x0, #1\nadd x0, x0, x1\nret")};
         }},
        {"console", fuzzConsole,
         [] {
             return std::vector{
                 bytesOf("a 100\nmov ax,1234\nadd ax,1\n\nu 100\nt\nr\nd 100\nq"),
                 bytesOf("e 200 \"Hello\" 0\nf 300 30F 41\nm 200 205 400\nc 200 205 400\n"
                         "s 100 1FF 48\nh 1234 5678\nr ax\nFFFF\ng =100 103\np\nback")};
         }},
        {"debugger", fuzzDebugger,
         [] {
             return std::vector{
                 withMode(0, viewmodel::DebuggerViewModel::sampleProgram(Mode::X86_16)),
                 withMode(5, viewmodel::DebuggerViewModel::sampleProgram(Mode::Arm64)),
                 std::vector<std::uint8_t>{2, 0x48, 0x31, 0xC0, 0x48, 0xFF, 0xC0, 0xEB, 0xFE}};
         }},
        {"inside-cpu", fuzzInsideCpu,
         [] {
             std::string seed(viewmodel::InsideCpuViewModel::exampleProgram());
             seed += '\0';
             seed += viewmodel::InsideCpuViewModel::exampleReads();
             return std::vector{bytesOf(seed), bytesOf("x: beq r0, r0, x\0 0 FFFFFFFF 40"sv),
                                bytesOf("addi r1, r0, 1\0w1000 1004 W1040 w 1000"sv)};
         }},
        {"predict", fuzzPredict,
         [] {
             return std::vector{withMode(0, "AX=0\nDX=0x200\nZF=zr\ncf=CY\nIP=1fh\n=5\nQQ=1"),
                                withMode(5, "X0=FFFFFFFFFFFFFFFF\nZ=1\nx8=40\n{1}{2}{99}{")};
         }},
        {"session", fuzzSession,
         [] {
             return std::vector{savedSession(Mode::X86_16), savedSession(Mode::Thumb),
                                withMode(5, "cpulab-session 1\ncpu ARM64\n| x\nprogram 00\n"
                                            "register X0 FFFFFFFFFFFFFFFFFF\nmemory 0 00\n")};
         }},
        {"explain", fuzzExplain,
         [] {
             return std::vector{
                 withMode(0, "mov word ptr es:[bx + si - 4], ax\nrep stosb\nje 0x10a\nadd al, 1"),
                 withMode(5, "ldr x0, [x1], #8\nstr w2, [sp, #-0x10]!\nb.eq #0x10\nsubs x0, x1"),
                 std::vector<std::uint8_t>{0, 0xB0, 0xFF, 0x04, 0x01, 0x89, 0x40, 0x04}};
         }},
        {"parsers", fuzzParsers,
         [] {
             return std::vector{bytesOf("4D 5A ?? 00"), bytesOf("FFFFFFFFFFFFFFFF"),
                                bytesOf("addi r1, r0, 5\nlw r2, 0(r1)\nj 0")};
         }},
    };
    return targets;
}

} // namespace cpulab::fuzz
