// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/NumberTools.hpp"

#include <cctype>

namespace cpulab {

std::optional<std::uint64_t> parseHex(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
        text.remove_suffix(1);
    }
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        text.remove_prefix(2);
    } else if (text.size() > 1 && (text.back() == 'h' || text.back() == 'H')) {
        text.remove_suffix(1);
    }
    if (text.empty() || text.size() > 16) {
        return std::nullopt;
    }
    std::uint64_t value = 0;
    for (const char c : text) {
        unsigned digit = 0;
        if (c >= '0' && c <= '9') {
            digit = static_cast<unsigned>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            digit = static_cast<unsigned>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            digit = static_cast<unsigned>(c - 'A' + 10);
        } else {
            return std::nullopt;
        }
        value = (value << 4U) | digit;
    }
    return value;
}

std::string toHex(std::uint64_t value, unsigned digits) {
    static constexpr char kDigits[] = "0123456789ABCDEF";
    std::string out;
    unsigned needed = 1;
    for (std::uint64_t v = value >> 4U; v != 0; v >>= 4U) {
        ++needed;
    }
    const unsigned count = needed > digits ? needed : digits;
    out.resize(count);
    for (unsigned i = 0; i < count; ++i) {
        out[count - 1 - i] = kDigits[(value >> (4U * i)) & 0xFU];
        if (4U * (i + 1) >= 64) {
            break;
        }
    }
    return out;
}

std::string toBinary(std::uint64_t value, unsigned bits) {
    std::string out;
    for (unsigned i = bits; i-- > 0;) {
        out.push_back(((value >> i) & 1U) != 0 ? '1' : '0');
        if (i != 0 && i % 4 == 0) {
            out.push_back(' ');
        }
    }
    return out;
}

std::int64_t toSigned(std::uint64_t value, unsigned bits) {
    if (bits == 0 || bits >= 64) {
        return static_cast<std::int64_t>(value);
    }
    const std::uint64_t mask = (std::uint64_t{1} << bits) - 1;
    value &= mask;
    const std::uint64_t sign = std::uint64_t{1} << (bits - 1);
    if ((value & sign) != 0) {
        return -static_cast<std::int64_t>((~value + 1) & mask);
    }
    return static_cast<std::int64_t>(value);
}

HexSumDifference debugHexArithmetic(std::uint16_t a, std::uint16_t b) {
    return {static_cast<std::uint16_t>(a + b), static_cast<std::uint16_t>(a - b)};
}

} // namespace cpulab
