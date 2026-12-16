// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/inspect/Executable.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace cpulab::inspect {

namespace {

constexpr std::uint64_t kMax = std::numeric_limits<std::uint64_t>::max();

/// a + b, or kMax when it would overflow (so later bounds checks simply fail).
std::uint64_t add(std::uint64_t a, std::uint64_t b) {
    return a > kMax - b ? kMax : a + b;
}

std::string hex(std::uint64_t v) {
    static constexpr char kDigits[] = "0123456789ABCDEF";
    std::string s;
    do {
        s.insert(s.begin(), kDigits[v & 0xFU]);
        v >>= 4U;
    } while (v != 0);
    return s + "h";
}

void addRegion(ExecutableInfo& info, const FileView& file, std::uint64_t start, std::uint64_t size,
               std::string label) {
    if (size == 0 || start >= file.size()) {
        return;
    }
    const std::uint64_t end = std::min<std::uint64_t>(add(start, size), file.size());
    info.layout.push_back({start, end, std::move(label)});
}

void finishLayout(ExecutableInfo& info, const FileView& file) {
    std::sort(info.layout.begin(), info.layout.end(),
              [](const Region& a, const Region& b) { return a.start < b.start; });
    info.imageEnd = std::min<std::uint64_t>(info.imageEnd, file.size());
    if (info.imageEnd < file.size()) {
        info.overlaySize = file.size() - info.imageEnd;
        info.layout.push_back(
            {info.imageEnd, file.size(), "Overlay (extra data after the program)"});
    }
}

std::string peMachine(std::uint16_t m) {
    switch (m) {
    case 0x014C:
        return "x86 (32-bit)";
    case 0x8664:
        return "x86-64";
    case 0xAA64:
        return "ARM64";
    case 0xA641:
        return "ARM64EC";
    case 0x01C0:
        return "ARM";
    case 0x01C4:
        return "ARM Thumb-2";
    case 0x0200:
        return "Itanium";
    default:
        return "unknown (" + hex(m) + ")";
    }
}

std::string peSubsystem(std::uint16_t s) {
    switch (s) {
    case 1:
        return "Native (driver)";
    case 2:
        return "Windows GUI";
    case 3:
        return "Windows console";
    case 9:
        return "Windows CE";
    case 10:
        return "EFI application";
    case 14:
        return "Xbox";
    case 16:
        return "Windows boot application";
    default:
        return "other (" + std::to_string(s) + ")";
    }
}

std::string sectionFlags(std::uint32_t f) {
    std::string s;
    auto addFlag = [&](std::uint32_t bit, const char* text) {
        if ((f & bit) != 0) {
            s += s.empty() ? "" : ", ";
            s += text;
        }
    };
    addFlag(0x00000020U, "code");
    addFlag(0x00000040U, "initialised data");
    addFlag(0x00000080U, "uninitialised data");
    addFlag(0x20000000U, "execute");
    addFlag(0x40000000U, "read");
    addFlag(0x80000000U, "write");
    return s;
}

struct MzFieldDef {
    const char* name;
    std::uint32_t offset;
    const char* meaning;
};
constexpr std::array<MzFieldDef, 14> kMzFields{{
    {"e_magic", 0x00, "Signature \"MZ\" (Mark Zbikowski)"},
    {"e_cblp", 0x02, "Bytes used in the last 512-byte page"},
    {"e_cp", 0x04, "Number of 512-byte pages in the program"},
    {"e_crlc", 0x06, "Number of relocation entries"},
    {"e_cparhdr", 0x08, "Header size in 16-byte paragraphs"},
    {"e_minalloc", 0x0A, "Minimum extra memory (paragraphs)"},
    {"e_maxalloc", 0x0C, "Maximum extra memory (paragraphs)"},
    {"e_ss", 0x0E, "Initial SS, relative to the load segment"},
    {"e_sp", 0x10, "Initial SP"},
    {"e_csum", 0x12, "Checksum (usually 0)"},
    {"e_ip", 0x14, "Initial IP"},
    {"e_cs", 0x16, "Initial CS, relative to the load segment"},
    {"e_lfarlc", 0x18, "File offset of the relocation table"},
    {"e_ovno", 0x1A, "Overlay number"},
}};

} // namespace

