// SPDX-License-Identifier: GPL-2.0-only
// Acceptance checks 5 to 8 (file inspector) and robustness against damaged files.
#include "SampleFiles.hpp"
#include "cpulab/inspect/Executable.hpp"
#include "cpulab/inspect/Formats.hpp"
#include "cpulab/inspect/Strings.hpp"

#include <gtest/gtest.h>
#include <random>

namespace cpulab::inspect {
namespace {

TEST(Formats, RecognisesCommonFiles) {
    const auto pe = samples::minimalPe64();
    auto m = detectFormat(FileView(pe));
    ASSERT_EQ(m.size(), 1U);
    EXPECT_EQ(m[0].name, "Windows executable (PE)");
    EXPECT_EQ(m[0].confidence, Confidence::Strong);

    const std::uint8_t png[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n', 0};
    EXPECT_EQ(detectFormat(FileView(png))[0].name, "PNG image");
    const std::uint8_t text[] = {'h', 'e', 'l', 'l', 'o'};
    EXPECT_TRUE(detectFormat(FileView(text)).empty());
}

TEST(Formats, FindsAnExecutableHiddenInsideAnotherFile) {
    samples::Bytes container(0x300, 0xAB);
    samples::putText(container, 0, "%PDF-1.7");
    const auto pe = samples::minimalPe64();
    container.insert(container.end(), pe.begin(), pe.end());
    const auto found = findEmbeddedHeaders(FileView(container));
    ASSERT_EQ(found.size(), 2U);
    EXPECT_EQ(found[0].name, "PDF document");
    EXPECT_EQ(found[1].offset, 0x300U);
    EXPECT_EQ(found[1].name, "Windows executable (PE)");
}

TEST(Executable, PeLayoutShowsWhereEachPartStartsAndEnds) {
    const auto bytes = samples::minimalPe64();
    const auto info = parseExecutable(FileView(bytes));
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->format, "PE32+ (64-bit)");
    EXPECT_EQ(info->machine, "x86-64");
    EXPECT_EQ(info->subsystem, "Windows console");
    EXPECT_EQ(info->entryPoint, 0x1010U);
    EXPECT_EQ(info->entryFileOffset, 0x210U);
    EXPECT_EQ(info->imageBase, 0x140000000ULL);
    ASSERT_EQ(info->sections.size(), 2U);
    EXPECT_EQ(info->sections[0].name, ".text");
    EXPECT_EQ(info->sections[0].flagText, "code, execute, read");
    EXPECT_EQ(info->imageEnd, 0x600U);
    EXPECT_EQ(info->overlaySize, 0x20U);
    ASSERT_GE(info->layout.size(), 6U);
    EXPECT_EQ(info->layout.front().label, "DOS header");
    EXPECT_EQ(info->layout.back().start, 0x600U);
    EXPECT_EQ(info->layout.back().end, 0x620U);
    EXPECT_TRUE(info->problems.empty());
}

TEST(Executable, DosExeHeaderGivesEntryAndEnd) {
    const auto bytes = samples::minimalMz();
    const auto info = parseExecutable(FileView(bytes));
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->format, "MZ (DOS)");
    ASSERT_TRUE(info->mz.has_value());
    EXPECT_EQ(info->mz->headerBytes, 0x20U);
    EXPECT_EQ(info->mz->loadEnd, 0x60U);
    EXPECT_EQ(info->entryFileOffset, 0x30U);
    EXPECT_EQ(info->overlaySize, 0U);
}

TEST(Executable, ElfEntryPointMapsToFileOffset) {
    const auto bytes = samples::minimalElf64();
    const auto info = parseExecutable(FileView(bytes));
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->format, "ELF64");
    EXPECT_EQ(info->machine, "x86-64");
    EXPECT_EQ(info->entryFileOffset, 0x78U);
}

