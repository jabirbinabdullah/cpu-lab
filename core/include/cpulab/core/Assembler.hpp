// SPDX-License-Identifier: GPL-2.0-only
// Turns assembly text into machine code (DEBUG command A), using Keystone.
#pragma once

#include "cpulab/core/Expected.hpp"
#include "cpulab/core/Types.hpp"

#include <memory>
#include <string_view>

namespace cpulab {

struct AssembleOptions {
    /// DEBUG.COM reads every number as hexadecimal ("MOV AX,1234" means 1234h).
    bool hexNumbersByDefault = false;
};

class Assembler {
  public:
    explicit Assembler(Mode mode, AssembleOptions options = {});
    ~Assembler();
    Assembler(const Assembler&) = delete;
    Assembler& operator=(const Assembler&) = delete;
    Assembler(Assembler&&) noexcept;
    Assembler& operator=(Assembler&&) noexcept;

    /// Assembles one or more instructions (separated by ';' or new lines) placed at `address`.
    [[nodiscard]] Expected<Bytes> assemble(std::string_view text, Address address = 0) const;
    [[nodiscard]] Mode mode() const noexcept { return mode_; }

  private:
    struct Impl;
    Mode mode_;
    std::unique_ptr<Impl> impl_;
};

} // namespace cpulab
