// SPDX-License-Identifier: GPL-2.0-only
// The data behind the CPU Info page (requirements F-CPU1 to F-CPU3).
#pragma once

#include "cpulab/platform/CpuInfo.hpp"

#include <string>
#include <utility>
#include <vector>

namespace cpulab::viewmodel {

struct CpuFeatureRow {
    std::string name;
    std::string description;
    bool present = false;
    std::string sandbox; ///< "Runs in CPU Lab", "Shown, not run" or empty
};

struct CpuFeatureGroup {
    std::string name;
    std::vector<CpuFeatureRow> features;
};

class CpuInfoViewModel {
  public:
    /// Reads the real processor.
    CpuInfoViewModel();
    /// Uses given data (for tests and for showing a saved report).
    explicit CpuInfoViewModel(platform::CpuInfo info);

    [[nodiscard]] const std::vector<std::pair<std::string, std::string>>& summary() const noexcept {
        return summary_;
    }
    [[nodiscard]] const std::vector<CpuFeatureGroup>& groups() const noexcept { return groups_; }
    [[nodiscard]] const std::vector<std::string>& notes() const noexcept { return notes_; }

  private:
    std::vector<std::pair<std::string, std::string>> summary_;
    std::vector<CpuFeatureGroup> groups_;
    std::vector<std::string> notes_;
};

} // namespace cpulab::viewmodel