TEST(Executable, NamesEveryKnownMachineAndSubsystem) {
    struct Name {
        std::uint16_t code;
        const char* text;
    };
    for (const auto& [code, text] :
         {Name{0x014C, "x86 (32-bit)"}, Name{0x8664, "x86-64"}, Name{0xAA64, "ARM64"},
          Name{0xA641, "ARM64EC"}, Name{0x01C0, "ARM"}, Name{0x01C4, "ARM Thumb-2"},
          Name{0x0200, "Itanium"}, Name{0x1234, "unknown (1234h)"}}) {
        auto bytes = samples::minimalPe64();
        samples::put16(bytes, 0x84, code);
        const auto info = parseExecutable(FileView(bytes));
        ASSERT_TRUE(info.has_value());
        EXPECT_EQ(info->machine, text);
    }
    for (const auto& [code, text] :
         {Name{1, "Native (driver)"}, Name{2, "Windows GUI"}, Name{3, "Windows console"},
          Name{9, "Windows CE"}, Name{10, "EFI application"}, Name{14, "Xbox"},
          Name{16, "Windows boot application"}, Name{99, "other (99)"}}) {
        auto bytes = samples::minimalPe64();
        samples::put16(bytes, 0x84 + 20 + 68, code);
        const auto info = parseExecutable(FileView(bytes));
        ASSERT_TRUE(info.has_value());
        EXPECT_EQ(info->subsystem, text);
    }
    for (const auto& [code, text] :
         {Name{0x03, "x86 (32-bit)"}, Name{0x3E, "x86-64"}, Name{0x28, "ARM"},
          Name{0xB7, "ARM64 (AArch64)"}, Name{0xF3, "RISC-V"}, Name{0x08, "MIPS"}}) {
        auto bytes = samples::minimalElf64();
        samples::put16(bytes, 18, code);
        const auto info = parseExecutable(FileView(bytes));
        ASSERT_TRUE(info.has_value());
        EXPECT_EQ(info->machine, text);
    }
    for (const auto& [code, text] : {Name{1, "Relocatable object (.o)"},
                                     Name{3, "Shared library or position-independent executable"},
                                     Name{4, "Core dump"}, Name{7, "other (7)"}}) {
        auto bytes = samples::minimalElf64();
        samples::put16(bytes, 16, code);
        const auto info = parseExecutable(FileView(bytes));
        ASSERT_TRUE(info.has_value());
        EXPECT_EQ(info->subsystem, text);
    }
}

TEST(Executable, TruncatedPeReportsDamageInsteadOfCrashing) {
    auto bytes = samples::minimalPe64();
    bytes.resize(0x500);
    const auto info = parseExecutable(FileView(bytes));
    ASSERT_TRUE(info.has_value());
    ASSERT_FALSE(info->problems.empty());
    EXPECT_NE(info->problems[0].find(".data"), std::string::npos);
}

// Every prefix and thousands of random mutations: the parsers must never read out of bounds.
// (Run under AddressSanitizer in CI to catch any bad read.)
TEST(Robustness, DamagedExecutablesNeverCrash) {
    std::mt19937 rng(12345);
    for (const auto& original :
         {samples::minimalPe64(), samples::minimalElf64(), samples::minimalMz()}) {
        for (std::size_t len = 0; len <= original.size(); ++len) {
            const FileView view(std::span(original.data(), len));
            (void)parseExecutable(view);
            (void)detectFormat(view);
        }
        for (int round = 0; round < 3000; ++round) {
            auto mutated = original;
            const int flips = 1 + static_cast<int>(rng() % 8);
            for (int f = 0; f < flips; ++f) {
                mutated[rng() % mutated.size()] = static_cast<std::uint8_t>(rng());
            }
            const FileView view(mutated);
            const auto info = parseExecutable(view);
            if (info) {
                for (const auto& r : info->layout) {
                    EXPECT_LE(r.end, mutated.size());
                    EXPECT_LE(r.start, r.end);
                }
                EXPECT_LE(info->imageEnd, mutated.size());
            }
            (void)findEmbeddedHeaders(view);
        }
    }
}

