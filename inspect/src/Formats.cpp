// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/inspect/Formats.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <string_view>
#include <utility>

namespace cpulab::inspect {

namespace {

struct Magic {
    std::string_view name;
    std::string_view bytes;
};

using namespace std::string_view_literals;

// Longer, more specific signatures first.
const std::array<Magic, 20> kMagics{{
    {"PNG image", "\x89PNG\r\n\x1a\n"sv},
    {"7-Zip archive", "7z\xBC\xAF\x27\x1C"sv},
    {"RAR archive", "Rar!\x1A\x07"sv},
    {"GIF image", "GIF8"sv},
    {"PDF document", "%PDF"sv},
    {"ELF executable (Linux)", "\x7F"
                               "ELF"sv},
    {"ZIP archive (also DOCX, XLSX, JAR, APK)", "PK\x03\x04"sv},
    {"Java class file", "\xCA\xFE\xBA\xBE"sv},
    {"Mach-O executable (macOS, 64-bit)", "\xCF\xFA\xED\xFE"sv},
    {"Mach-O executable (macOS, 32-bit)", "\xCE\xFA\xED\xFE"sv},
    {"Windows icon", "\x00\x00\x01\x00"sv},
    {"RIFF container (WAV, AVI, WebP)", "RIFF"sv},
    {"OGG media", "OggS"sv},
    {"SQLite database", "SQLite format 3\x00"sv},
    {"Microsoft Office (old .doc/.xls)", "\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1"sv},
    {"JPEG image", "\xFF\xD8\xFF"sv},
    {"GZIP compressed", "\x1F\x8B"sv},
    {"BMP image", "BM"sv},
    {"DOS/Windows executable (MZ)", "MZ"sv},
    {"Unicode text (UTF-8 with BOM)", "\xEF\xBB\xBF"sv},
}};

std::string hexOf(std::string_view bytes) {
    static constexpr char kDigits[] = "0123456789ABCDEF";
    std::string out;
    for (const char c : bytes) {
        const auto b = static_cast<unsigned char>(c);
        if (!out.empty()) {
            out.push_back(' ');
        }
        out.push_back(kDigits[b >> 4U]);
        out.push_back(kDigits[b & 0xFU]);
    }
    return out;
}

bool matchesAt(const FileView& file, std::uint64_t offset, std::string_view magic) {
    const auto s = file.slice(offset, magic.size());
    return !s.empty() && std::memcmp(s.data(), magic.data(), magic.size()) == 0;
}

/// Checks an MZ header: is there a PE header where e_lfanew points?
FormatMatch checkMz(const FileView& file, std::uint64_t offset) {
    FormatMatch m{offset, "DOS/Windows executable (MZ)", "4D 5A", Confidence::Weak,
                  "MZ signature only"};
    const auto lfanew = file.u32(offset + 0x3C);
    if (lfanew && *lfanew >= 0x40 && *lfanew < 0x10000000U &&
        matchesAt(file, offset + *lfanew, std::string_view("PE\0\0", 4))) {
        m.name = "Windows executable (PE)";
        m.confidence = Confidence::Strong;
        m.note = "e_lfanew points to a PE header at +" + std::to_string(*lfanew);
        return m;
    }
    const auto lastPage = file.u16(offset + 2);
    const auto pages = file.u16(offset + 4);
    const auto headerParas = file.u16(offset + 8);
    if (lastPage && pages && headerParas && *lastPage < 512 && *pages > 0 && *pages < 2048 &&
        *headerParas >= 2 &&
        static_cast<std::uint32_t>(*headerParas) * 16U <=
            static_cast<std::uint32_t>(*pages) * 512U) {
        m.confidence = Confidence::Strong;
        m.note = "the DOS header sizes are consistent";
    }
    return m;
}

FormatMatch checkElf(const FileView& file, std::uint64_t offset) {
    FormatMatch m{offset, "ELF executable (Linux)", "7F 45 4C 46", Confidence::Weak,
                  "ELF signature only"};
    const auto cls = file.u8(offset + 4);
    const auto data = file.u8(offset + 5);
    const auto version = file.u8(offset + 6);
    if (cls && data && version && (*cls == 1 || *cls == 2) && (*data == 1 || *data == 2) &&
        *version == 1) {
        m.confidence = Confidence::Strong;
        m.note = *cls == 1 ? "valid 32-bit ELF identification" : "valid 64-bit ELF identification";
    }
    return m;
}

} // namespace

std::vector<FormatMatch> detectFormat(const FileView& file) {
    std::vector<FormatMatch> out;
    for (const auto& magic : kMagics) {
        if (!matchesAt(file, 0, magic.bytes)) {
            continue;
        }
        if (magic.bytes == "MZ") {
            out.push_back(checkMz(file, 0));
        } else if (magic.name.starts_with("ELF")) {
            out.push_back(checkElf(file, 0));
        } else {
            out.push_back({0, std::string(magic.name), hexOf(magic.bytes),
                           magic.bytes.size() >= 4 ? Confidence::Strong : Confidence::Weak,
                           magic.bytes.size() >= 4 ? "long signature" : "short signature"});
        }
        break; // the first (most specific) match decides
    }
    return out;
}

std::vector<FormatMatch> findEmbeddedHeaders(const FileView& file, std::size_t maxResults) {
    std::vector<FormatMatch> out;
    const auto bytes = file.bytes();
    for (std::uint64_t i = 0; i < bytes.size() && out.size() < maxResults; ++i) {
        for (const auto& magic : kMagics) {
            if (magic.bytes.size() < 2 || static_cast<char>(bytes[i]) != magic.bytes[0] ||
                !matchesAt(file, i, magic.bytes)) {
                continue;
            }
            if (magic.bytes == "MZ") {
                auto m = checkMz(file, i);
                if (m.confidence == Confidence::Strong) {
                    out.push_back(std::move(m)); // a bare "MZ" is too common to report
                }
            } else if (magic.name.starts_with("ELF")) {
                if (auto m = checkElf(file, i); m.confidence == Confidence::Strong) {
                    out.push_back(std::move(m));
                }
            } else if (magic.bytes.size() >= 4 && magic.bytes[0] != '\0') {
                // Signatures that start with a zero byte (like icons) appear by chance too often.
                out.push_back({i, std::string(magic.name), hexOf(magic.bytes), Confidence::Weak,
                               "signature found inside the file"});
            }
            break;
        }
    }
    return out;
}

} // namespace cpulab::inspect
