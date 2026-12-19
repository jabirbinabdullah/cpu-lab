// SPDX-License-Identifier: GPL-2.0-only
// The classic DEBUG.COM command line (requirement F-CLS1): the same one-letter commands,
// the same output layout, working on the sandbox Machine.
#pragma once

#include "cpulab/core/Machine.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace cpulab {

class DebugConsole {
  public:
    explicit DebugConsole(Machine& machine);

    /// Runs one line typed by the user and returns the text to show.
    std::string execute(std::string_view line);
    /// The address after the highest byte written with A, E, F or M, or 0 when there is none.
    [[nodiscard]] Address writtenEnd() const noexcept { return writtenEnd_; }
    /// "-" normally; "075A:0103 " while assembling line by line after "A".
    [[nodiscard]] std::string prompt() const;
    [[nodiscard]] bool quitRequested() const noexcept { return quit_; }

  private:
    struct Location {
        std::uint16_t segment = 0;
        Address offset = 0;
    };

    std::string assembleLine(std::string_view text);
    std::string cmdAssemble(std::string_view args);
    std::string cmdUnassemble(std::string_view args);
    std::string cmdRegister(std::string_view args);
    std::string cmdTrace(std::string_view args, bool proceed);
    std::string cmdGo(std::string_view args);
    std::string cmdDump(std::string_view args);
    std::string cmdEnter(std::string_view args);
    std::string cmdFill(std::string_view args);
    std::string cmdMove(std::string_view args);
    std::string cmdCompare(std::string_view args);
    std::string cmdSearch(std::string_view args);
    std::string cmdHex(std::string_view args);
    std::string cmdBack();

    [[nodiscard]] std::string registerDump() const;
    [[nodiscard]] std::string formatLocation(const Location& loc) const;
    [[nodiscard]] Address linear(const Location& loc) const;
    [[nodiscard]] Location codeLocation() const;
    [[nodiscard]] std::uint16_t segmentRegister(std::string_view name) const;
    [[nodiscard]] std::optional<Location> parseLocation(std::string_view text,
                                                        std::string_view defaultSegment) const;
    [[nodiscard]] std::string disassembleAt(Location& loc, int count) const;

    Machine& machine_;
    bool x86_16_;
    bool quit_ = false;
    std::optional<Location> assembling_;
    void noteWrite(Address at, std::size_t size);
    Address writtenEnd_ = 0;
    /// Set after "R AX": like DEBUG.COM, the next line is the new value (empty keeps it).
    std::optional<std::string> changingRegister_;
    std::optional<Location> nextUnassemble_;
    std::optional<Location> nextDump_;
};

} // namespace cpulab
