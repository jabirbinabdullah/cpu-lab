// SPDX-License-Identifier: GPL-2.0-only
// Finding readable text and byte patterns inside a file (F-FILE7, F-FILE8, F-FILE9).
#pragma once

#include "cpulab/core/Expected.hpp"
#include "cpulab/inspect/FileView.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cpulab::inspect {

enum class TextEncoding { Ascii, Utf16Le };

struct FoundString {
    std::uint64_t offset = 0;
    std::uint64_t byteLength = 0;
    TextEncoding encoding = TextEncoding::Ascii;
    std::string text; ///< UTF-16 text is shown as ASCII (only ASCII-range text is found)
};

/// Longest text kept for one found string; a longer run ends in "..." (byteLength stays exact),
/// so a file that is one huge run of letters cannot fill memory or freeze the list.
inline constexpr std::size_t kMaxStringText = 1024;

/// Runs of printable characters at least `minLength` long, in ASCII and UTF-16LE.
[[nodiscard]] std::vector<FoundString> findStrings(const FileView& file, std::size_t minLength = 4,
                                                   std::size_t maxResults = 100'000);

/// A byte pattern such as "4D 5A ?? 00", where ?? matches any byte.
struct BytePattern {
    std::vector<std::optional<std::uint8_t>> bytes;
};
[[nodiscard]] Expected<BytePattern> parsePattern(std::string_view text);
[[nodiscard]] BytePattern textPattern(std::string_view text);
[[nodiscard]] std::vector<std::uint64_t>
findPattern(const FileView& file, const BytePattern& pattern, std::size_t maxResults = 10'000);

/// Shannon entropy of each block, from 0 (all the same byte) to 8 (looks random:
/// compressed or encrypted data).
[[nodiscard]] std::vector<double> blockEntropy(const FileView& file, std::size_t blockSize = 256);

/// Differences between two files (F-FILE9 compare).
struct ByteDifference {
    std::uint64_t offset = 0;
    std::optional<std::uint8_t> left;
    std::optional<std::uint8_t> right;
};
[[nodiscard]] std::vector<ByteDifference> compareFiles(const FileView& left, const FileView& right,
                                                       std::size_t maxResults = 10'000);

} // namespace cpulab::inspect