std::optional<ExecutableInfo> parseMzPe(const FileView& file) {
    if (file.u16(0) != 0x5A4D) {
        return std::nullopt;
    }
    ExecutableInfo info;
    info.format = "MZ (DOS)";
    info.machine = "x86 (16-bit real mode)";
    MzInfo mz;
    for (const auto& d : kMzFields) {
        const auto v = file.u16(d.offset);
        if (!v) {
            info.problems.push_back("The DOS header is cut short; the file ends at " +
                                    hex(file.size()) + ".");
            break;
        }
        mz.fields.push_back({d.name, d.offset, 2, *v, d.meaning});
    }
    const auto lastPage = file.u16(0x02).value_or(0);
    const auto pages = file.u16(0x04).value_or(0);
    const auto headerParas = file.u16(0x08).value_or(0);
    mz.headerBytes = static_cast<std::uint32_t>(headerParas) * 16U;
    mz.loadEnd = pages == 0
                     ? 0
                     : (lastPage == 0 ? static_cast<std::uint32_t>(pages) * 512U
                                      : static_cast<std::uint32_t>(pages - 1) * 512U + lastPage);
    mz.initialIp = file.u16(0x14).value_or(0);
    mz.initialCs = file.u16(0x16).value_or(0);
    mz.entryFileOffset =
        mz.headerBytes + static_cast<std::uint32_t>(mz.initialCs) * 16U + mz.initialIp;
    info.entryPoint = (static_cast<std::uint64_t>(mz.initialCs) << 16U) | mz.initialIp;
    if (mz.entryFileOffset < file.size()) {
        info.entryFileOffset = mz.entryFileOffset;
    }
    if (mz.loadEnd > file.size()) {
        info.problems.push_back("The DOS header says the program is " + hex(mz.loadEnd) +
                                " bytes, but the file has only " + hex(file.size()) + ".");
    }
    info.imageEnd = std::max<std::uint64_t>(mz.loadEnd, mz.headerBytes);
    addRegion(info, file, 0,
              std::min<std::uint64_t>(mz.headerBytes == 0 ? 0x40 : mz.headerBytes, file.size()),
              "DOS header");

    const auto lfanew = file.u32(0x3C);
    const bool hasPe = lfanew && *lfanew >= 0x40 && file.u32(*lfanew) == 0x00004550U;
    if (!hasPe) {
        addRegion(info, file, mz.headerBytes,
                  mz.loadEnd > mz.headerBytes ? mz.loadEnd - mz.headerBytes : 0,
                  "DOS program code and data");
        info.mz = std::move(mz);
        finishLayout(info, file);
        return info;
    }

    // ---- PE ----
    mz.peOffset = *lfanew;
    mz.fields.push_back({"e_lfanew", 0x3C, 4, *lfanew, "File offset of the PE header"});
    info.layout.clear();
    addRegion(info, file, 0, 0x40, "DOS header");
    addRegion(info, file, 0x40, *lfanew - 0x40,
              "DOS stub (\"This program cannot be run in DOS mode\")");
    const std::uint64_t coff = add(*lfanew, 4);
    const auto machine = file.u16(coff);
    const auto sectionCount = file.u16(coff + 2);
    const auto timestamp = file.u32(coff + 4);
    const auto optionalSize = file.u16(coff + 16);
    const auto characteristics = file.u16(coff + 18);
    if (!machine || !sectionCount || !optionalSize || !characteristics) {
        info.problems.push_back("The PE header is cut short.");
        info.mz = std::move(mz);
        finishLayout(info, file);
        return info;
    }
    info.machine = peMachine(*machine);
    info.headerFields.push_back({"Machine", coff, 2, *machine, info.machine});
    info.headerFields.push_back(
        {"NumberOfSections", coff + 2, 2, *sectionCount, "Sections in the table"});
    info.headerFields.push_back({"TimeDateStamp", coff + 4, 4, timestamp.value_or(0),
                                 "When it was linked (seconds since 1970, may be a hash)"});
    info.headerFields.push_back({"SizeOfOptionalHeader", coff + 16, 2, *optionalSize, ""});
    info.headerFields.push_back({"Characteristics", coff + 18, 2, *characteristics,
                                 (*characteristics & 0x2000U) != 0 ? "DLL" : "Program (EXE)"});

    const std::uint64_t opt = add(coff, 20);
    const auto magic = file.u16(opt);
    const bool pe32plus = magic == 0x20B;
    if (magic != 0x10B && magic != 0x20B) {
        info.problems.push_back("The optional header has an unknown magic value.");
    }
    info.format = pe32plus ? "PE32+ (64-bit)" : "PE32 (32-bit)";
    const auto entry = file.u32(opt + 16);
    info.entryPoint = entry.value_or(0);
    info.imageBase = pe32plus ? file.u64(opt + 24).value_or(0) : file.u32(opt + 28).value_or(0);
    const auto sizeOfHeaders = file.u32(opt + 60).value_or(0);
    const auto subsystem = file.u16(opt + 68);
    if (subsystem) {
        info.subsystem = peSubsystem(*subsystem);
    }
    info.headerFields.push_back({"Magic", opt, 2, magic.value_or(0), info.format});
    info.headerFields.push_back({"AddressOfEntryPoint", opt + 16, 4, info.entryPoint,
                                 "Where execution starts (relative to ImageBase)"});
    info.headerFields.push_back({"ImageBase", pe32plus ? opt + 24 : opt + 28, pe32plus ? 8U : 4U,
                                 info.imageBase, "Preferred load address in memory"});
    info.headerFields.push_back(
        {"SizeOfHeaders", opt + 60, 4, sizeOfHeaders, "Headers rounded up"});
    info.headerFields.push_back({"Subsystem", opt + 68, 2, subsystem.value_or(0), info.subsystem});

    const std::uint64_t sectionTable = add(opt, *optionalSize);
    addRegion(info, file, *lfanew, sectionTable - *lfanew, "PE header and optional header");
    std::uint16_t count = *sectionCount;
    if (count > 96) {
        info.problems.push_back("The header lists " + std::to_string(count) +
                                " sections; Windows allows at most 96. Showing 96.");
        count = 96;
    }
    addRegion(info, file, sectionTable, static_cast<std::uint64_t>(count) * 40U, "Section table");
    info.imageEnd = std::max<std::uint64_t>(
        sizeOfHeaders, add(sectionTable, static_cast<std::uint64_t>(count) * 40U));
    for (std::uint16_t i = 0; i < count; ++i) {
        const std::uint64_t at = add(sectionTable, static_cast<std::uint64_t>(i) * 40U);
        if (!file.contains(at, 40)) {
            info.problems.push_back("The section table is cut short after " + std::to_string(i) +
                                    " sections.");
            break;
        }
        Section s;
        s.name = file.cString(at, 8);
        s.virtualSize = file.u32(at + 8).value_or(0);
        s.virtualAddress = file.u32(at + 12).value_or(0);
        s.fileSize = file.u32(at + 16).value_or(0);
        s.fileOffset = file.u32(at + 20).value_or(0);
        s.flags = file.u32(at + 36).value_or(0);
        s.flagText = sectionFlags(static_cast<std::uint32_t>(s.flags));
        if (s.fileSize != 0) {
            const std::uint64_t end = add(s.fileOffset, s.fileSize);
            if (end > file.size()) {
                info.problems.push_back("Section " + s.name + " should end at " + hex(end) +
                                        ", past the end of the file (" + hex(file.size()) + ").");
            }
            addRegion(info, file, s.fileOffset, s.fileSize, "Section " + s.name);
            info.imageEnd = std::max(info.imageEnd, end);
        }
        if (info.entryPoint >= s.virtualAddress &&
            info.entryPoint < add(s.virtualAddress, std::max(s.virtualSize, s.fileSize))) {
            const std::uint64_t off = add(s.fileOffset, info.entryPoint - s.virtualAddress);
            if (off < file.size()) {
                info.entryFileOffset = off;
            }
        }
        info.sections.push_back(std::move(s));
    }
    if (!info.entryFileOffset && info.entryPoint < sizeOfHeaders && info.entryPoint < file.size()) {
        info.entryFileOffset = info.entryPoint;
    }
    // The digital signature (security directory) uses a file offset and sits at the end.
    const std::uint64_t dirs = add(opt, pe32plus ? 112U : 96U);
    const auto dirCount = file.u32(add(opt, pe32plus ? 108U : 92U)).value_or(0);
    if (dirCount > 4) {
        const auto certOffset = file.u32(add(dirs, 4 * 8));
        const auto certSize = file.u32(add(dirs, 4 * 8 + 4));
        if (certOffset && certSize && *certOffset != 0 && *certSize != 0) {
            addRegion(info, file, *certOffset, *certSize, "Digital signature (Authenticode)");
            info.imageEnd = std::max<std::uint64_t>(info.imageEnd, add(*certOffset, *certSize));
        }
    }
    info.mz = std::move(mz);
    finishLayout(info, file);
    return info;
}

