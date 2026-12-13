// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/inspect/Strings.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>

namespace cpulab::inspect {

namespace {
bool printable(std::uint8_t b) {
    return (b >= 0x20 && b < 0x7F) || b == '\t';
}
} // namespace

std::vector<FoundString> findStrings(const FileView& file, std::size_t minLength,
                                     std::size_t maxResults) {
    std::vector<FoundString> out;
    minLength = std::max<std::size_t>(minLength, 1);
    const auto bytes = file.bytes();
    // ASCII
    std::size_t start = 0;
    for (std::size_t i = 0; i <= bytes.size() && out.size() < maxResults; ++i) {
        if (i < bytes.size() && printable(bytes[i])) {
            continue;
        }
        if (i - start >= minLength) {
            const std::size_t shown = std::min(i - start, kMaxStringText);
            std::string text(bytes.begin() + static_cast<std::ptrdiff_t>(start),
                             bytes.begin() + static_cast<std::ptrdiff_t>(start + shown));
            if (shown < i - start) {
                text += "...";
            }
            out.push_back({start, i - start, TextEncoding::Ascii, std::move(text)});
        }
        start = i + 1;
    }
    // UTF-16 little-endian (Windows text): a printable byte followed by a zero byte.
    for (std::size_t parity = 0; parity < 2; ++parity) {
        std::size_t runStart = parity;
        std::size_t runLength = 0; // characters in the run, which may be more than text keeps
        std::string text;
        for (std::size_t i = parity; i <= bytes.size() && out.size() < maxResults; i += 2) {
            const bool ok = i + 1 < bytes.size() && printable(bytes[i]) && bytes[i + 1] == 0;
            if (ok) {
                if (runLength < kMaxStringText) {
                    text.push_back(static_cast<char>(bytes[i]));
                }
                ++runLength;
                continue;
            }
            if (runLength >= minLength) {
                if (runLength > kMaxStringText) {
                    text += "...";
                }
                out.push_back({runStart, runLength * 2, TextEncoding::Utf16Le, text});
            }
            text.clear();
            runLength = 0;
            runStart = i + 2;
        }
    }
    std::sort(out.begin(), out.end(),
              [](const FoundString& a, const FoundString& b) { return a.offset < b.offset; });
    return out;
}

Expected<BytePattern> parsePattern(std::string_view text) {
    BytePattern p;
    std::string token;
    auto flush = [&]() -> bool {
        if (token.empty()) {
            return true;
        }
        if (token == "??" || token == "?") {
            p.bytes.emplace_back(std::nullopt);
        } else if (token.size() <= 2 && std::all_of(token.begin(), token.end(), [](char c) {
                       return std::isxdigit(static_cast<unsigned char>(c)) != 0;
                   })) {
            p.bytes.emplace_back(static_cast<std::uint8_t>(std::stoul(token, nullptr, 16)));
        } else {
            return false;
        }
        token.clear();
        return true;
    };
    for (const char c : text) {
        if (c == ' ' || c == ',' || c == '\t') {
            if (!flush()) {
                return Error{"\"" + token +
                             "\" is not a hex byte. Use pairs like 4D 5A, or ?? for any byte."};
            }
        } else {
            token.push_back(c);
        }
    }
    if (!flush()) {
        return Error{"\"" + token +
                     "\" is not a hex byte. Use pairs like 4D 5A, or ?? for any byte."};
    }
    if (p.bytes.empty()) {
        return Error{"The pattern is empty."};
    }
    if (std::all_of(p.bytes.begin(), p.bytes.end(), [](const auto& b) { return !b.has_value(); })) {
        return Error{"The pattern needs at least one fixed byte."};
    }
    return p;
}

BytePattern textPattern(std::string_view text) {
    BytePattern p;
    for (const char c : text) {
        p.bytes.emplace_back(static_cast<std::uint8_t>(c));
    }
    return p;
}

std::vector<std::uint64_t> findPattern(const FileView& file, const BytePattern& pattern,
                                       std::size_t maxResults) {
    std::vector<std::uint64_t> out;
    const auto bytes = file.bytes();
    const std::size_t n = pattern.bytes.size();
    if (n == 0 || n > bytes.size()) {
        return out;
    }
    for (std::size_t i = 0; i + n <= bytes.size() && out.size() < maxResults; ++i) {
        bool match = true;
        for (std::size_t k = 0; k < n; ++k) {
            if (pattern.bytes[k] && *pattern.bytes[k] != bytes[i + k]) {
                match = false;
                break;
            }
        }
        if (match) {
            out.push_back(i);
        }
    }
    return out;
}

std::vector<double> blockEntropy(const FileView& file, std::size_t blockSize) {
    std::vector<double> out;
    blockSize = std::max<std::size_t>(blockSize, 16);
    const auto bytes = file.bytes();
    for (std::size_t start = 0; start < bytes.size(); start += blockSize) {
        const std::size_t len = std::min(blockSize, bytes.size() - start);
        std::array<std::size_t, 256> counts{};
        for (std::size_t i = 0; i < len; ++i) {
            ++counts.at(bytes[start + i]);
        }
        double h = 0.0;
        for (const auto c : counts) {
            if (c != 0) {
                const double p = static_cast<double>(c) / static_cast<double>(len);
                h -= p * std::log2(p);
            }
        }
        out.push_back(h);
    }
    return out;
}

std::vector<ByteDifference> compareFiles(const FileView& left, const FileView& right,
                                         std::size_t maxResults) {
    std::vector<ByteDifference> out;
    const std::size_t n = std::max(left.size(), right.size());
    for (std::size_t i = 0; i < n && out.size() < maxResults; ++i) {
        const auto a = left.u8(i);
        const auto b = right.u8(i);
        if (a != b) {
            out.push_back({i, a, b});
        }
    }
    return out;
}

} // namespace cpulab::inspect
