// SPDX-License-Identifier: GPL-2.0-only
// Number helpers: hex text, DEBUG's H command, signed views (requirement F-CLS calculator).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace cpulab {

/// "1234" -> 0x1234. Accepts an optional "0x" prefix or "h" suffix. Rejects anything else.
[[nodiscard]] std::optional<std::uint64_t> parseHex(std::string_view text);
/// Upper-case hex with leading zeros, e.g. toHex(0x1A, 4) == "001A".
[[nodiscard]] std::string toHex(std::uint64_t value, unsigned digits);
/// Groups of 4 bits, e.g. toBinary(5, 8) == "0000 0101".
[[nodiscard]] std::string toBinary(std::uint64_t value, unsigned bits);
/// Interprets the low `bits` of `value` as a two's-complement signed number.
[[nodiscard]] std::int64_t toSigned(std::uint64_t value, unsigned bits);

struct HexSumDifference {
    std::uint16_t sum;
    std::uint16_t difference;
};
/// DEBUG.COM's H command: 16-bit sum and difference of two numbers.
[[nodiscard]] HexSumDifference debugHexArithmetic(std::uint16_t a, std::uint16_t b);

} // namespace cpulab