std::optional<ExecutableInfo> parseElf(const FileView& file) {
    if (file.u32(0, true) != 0x7F454C46U) {
        return std::nullopt;
    }
    ExecutableInfo info;
    const auto cls = file.u8(4).value_or(0);
    const auto data = file.u8(5).value_or(0);
    if ((cls != 1 && cls != 2) || (data != 1 && data != 2)) {
        info.format = "ELF (damaged identification)";
        info.problems.push_back("Byte 4 (class) or byte 5 (endianness) has an invalid value.");
        return info;
    }
    const bool is64 = cls == 2;
    const bool be = data == 2;
    info.format = is64 ? "ELF64" : "ELF32";
    const auto type = file.u16(16, be).value_or(0);
    const auto machine = file.u16(18, be).value_or(0);
    switch (machine) {
    case 0x03:
        info.machine = "x86 (32-bit)";
        break;
    case 0x3E:
        info.machine = "x86-64";
        break;
    case 0x28:
        info.machine = "ARM";
        break;
    case 0xB7:
        info.machine = "ARM64 (AArch64)";
        break;
    case 0xF3:
        info.machine = "RISC-V";
        break;
    case 0x08:
        info.machine = "MIPS";
        break;
    default:
        info.machine = "unknown (" + hex(machine) + ")";
        break;
    }
    switch (type) {
    case 1:
        info.subsystem = "Relocatable object (.o)";
        break;
    case 2:
        info.subsystem = "Executable";
        break;
    case 3:
        info.subsystem = "Shared library or position-independent executable";
        break;
    case 4:
        info.subsystem = "Core dump";
        break;
    default:
        info.subsystem = "other (" + std::to_string(type) + ")";
        break;
    }
    auto word = [&](std::uint64_t off) -> std::uint64_t {
        return is64 ? file.u64(off, be).value_or(0) : file.u32(off, be).value_or(0);
    };
    info.entryPoint = word(24);
    const std::uint64_t phoff = word(is64 ? 32 : 28);
    const std::uint64_t shoff = word(is64 ? 40 : 32);
    const std::uint16_t ehsize = file.u16(is64 ? 52 : 40, be).value_or(0);
    const std::uint16_t phentsize = file.u16(is64 ? 54 : 42, be).value_or(0);
    std::uint16_t phnum = file.u16(is64 ? 56 : 44, be).value_or(0);
    const std::uint16_t shentsize = file.u16(is64 ? 58 : 46, be).value_or(0);
    std::uint16_t shnum = file.u16(is64 ? 60 : 48, be).value_or(0);
    const std::uint16_t shstrndx = file.u16(is64 ? 62 : 50, be).value_or(0);
    info.headerFields = {
        {"e_type", 16, 2, type, info.subsystem},
        {"e_machine", 18, 2, machine, info.machine},
        {"e_entry", 24, is64 ? 8U : 4U, info.entryPoint,
         "Where execution starts (virtual address)"},
        {"e_phoff", is64 ? 32U : 28U, is64 ? 8U : 4U, phoff, "File offset of the program headers"},
        {"e_shoff", is64 ? 40U : 32U, is64 ? 8U : 4U, shoff, "File offset of the section headers"},
        {"e_phnum", is64 ? 56U : 44U, 2, phnum, "Number of program headers (segments)"},
        {"e_shnum", is64 ? 60U : 48U, 2, shnum, "Number of section headers"},
    };
    addRegion(info, file, 0, ehsize != 0 ? ehsize : (is64 ? 64U : 52U), "ELF header");
    info.imageEnd = is64 ? 64 : 52;
    const std::uint16_t phMin = is64 ? 56 : 32;
    const std::uint16_t shMin = is64 ? 64 : 40;
    if (phnum > 4096 || shnum > 4096) {
        info.problems.push_back("The header lists an unreasonable number of segments or sections.");
        phnum = std::min<std::uint16_t>(phnum, 4096);
        shnum = std::min<std::uint16_t>(shnum, 4096);
    }
    if (phnum != 0 && phentsize >= phMin) {
        addRegion(info, file, phoff, static_cast<std::uint64_t>(phnum) * phentsize,
                  "Program header table");
        info.imageEnd =
            std::max(info.imageEnd, add(phoff, static_cast<std::uint64_t>(phnum) * phentsize));
        for (std::uint16_t i = 0; i < phnum; ++i) {
            const std::uint64_t at = add(phoff, static_cast<std::uint64_t>(i) * phentsize);
            if (!file.contains(at, phMin)) {
                info.problems.push_back("The program header table is cut short.");
                break;
            }
            const auto ptype = file.u32(at, be).value_or(0);
            const std::uint64_t off = is64 ? word(at + 8) : word(at + 4);
            const std::uint64_t vaddr = is64 ? word(at + 16) : word(at + 8);
            const std::uint64_t filesz = is64 ? word(at + 32) : word(at + 16);
            info.imageEnd = std::max(info.imageEnd, add(off, filesz));
            if (ptype == 1 && info.entryPoint >= vaddr && info.entryPoint < add(vaddr, filesz)) {
                const std::uint64_t entryOff = add(off, info.entryPoint - vaddr);
                if (entryOff < file.size()) {
                    info.entryFileOffset = entryOff;
                }
            }
        }
    }
    if (shnum != 0 && shentsize >= shMin) {
        std::uint64_t strtabOffset = 0;
        if (shstrndx < shnum) {
            const std::uint64_t strHdr =
                add(shoff, static_cast<std::uint64_t>(shstrndx) * shentsize);
            strtabOffset = is64 ? word(strHdr + 24) : word(strHdr + 16);
        }
        for (std::uint16_t i = 0; i < shnum; ++i) {
            const std::uint64_t at = add(shoff, static_cast<std::uint64_t>(i) * shentsize);
            if (!file.contains(at, shMin)) {
                info.problems.push_back("The section header table is cut short.");
                break;
            }
            Section s;
            const auto nameOffset = file.u32(at, be).value_or(0);
            s.name = strtabOffset != 0 ? file.cString(add(strtabOffset, nameOffset), 64) : "";
            const auto stype = file.u32(at + 4, be).value_or(0);
            s.flags = is64 ? word(at + 8) : word(at + 8);
            s.virtualAddress = is64 ? word(at + 16) : word(at + 12);
            s.fileOffset = is64 ? word(at + 24) : word(at + 16);
            s.fileSize =
                stype == 8 ? 0 : (is64 ? word(at + 32) : word(at + 20)); // NOBITS: no file data
            s.virtualSize = is64 ? word(at + 32) : word(at + 20);
            std::string flags;
            if ((s.flags & 0x1U) != 0) {
                flags += "write";
            }
            if ((s.flags & 0x2U) != 0) {
                flags += flags.empty() ? "allocated" : ", allocated";
            }
            if ((s.flags & 0x4U) != 0) {
                flags += flags.empty() ? "execute" : ", execute";
            }
            s.flagText = flags;
            if (stype != 0 && s.fileSize != 0) {
                if (add(s.fileOffset, s.fileSize) > file.size()) {
                    info.problems.push_back("Section " + s.name +
                                            " goes past the end of the file.");
                }
                addRegion(info, file, s.fileOffset, s.fileSize,
                          "Section " + (s.name.empty() ? std::to_string(i) : s.name));
                info.imageEnd = std::max(info.imageEnd, add(s.fileOffset, s.fileSize));
            }
            if (stype != 0) {
                info.sections.push_back(std::move(s));
            }
        }
        addRegion(info, file, shoff, static_cast<std::uint64_t>(shnum) * shentsize,
                  "Section header table");
        info.imageEnd =
            std::max(info.imageEnd, add(shoff, static_cast<std::uint64_t>(shnum) * shentsize));
    }
    finishLayout(info, file);
    return info;
}

std::optional<ExecutableInfo> parseExecutable(const FileView& file) {
    if (auto pe = parseMzPe(file)) {
        return pe;
    }
    return parseElf(file);
}

} // namespace cpulab::inspect
