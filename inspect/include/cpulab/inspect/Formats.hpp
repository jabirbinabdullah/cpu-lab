// SPDX-License-Identifier: GPL-2.0-only
// Recognises file types by their first bytes ("magic numbers") and finds file headers
// hidden inside other files (F-FILE1, F-FILE2).
#pragma once

#include "cpulab/inspect/FileView.hpp"

#include <string>
#include <vector>

namespace cpulab::inspect {

enum class Confidence { Weak, Strong };

struct FormatMatch {
    std::uint64_t offset = 0;
    std::string name;      ///< e.g. "Windows executable (PE)"
    std::string signature; ///< the bytes that matched, as hex
    Confidence confidence = Confidence::Weak;
    std::string note; ///< why it is strong or weak
};

/// What the file is, judged by its first bytes. Empty if nothing is recognised.
[[nodiscard]] std::vector<FormatMatch> detectFormat(const FileView& file);

/// Every known header found anywhere in the file, for example an MZ executable
/// stored inside an installer. A match is Strong when its header checks out.
[[nodiscard]] std::vector<FormatMatch> findEmbeddedHeaders(const FileView& file,
                                                           std::size_t maxResults = 1000);

} // namespace cpulab::inspect
