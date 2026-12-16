// SPDX-License-Identifier: GPL-2.0-only
// Turns machine code back into assembly text (DEBUG command U), using Capstone.
#pragma once

#include "cpulab/core/Expected.hpp"
#include "cpulab/core/Types.hpp"

#include <memory>
#include <span>
#include <string>
#include <vector>

namespace cpulab {

struct Instruction {
    Address address = 0;
    Bytes bytes;
    std::string mnemonic;
    std::string operands;
    std::vector<std::string> regsRead;    ///< registers this instruction reads
    std::vector<std::string> regsWritten; ///< registers this instruction writes
    std::vector<std::string> groups;      ///< e.g. "jump", "call", "avx512"
    [[nodiscard]] std::string text() const {
        return operands.empty() ? mnemonic : mnemonic + ' ' + operands;
    }
    [[nodiscard]] bool isBranch() const;
};

/// One labelled piece of an instruction's encoding (requirement F-ANAT).
struct EncodingPart {
    std::string name;       ///< "Prefix", "REX", "Opcode", "ModRM", "SIB", "Displacement", ...
    std::size_t offset = 0; ///< position inside the instruction bytes
    std::size_t length = 0;
    std::string explanation; ///< short plain-language note
};

class Disassembler {
  public:
    explicit Disassembler(Mode mode);
    ~Disassembler();
    Disassembler(const Disassembler&) = delete;
    Disassembler& operator=(const Disassembler&) = delete;
    Disassembler(Disassembler&&) noexcept;
    Disassembler& operator=(Disassembler&&) noexcept;

    /// Decodes up to `maxCount` instructions (0 means all) starting at `address`.
    [[nodiscard]] std::vector<Instruction> disassemble(std::span<const std::uint8_t> code,
                                                       Address address,
                                                       std::size_t maxCount = 0) const;
    /// Decodes exactly one instruction, or reports why it could not.
    [[nodiscard]] Expected<Instruction> decodeOne(std::span<const std::uint8_t> code,
                                                  Address address) const;
    /// Splits one instruction into its encoding parts.
    [[nodiscard]] Expected<std::vector<EncodingPart>> anatomy(std::span<const std::uint8_t> code,
                                                              Address address) const;

    [[nodiscard]] Mode mode() const noexcept { return mode_; }

  private:
    struct Impl;
    Mode mode_;
    std::unique_ptr<Impl> impl_;
};

} // namespace cpulab
