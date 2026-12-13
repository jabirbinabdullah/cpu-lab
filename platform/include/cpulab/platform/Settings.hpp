// SPDX-License-Identifier: GPL-2.0-only
// App settings kept in a small text file (one "key=value" per line), so they survive restarts
// and the app works without an installer.
#pragma once

#include "cpulab/core/Expected.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace cpulab::platform {

class Settings {
  public:
    /// %LOCALAPPDATA%\CPU Lab\settings.ini on Windows, ~/.config/cpu-lab/settings.ini elsewhere.
    [[nodiscard]] static std::filesystem::path defaultPath();
    /// A missing or unreadable file gives empty settings, never an error.
    [[nodiscard]] static Settings load(const std::filesystem::path& path);
    /// Writes to a temporary file first, so a crash never leaves half a file.
    [[nodiscard]] Status save(const std::filesystem::path& path) const;

    [[nodiscard]] std::string get(std::string_view key, std::string_view fallback = {}) const;
    void set(std::string_view key, std::string_view value);

  private:
    std::map<std::string, std::string, std::less<>> values_;
};

} // namespace cpulab::platform
