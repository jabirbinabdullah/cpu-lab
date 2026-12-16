// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/platform/CpuInfo.hpp"

#include <gtest/gtest.h>
#include <iostream>

namespace cpulab::platform {
namespace {

TEST(CpuInfo, ReadsTheProcessorWeAreRunningOn) {
    const auto info = readCpuInfo();
    EXPECT_GT(info.logicalProcessors, 0U);
    std::cout << "[cpu] " << info.architecture << " | " << info.vendor << " | " << info.brand
              << " | family " << info.family << " model " << info.model << '\n';
    for (const auto& f : info.features) {
        std::cout << "[cpu]   " << (f.present ? "yes " : "no  ") << f.name << '\n';
    }
#if defined(_M_X64) || defined(__x86_64__)
    EXPECT_EQ(info.architecture, "x86-64");
    EXPECT_FALSE(info.vendor.empty());
    // Every x86-64 processor has SSE2 and long mode.
    EXPECT_TRUE(info.has("SSE2"));
    EXPECT_TRUE(info.has("x86-64 (long mode)"));
#endif
}

} // namespace
} // namespace cpulab::platform