TEST(Strings, FindsAsciiAndWindowsText) {
    samples::Bytes b(64, 0);
    samples::putText(b, 4, "Hello DEBUG");
    const char16_t wide[] = u"Wide";
    std::memcpy(b.data() + 32, wide, 8);
    const auto found = findStrings(FileView(b), 4);
    ASSERT_EQ(found.size(), 2U);
    EXPECT_EQ(found[0].text, "Hello DEBUG");
    EXPECT_EQ(found[0].offset, 4U);
    EXPECT_EQ(found[1].text, "Wide");
    EXPECT_EQ(found[1].encoding, TextEncoding::Utf16Le);
}

TEST(Strings, VeryLongRunsAreShortenedButKeepTheirLength) {
    // Phase 7 audit (S3): a file that is one huge run of letters must not fill memory.
    samples::Bytes ascii(100'000, 'A');
    const auto a = findStrings(FileView(ascii));
    ASSERT_EQ(a.size(), 1U);
    EXPECT_EQ(a[0].byteLength, 100'000U);
    EXPECT_EQ(a[0].text.size(), kMaxStringText + 3);
    EXPECT_EQ(a[0].text.substr(kMaxStringText), "...");
    samples::Bytes utf16;
    for (int i = 0; i < 5000; ++i) {
        utf16.push_back('B');
        utf16.push_back(0);
    }
    const auto u = findStrings(FileView(utf16));
    ASSERT_FALSE(u.empty());
    const auto& wide = u.back();
    EXPECT_EQ(wide.encoding, TextEncoding::Utf16Le);
    EXPECT_EQ(wide.byteLength, 10'000U);
    EXPECT_EQ(wide.text.size(), kMaxStringText + 3);
}

TEST(Strings, Utf16TextAtTheVeryEndOfTheFileIsFound) {
    // Phase 7 audit: the last UTF-16 run was dropped when the file ended right after it.
    samples::Bytes bytes(16, 0xFF);
    for (const char c : std::string_view("Setup")) {
        bytes.push_back(static_cast<std::uint8_t>(c));
        bytes.push_back(0);
    }
    const auto found = findStrings(FileView(bytes));
    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(found[0].text, "Setup");
    EXPECT_EQ(found[0].offset, 16U);
}

TEST(Search, WildcardPatternAndText) {
    const auto pe = samples::minimalPe64();
    auto pattern = parsePattern("50 45 ?? 00");
    ASSERT_TRUE(pattern.ok()) << pattern.error();
    EXPECT_EQ(findPattern(FileView(pe), *pattern), std::vector<std::uint64_t>{0x80});
    EXPECT_EQ(findPattern(FileView(pe), textPattern("OVERLAY")), std::vector<std::uint64_t>{0x600});
    EXPECT_FALSE(parsePattern("4G").ok());
    EXPECT_FALSE(parsePattern("?? ??").ok());
}

TEST(Entropy, ZerosAreLowRandomIsHigh) {
    samples::Bytes zeros(256, 0);
    samples::Bytes all(256);
    for (std::size_t i = 0; i < all.size(); ++i) {
        all[i] = static_cast<std::uint8_t>(i);
    }
    EXPECT_DOUBLE_EQ(blockEntropy(FileView(zeros))[0], 0.0);
    EXPECT_DOUBLE_EQ(blockEntropy(FileView(all))[0], 8.0);
}

TEST(Compare, ListsDifferencesIncludingLengthChange) {
    const samples::Bytes a{1, 2, 3};
    const samples::Bytes b{1, 9, 3, 4};
    const auto d = compareFiles(FileView(a), FileView(b));
    ASSERT_EQ(d.size(), 2U);
    EXPECT_EQ(d[0].offset, 1U);
    EXPECT_FALSE(d[1].left.has_value());
}

} // namespace
} // namespace cpulab::inspect
