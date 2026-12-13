// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/platform/Settings.hpp"

#include <cstdlib>
#include <fstream>
#include <system_error>

namespace cpulab::platform {

namespace {

std::string clean(std::string_view text) {
    std::string out;
    for (const char c : text) {
        if (c != '\n' && c != '\r') {
            out += c;
        }
    }
    return out;
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) {
        s.remove_suffix(1);
    }
    return s;
}

} // namespace

std::filesystem::path Settings::defaultPath() {
#if defined(_WIN32)
    // _wdupenv_s avoids the unsafe getenv warning and keeps non-ASCII user names intact.
    wchar_t* value = nullptr;
    std::size_t length = 0;
    std::filesystem::path base;
    if (_wdupenv_s(&value, &length, L"LOCALAPPDATA") == 0 && value != nullptr) {
        base = value;
    }
    std::free(value);
    if (base.empty()) {
        base = std::filesystem::temp_directory_path();
    }
    return base / L"CPU Lab" / L"settings.ini";
#else
    std::filesystem::path base;
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg != nullptr && *xdg != '\0') {
        base = xdg;
    } else if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0') {
        base = std::filesystem::path(home) / ".config";
    } else {
        base = std::filesystem::temp_directory_path();
    }
    return base / "cpu-lab" / "settings.ini";
#endif
}

Settings Settings::load(const std::filesystem::path& path) {
    Settings settings;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        const std::string_view view = trim(line);
        if (view.empty() || view.front() == '#' || view.front() == ';') {
            continue;
        }
        const auto eq = view.find('=');
        if (eq == std::string_view::npos) {
            continue;
        }
        settings.values_[std::string(trim(view.substr(0, eq)))] =
            std::string(trim(view.substr(eq + 1)));
    }
    return settings;
}

Status Settings::save(const std::filesystem::path& path) const {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    auto temp = path;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::trunc);
        if (!out) {
            return Error{"Cannot write the settings file."};
        }
        out << "# CPU Lab settings\n";
        for (const auto& [key, value] : values_) {
            out << key << '=' << value << '\n';
        }
        if (!out.flush()) {
            return Error{"Cannot write the settings file."};
        }
    }
    std::filesystem::rename(temp, path, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        return Error{"Cannot save the settings file."};
    }
    return {};
}

std::string Settings::get(std::string_view key, std::string_view fallback) const {
    const auto it = values_.find(key);
    return it == values_.end() ? std::string(fallback) : it->second;
}

void Settings::set(std::string_view key, std::string_view value) {
    values_[clean(key)] = clean(value);
}

} // namespace cpulab::platform
