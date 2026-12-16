// SPDX-License-Identifier: GPL-2.0-only
// Text formatting shared by every panel, so all screens write numbers the same way.
#pragma once

#include "cpulab/core/Types.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace cpulab::viewmodel {

/// Upper-case hex with leading zeros, no prefix: hex(0x2A, 4) == "002A".
[[nodiscard]] std::string hex(std::uint64_t value, unsigned digits);
/// Bytes as "B8 34 12".
[[nodiscard]] std::string hexBytes(std::span<const std::uint8_t> bytes);
/// Printable ASCII, with '.' for anything else (like DEBUG's D command).
[[nodiscard]] std::string asciiColumn(std::span<const std::uint8_t> bytes);
/// An address as the mode writes it: "075A:0100" (x86-16), "00100000" (32-bit),
/// "0000000000100000" (64-bit).
[[nodiscard]] std::string address(Mode mode, Address linear);
/// A file size in plain words: "512 bytes", "4.0 KB", "1.5 MB".
[[nodiscard]] std::string fileSize(std::uint64_t bytes);

} // namespace cpulab::viewmodel

namespace cpulab::viewmodel {

/// Reads an address the user typed. Accepts "075A:0100" (x86-16 only), "100", "0x100" and "100h".
/// In x86-16 a bare number is an offset in the program's segment, as in DEBUG ("D 100").
[[nodiscard]] std::optional<Address> parseAddress(Mode mode, std::string_view text);

/// Turns Windows ("\r\n") and old Mac ("\r") line endings into "\n". WinUI text boxes use "\r".
[[nodiscard]] std::string normalizeNewlines(std::string_view text);

/// Turns "\n" line endings into "\r\n", for files saved on Windows.
[[nodiscard]] std::string windowsNewlines(std::string_view text);

} // namespace cpulab::viewmodel
