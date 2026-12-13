// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/viewmodel/Format.hpp"

#include "cpulab/core/Machine.hpp"
#include "cpulab/core/NumberTools.hpp"

#include <array>
#include <cstdio>

namespace cpulab::viewmodel {

std::string hex(std::uint64_t value, unsigned digits) {
    static constexpr std::array<char, 16> kDigits{'0', '1', '2', '3', '4', '5', '6', '7',
                                                  '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
    std::string out(digits, '0');
    for (unsigned i = 0; i < digits; ++i) {
        out[digits - 1 - i] = kDigits[(value >> (4U * i)) & 0xFU];
        if (i >= 15) {
            break;
        }
    }
    return out;
}

std::string hexBytes(std::span<const std::uint8_t> bytes) {
    std::string out;
    out.reserve(bytes.size() * 3);
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i != 0) {
            out += ' ';
        }
        out += hex(bytes[i], 2);
    }
    return out;
}

std::string asciiColumn(std::span<const std::uint8_t> bytes) {
    std::string out;
    out.reserve(bytes.size());
    for (const auto b : bytes) {
        out += (b >= 0x20 && b < 0x7F) ? static_cast<char>(b) : '.';
    }
    return out;
}

std::string address(Mode mode, Address linear) {
    if (mode == Mode::X86_16) {
        const Address base = MemoryLayout::linear(MemoryLayout::kDosSegment, 0);
        if (linear >= base && linear - base <= 0xFFFF) {
            return hex(MemoryLayout::kDosSegment, 4) + ':' + hex(linear - base, 4);
        }
        return hex(linear >> 4U, 4) + ':' + hex(linear & 0xFU, 4);
    }
    return hex(linear, wordSize(mode) >= 8 ? 16 : 8);
}

std::string fileSize(std::uint64_t bytes) {
    std::array<char, 32> buf{};
    if (bytes < 1024) {
        std::snprintf(buf.data(), buf.size(), "%llu bytes", static_cast<unsigned long long>(bytes));
    } else if (bytes < 1024ULL * 1024ULL) {
        std::snprintf(buf.data(), buf.size(), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    } else if (bytes < 1024ULL * 1024ULL * 1024ULL) {
        std::snprintf(buf.data(), buf.size(), "%.1f MB",
                      static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else {
        std::snprintf(buf.data(), buf.size(), "%.1f GB",
                      static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    }
    return buf.data();
}

std::optional<Address> parseAddress(Mode mode, std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) {
        text.remove_suffix(1);
    }
    if (text.empty()) {
        return std::nullopt;
    }
    const auto colon = text.find(':');
    if (colon != std::string_view::npos) {
        if (mode != Mode::X86_16) {
            return std::nullopt;
        }
        const auto segment = parseHex(text.substr(0, colon));
        const auto offset = parseHex(text.substr(colon + 1));
        if (!segment || !offset || *segment > 0xFFFF || *offset > 0xFFFF) {
            return std::nullopt;
        }
        return MemoryLayout::linear(static_cast<std::uint16_t>(*segment),
                                    static_cast<std::uint16_t>(*offset));
    }
    const auto value = parseHex(text);
    if (!value) {
        return std::nullopt;
    }
    if (mode == Mode::X86_16) {
        if (*value > 0xFFFF) {
            return std::nullopt;
        }
        return MemoryLayout::linear(MemoryLayout::kDosSegment, static_cast<std::uint16_t>(*value));
    }
    if (wordSize(mode) < 8 && *value > 0xFFFFFFFFULL) {
        return std::nullopt;
    }
    return *value;
}

std::string normalizeNewlines(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            out += '\n';
            if (i + 1 < text.size() && text[i + 1] == '\n') {
                ++i;
            }
        } else {
            out += text[i];
        }
    }
    return out;
}

std::string windowsNewlines(std::string_view text) {
    const std::string clean = normalizeNewlines(text);
    std::string out;
    out.reserve(clean.size() + clean.size() / 16);
    for (const char c : clean) {
        if (c == '\n') {
            out += '\r';
        }
        out += c;
    }
    return out;
}

} // namespace cpulab::viewmodel
