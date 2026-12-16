// SPDX-License-Identifier: GPL-2.0-only
// Reads the real processor's identity and features (requirements F-CPU1..F-CPU3).
// Read-only: it asks the CPU (CPUID on x86) or Windows what is supported, nothing more.
#pragma once

#include <string>
#include <vector>

namespace cpulab::platform {

struct CpuFeature {
    std::string name;        ///< e.g. "AVX2"
    std::string group;       ///< e.g. "Vector (SIMD)"
    std::string description; ///< one plain sentence for students
    bool present = false;
};

struct CpuInfo {
    std::string architecture; ///< "x86-64", "x86", "ARM64" or "unknown"
    std::string vendor;       ///< "GenuineIntel", "AuthenticAMD", ...
    std::string brand;        ///< marketing name
    unsigned family = 0;
    unsigned model = 0;
    unsigned stepping = 0;
    unsigned logicalProcessors = 0;
    std::vector<CpuFeature> features;
    std::vector<std::string> notes;

    [[nodiscard]] bool has(const std::string& featureName) const;
};

/// Reads the processor this program is running on.
[[nodiscard]] CpuInfo readCpuInfo();

} // namespace cpulab::platform
