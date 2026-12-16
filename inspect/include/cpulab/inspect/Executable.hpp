// SPDX-License-Identifier: GPL-2.0-only
// Parsers for DOS MZ, Windows PE and Linux ELF executables (F-FILE3..F-FILE6).
#pragma once

#include "cpulab/inspect/FileView.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cpulab::inspect {

struct Field {
    std::string name;
    std::uint64_t offset = 0;
    std::uint64_t size = 0;
    std::uint64_t value = 0;
    std::string meaning;
};

struct MzInfo {
    std::vector<Field> fields;     ///< the DOS header fields, in file order
    std::uint32_t headerBytes = 0; ///< e_cparhdr * 16
    std::uint32_t loadEnd = 0;     ///< where DOS thinks the program ends (from e_cp and e_cblp)
    std::uint16_t initialCs = 0;
    std::uint16_t initialIp = 0;
    std::uint32_t entryFileOffset = 0;
    std::uint32_t peOffset = 0; ///< e_lfanew (only meaningful for PE files)
};

struct Section {
    std::string name;
    std::uint64_t virtualAddress = 0;
    std::uint64_t virtualSize = 0;
    std::uint64_t fileOffset = 0;
    std::uint64_t fileSize = 0;
    std::uint64_t flags = 0;
    std::string flagText; ///< e.g. "code, execute, read"
};

struct ExecutableInfo {
    std::string format;           ///< "MZ (DOS)", "PE32", "PE32+", "ELF32", "ELF64"
    std::string machine;          ///< "x86", "x86-64", "ARM", "ARM64", ...
    std::uint64_t entryPoint = 0; ///< as the format stores it (RVA for PE)
    std::optional<std::uint64_t> entryFileOffset;
    std::uint64_t imageBase = 0;
    std::string subsystem;
    std::vector<Field> headerFields;
    std::vector<Section> sections;
    std::vector<Region> layout;        ///< where each part starts and ends, in file order
    std::uint64_t imageEnd = 0;        ///< where the executable's own data ends
    std::uint64_t overlaySize = 0;     ///< extra bytes after imageEnd (installers, archives)
    std::vector<std::string> problems; ///< damage found while reading, in plain words
    std::optional<MzInfo> mz;
};

/// Parses a DOS MZ executable, and the PE part if there is one.
[[nodiscard]] std::optional<ExecutableInfo> parseMzPe(const FileView& file);
/// Parses an ELF executable or library.
[[nodiscard]] std::optional<ExecutableInfo> parseElf(const FileView& file);
/// Tries every executable format.
[[nodiscard]] std::optional<ExecutableInfo> parseExecutable(const FileView& file);

} // namespace cpulab::inspect
