// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/viewmodel/CpuInfoViewModel.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace cpulab::viewmodel {

namespace {

// Checked in Phase 3 against the Unicorn 2.1.4 sandbox.
constexpr std::array<std::string_view, 9> kRuns{
    "x86-64 (long mode)", "SSE", "SSE2", "SSE3", "SSSE3", "SSE4.1", "SSE4.2", "AES-NI", "POPCNT"};
constexpr std::array<std::string_view, 7> kDecodeOnly{"AVX",      "AVX2",      "FMA3",     "F16C",
                                                      "AVX-512F", "AVX-512BW", "AVX-512VL"};

std::string sandboxNote(std::string_view name) {
    if (name == "BMI1" || std::find(kRuns.begin(), kRuns.end(), name) != kRuns.end()) {
        return "Runs in CPU Lab";
    }
    if (std::find(kDecodeOnly.begin(), kDecodeOnly.end(), name) != kDecodeOnly.end()) {
        return "Shown, not run";
    }
    return {};
}

} // namespace

CpuInfoViewModel::CpuInfoViewModel() : CpuInfoViewModel(platform::readCpuInfo()) {}

CpuInfoViewModel::CpuInfoViewModel(platform::CpuInfo info) {
    summary_.emplace_back("Processor", info.brand.empty() ? "Unknown" : info.brand);
    summary_.emplace_back("Architecture", info.architecture);
    if (!info.vendor.empty()) {
        summary_.emplace_back("Vendor", info.vendor);
    }
    if (info.family != 0 || info.model != 0) {
        summary_.emplace_back("Family / model / stepping", std::to_string(info.family) + " / " +
                                                               std::to_string(info.model) + " / " +
                                                               std::to_string(info.stepping));
    }
    if (info.logicalProcessors != 0) {
        summary_.emplace_back("Logical processors", std::to_string(info.logicalProcessors));
    }
    for (auto& f : info.features) {
        auto it = std::find_if(groups_.begin(), groups_.end(),
                               [&](const CpuFeatureGroup& g) { return g.name == f.group; });
        if (it == groups_.end()) {
            groups_.push_back({f.group, {}});
            it = std::prev(groups_.end());
        }
        it->features.push_back({f.name, f.description, f.present, sandboxNote(f.name)});
    }
    notes_ = std::move(info.notes);
}

} // namespace cpulab::viewmodel
