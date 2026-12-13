// SPDX-License-Identifier: GPL-2.0-only
// Read-only, bounds-checked access to a file's bytes. Every read that would go past the
// end returns nothing instead of reading outside the buffer (rule: damaged files never crash).
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace cpulab::inspect {

/// A labelled stretch of a file: where something starts and where it ends (F-FILE5).
struct Region {
    std::uint64_t start = 0;
    std::uint64_t end = 0; ///< one past the last byte
    std::string label;
    [[nodiscard]] std::uint64_t size() const noexcept { return end > start ? end - start : 0; }
};

class FileView {
  public:
    explicit FileView(std::span<const std::uint8_t> bytes) noexcept : bytes_(bytes) {}

    [[nodiscard]] std::size_t size() const noexcept { return bytes_.size(); }
    [[nodiscard]] std::span<const std::uint8_t> bytes() const noexcept { return bytes_; }
    [[nodiscard]] bool contains(std::uint64_t offset, std::uint64_t length) const noexcept {
        return offset <= bytes_.size() && length <= bytes_.size() - offset;
    }
    [[nodiscard]] std::optional<std::uint8_t> u8(std::uint64_t offset) const noexcept;
    [[nodiscard]] std::optional<std::uint16_t> u16(std::uint64_t offset,
                                                   bool bigEndian = false) const noexcept;
    [[nodiscard]] std::optional<std::uint32_t> u32(std::uint64_t offset,
                                                   bool bigEndian = false) const noexcept;
    [[nodiscard]] std::optional<std::uint64_t> u64(std::uint64_t offset,
                                                   bool bigEndian = false) const noexcept;
    /// The bytes [offset, offset+length), or an empty span if that is outside the file.
    [[nodiscard]] std::span<const std::uint8_t> slice(std::uint64_t offset,
                                                      std::uint64_t length) const noexcept;
    /// Text up to the first zero byte, at most maxLength bytes.
    [[nodiscard]] std::string cString(std::uint64_t offset, std::size_t maxLength) const;

  private:
    [[nodiscard]] std::optional<std::uint64_t> read(std::uint64_t offset, unsigned size,
                                                    bool bigEndian) const noexcept;
    std::span<const std::uint8_t> bytes_;
};

} // namespace cpulab::inspect
