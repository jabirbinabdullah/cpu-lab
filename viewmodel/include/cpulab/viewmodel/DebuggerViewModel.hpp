// SPDX-License-Identifier: GPL-2.0-only
// The data behind the Debugger workspace (requirements F-REG, F-ANAT, F-CLS, F-MEM).
//
// Every panel asks this class for plain rows of text. The rows already say what changed in the
// last step, so the Windows screens only draw them. Nothing here depends on Windows, which is
// why it is tested on every platform.
#pragma once

#include "cpulab/core/Disassembler.hpp"
#include "cpulab/core/Expected.hpp"
#include "cpulab/core/Machine.hpp"
#include "cpulab/core/Types.hpp"
#include "cpulab/viewmodel/Explain.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cpulab {
class DebugConsole;
}

namespace cpulab::viewmodel {

struct RegisterRow {
    std::string name;
    std::string value; ///< hex, padded to the register's width
    unsigned bits = 0;
    bool changed = false; ///< changed by the last action, so the screen highlights it
};

struct FlagRow {
    std::string symbol;
    std::string name;
    std::string meaning;
    std::string debugText; ///< "ZR"/"NZ" style text (x86 only)
    bool set = false;
    bool changed = false;
};

struct CodeRow {
    Address address = 0;
    std::string addressText;
    std::string bytesText;
    std::string text;
    bool current = false;    ///< the next instruction to run
    bool breakpoint = false; ///< a breakpoint is set here
    bool branch = false;     ///< jump, call or return
};

struct MemoryRow {
    Address address = 0;
    std::string addressText;
    std::vector<std::string> cells; ///< 16 two-digit hex cells ("??" when unreadable)
    std::vector<bool> changed;      ///< one flag per cell
    std::string ascii;
};

struct StackRow {
    std::string addressText;
    std::string valueText;
    bool top = false;
};

struct AnatomyRow {
    std::string name;
    std::string bytes;
    std::string explanation;
};

struct ActionResult {
    bool ok = true;
    std::string message; ///< one plain sentence for the status bar
};

class DebuggerViewModel {
  public:
    static Expected<std::unique_ptr<DebuggerViewModel>> create(Mode mode);
    ~DebuggerViewModel();
    DebuggerViewModel(const DebuggerViewModel&) = delete;
    DebuggerViewModel& operator=(const DebuggerViewModel&) = delete;
    DebuggerViewModel(DebuggerViewModel&&) = delete;
    DebuggerViewModel& operator=(DebuggerViewModel&&) = delete;

    /// A short "Hello, world!" program for each mode, used as the starting example.
    [[nodiscard]] static std::string sampleProgram(Mode mode);
    /// Where programs are loaded in this mode.
    [[nodiscard]] static Address programStart(Mode mode);

    [[nodiscard]] Mode mode() const noexcept { return mode_; }
    /// Switches the CPU and loads that CPU's sample program.
    ActionResult setMode(Mode mode);

    /// Assembles the source text (labels and .ascii data allowed) and loads it.
    ActionResult loadSource(std::string_view source);
    /// Loads raw machine code, for example a .COM file.
    ActionResult loadBinary(std::span<const std::uint8_t> bytes);
    /// Starts the current program again from the beginning.
    ActionResult reset();
    [[nodiscard]] const std::string& source() const noexcept { return source_; }
    [[nodiscard]] const std::vector<std::uint8_t>& programBytes() const noexcept {
        return program_;
    }

    ActionResult step();
    ActionResult run();
    ActionResult stepBack();
    [[nodiscard]] bool canStepBack() const;
    [[nodiscard]] bool finished() const;

    void toggleBreakpoint(Address address);
    [[nodiscard]] std::vector<Address> breakpoints() const;

    [[nodiscard]] std::vector<RegisterRow> registers() const;
    [[nodiscard]] std::vector<FlagRow> flags() const;
    [[nodiscard]] std::string flagsLine() const; ///< the DEBUG "NV UP EI PL NZ ..." line (x86)
    /// The program's instructions, plus the area around the current instruction if it has left
    /// the program.
    [[nodiscard]] std::vector<CodeRow> code(std::size_t maxRows = 64) const;
    [[nodiscard]] std::vector<MemoryRow> memory(Address start, std::size_t rows = 8) const;
    [[nodiscard]] std::vector<StackRow> stack(std::size_t rows = 8) const;
    /// How the next instruction is encoded, byte by byte.
    [[nodiscard]] std::vector<AnatomyRow> anatomy() const;
    [[nodiscard]] Address pc() const;

    /// Runs one classic DEBUG command (R, D, U, T, A, ...). Returns its printed text.
    std::string console(std::string_view line);
    /// What the console shows before the next line: "-", ":" after "R AX", or an address
    /// such as "075A:0103 " while assembling with A.
    [[nodiscard]] std::string consolePrompt() const;
    /// Everything the program printed since it was loaded.
    /// The program in memory (loaded, or typed with A) written out as source text.
    [[nodiscard]] Expected<std::string> sourceFromMemory() const;
    /// What to type next in the DEBUG console.
    [[nodiscard]] std::string consoleHint() const;
    /// What an empty Source box says. Its lines are short, since the box does not wrap.
    [[nodiscard]] static std::string sourceHint();
    /// The whole session as readable text (F-CLS2): CPU, source, program bytes, registers,
    /// breakpoints and every byte of memory that differs from a freshly loaded program.
    /// Undo history and printed output are not kept.
    [[nodiscard]] Expected<std::string> saveSession() const;
    /// Opens a saved session, switching the CPU if needed. A damaged file changes nothing.
    ActionResult openSession(std::string_view text);
    /// What the screen shows (registers, flags, code, memory from `memoryStart`, stack, output)
    /// as plain text for a lab report (F-CLS3).
    [[nodiscard]] std::string exportText(Address memoryStart) const;
    /// Plain words for the next instruction, the memory it uses, and why the last single step
    /// left each flag as it is (F-EXPL). After Run, Back or a console command there is no
    /// last step to explain until the next Step.
    [[nodiscard]] Explanation explanation() const;

    [[nodiscard]] const std::string& programOutput() const noexcept { return output_; }
    [[nodiscard]] std::uint64_t instructionsRun() const noexcept { return instructions_; }
    [[nodiscard]] const std::string& status() const noexcept { return status_; }

  private:
    explicit DebuggerViewModel(Mode mode);
    ActionResult rebuild(); ///< fresh machine with the current program
    void beforeAction();
    void afterAction(bool fromStepRecord);
    ActionResult finish(ActionResult result);
    struct SessionData;
    ActionResult applySession(const SessionData& data);

    Mode mode_;
    std::unique_ptr<Machine> machine_;
    std::unique_ptr<DebugConsole> console_;
    Disassembler disassembler_;
    std::string source_;
    std::vector<std::uint8_t> program_;
    std::vector<Address> savedBreakpoints_;
    std::optional<RegisterSet> previous_;
    std::set<Address> changedMemory_;
    struct LastStep {
        Address pc = 0;
        RegisterSet before;
        std::vector<MemoryChange> memory;
    };
    std::optional<LastStep> lastStep_; ///< the last single Step, for the flag reasons
    [[nodiscard]] bool nothingToRun() const;

    std::string output_;
    bool outputDropped_ = false; ///< the last action printed more than output_ can hold
    std::string status_;
    std::uint64_t instructions_ = 0;
};

} // namespace cpulab::viewmodel
