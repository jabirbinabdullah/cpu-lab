// SPDX-License-Identifier: GPL-2.0-only
// The sandbox CPU (DEBUG commands R, T, P, G, D, E, F, M, L): runs code inside the
// Unicorn emulator, never on the real processor (safety rule S1).
#pragma once

#include "cpulab/core/Expected.hpp"
#include "cpulab/core/RegisterSet.hpp"
#include "cpulab/core/Types.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cpulab {

struct RegisterChange {
    std::string name;
    std::uint64_t before = 0;
    std::uint64_t after = 0;
};

struct MemoryChange {
    Address address = 0;
    Bytes before;
    Bytes after;
};

/// What one step (or one run) changed. Kept so the step can be undone (F-HIST).
struct StepRecord {
    Address startPc = 0;
    std::uint64_t instructions = 0;
    std::vector<RegisterChange> registers;
    std::vector<MemoryChange> memory;
    /// False when the step changed more memory than the sandbox keeps for undo (S3).
    bool undoable = true;
};

enum class StopReason { Completed, Breakpoint, Limit, Exited, Fault };

struct RunResult {
    StopReason reason = StopReason::Completed;
    std::uint64_t executed = 0;
    std::string message;
};

struct MachineOptions {
    /// Run stops after this many instructions, so a runaway loop cannot hang the app (S3).
    std::uint64_t defaultRunLimit = 1'000'000;
    std::size_t historyLimit = 10'000;
    /// Most text a program may print before it is stopped (S3: no runaway memory use).
    std::size_t consoleLimit = 1U << 20U;
    /// Most memory the undo history of one step or run may use; a bigger run cannot be undone.
    std::size_t recordByteLimit = 32U << 20U;
    /// Most memory the whole undo history may use; the oldest steps are dropped first.
    std::size_t historyByteLimit = 64U << 20U;
};

/// Fixed memory layout. x86-16 uses the 1 MB real-mode space; other modes use a flat area.
struct MemoryLayout {
    static constexpr std::uint16_t kDosSegment = 0x075A; ///< where DEBUG.COM usually loads programs
    static constexpr Address kFlatBase = 0x1000;
    static constexpr Address kFlatSize = 0x0100'0000 - kFlatBase; ///< up to 16 MB
    static constexpr Address kFlatCode = 0x0010'0000;
    static constexpr Address kFlatStackTop = 0x00FF'F000;
    [[nodiscard]] static constexpr Address linear(std::uint16_t segment, std::uint16_t offset) {
        return (static_cast<Address>(segment) << 4U) + offset;
    }
};

class Machine {
  public:
    static Expected<std::unique_ptr<Machine>> create(Mode mode, MachineOptions options = {});
    ~Machine();
    Machine(const Machine&) = delete;
    Machine& operator=(const Machine&) = delete;
    Machine(Machine&&) = delete;
    Machine& operator=(Machine&&) = delete;

    [[nodiscard]] Mode mode() const noexcept;

    // Registers -------------------------------------------------------------
    [[nodiscard]] RegisterSet registers() const;
    Status setRegister(std::string_view name, std::uint64_t value);
    /// The address of the next instruction. On x86-16 this is the linear address CS*16+IP.
    [[nodiscard]] Address pc() const;
    Status setPc(Address address);

    // Memory (addresses are linear) -------------------------------------------
    [[nodiscard]] Expected<Bytes> readMemory(Address address, std::size_t size) const;
    Status writeMemory(Address address, std::span<const std::uint8_t> bytes);

    // Running -----------------------------------------------------------------
    /// Executes one instruction (DEBUG T).
    Expected<StepRecord> step();
    /// Runs until a breakpoint, an exit, a fault or the instruction limit (DEBUG G).
    RunResult run(std::uint64_t limit = 0);
    /// Undoes the most recent step or run (F-HIST). Returns false when there is nothing to undo.
    bool undo();
    [[nodiscard]] std::size_t historySize() const noexcept;
    [[nodiscard]] const StepRecord* lastStep() const noexcept;

    void addBreakpoint(Address address);
    void removeBreakpoint(Address address);
    void clearBreakpoints();
    [[nodiscard]] std::vector<Address> breakpoints() const;

    // Programs ----------------------------------------------------------------
    /// Loads a program the way DEBUG.COM loads a .COM file (x86-16: CS:0100, CX = size).
    /// In other modes the bytes go to MemoryLayout::kFlatCode and PC points there.
    Status loadProgram(std::span<const std::uint8_t> bytes);
    /// Restores the starting registers and clears history, keeping memory.
    void resetRegisters();

    /// Text the program printed through DOS or Linux-style system calls (console panel).
    [[nodiscard]] std::string takeConsoleOutput();
    [[nodiscard]] bool exited() const noexcept;
    [[nodiscard]] int exitCode() const noexcept;

  private:
    struct Impl;
    explicit Machine(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

} // namespace cpulab
