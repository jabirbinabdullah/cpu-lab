// SPDX-License-Identifier: GPL-2.0-only
// Number helpers behind DEBUG's H command and the number views (requirement F-CLS calculator).
#include "cpulab/core/NumberTools.hpp"

#include <gtest/gtest.h>
#include <limits>

namespace cpulab {
namespace {

TEST(NumberTools, ParseHexAcceptsTheUsualSpellings) {
    EXPECT_EQ(parseHex("1A2b"), 0x1A2BU);
    EXPECT_EQ(parseHex("  ff  "), 0xFFU);
    EXPECT_EQ(parseHex("0x10"), 0x10U);
    EXPECT_EQ(parseHex("0X10"), 0x10U);
    EXPECT_EQ(parseHex("10h"), 0x10U);
    EXPECT_EQ(parseHex("10H"), 0x10U);
    EXPECT_EQ(parseHex("FFFFFFFFFFFFFFFF"), std::numeric_limits<std::uint64_t>::max());
}

TEST(NumberTools, ParseHexRejectsEverythingElse) {
    for (const char* bad : {"", "   ", "0x", "h", "12g", "1 2", "-1", "10000000000000000"}) {
        EXPECT_FALSE(parseHex(bad).has_value()) << bad;
    }
}

TEST(NumberTools, ToHexPadsButNeverCutsDigits) {
    EXPECT_EQ(toHex(0x1A, 4), "001A");
    EXPECT_EQ(toHex(0, 0), "0");
    EXPECT_EQ(toHex(0x12345, 2), "12345");
    EXPECT_EQ(toHex(std::numeric_limits<std::uint64_t>::max(), 4), "FFFFFFFFFFFFFFFF");
}

TEST(NumberTools, ToBinaryGroupsFourBits) {
    EXPECT_EQ(toBinary(5, 8), "0000 0101");
    EXPECT_EQ(toBinary(0xA, 4), "1010");
    EXPECT_EQ(toBinary(1, 1), "1");
    EXPECT_EQ(toBinary(0xFF, 0), "");
}

TEST(NumberTools, ToSignedReadsTwosComplement) {
    EXPECT_EQ(toSigned(0x7F, 8), 127);
    EXPECT_EQ(toSigned(0x80, 8), -128);
    EXPECT_EQ(toSigned(0xFF, 8), -1);
    EXPECT_EQ(toSigned(0x1FF, 8), -1); // only the low 8 bits count
    EXPECT_EQ(toSigned(0x8000, 16), -32768);
    EXPECT_EQ(toSigned(std::numeric_limits<std::uint64_t>::max(), 64), -1);
    EXPECT_EQ(toSigned(5, 0), 5);
}

TEST(NumberTools, DebugHCommandWrapsAt16Bits) {
    const auto a = debugHexArithmetic(1, 2);
    EXPECT_EQ(a.sum, 3);
    EXPECT_EQ(a.difference, 0xFFFF);
    const auto b = debugHexArithmetic(0xFFFF, 1);
    EXPECT_EQ(b.sum, 0);
    EXPECT_EQ(b.difference, 0xFFFE);
}

} // namespace
} // namespace cpulab
