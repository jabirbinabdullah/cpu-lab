// SPDX-License-Identifier: GPL-2.0-only
// Short, repeatable robustness run of every fuzz target, so CI catches crashes without libFuzzer.
// Each target gets its seeds, a few edge cases, and mutated copies of the seeds from a fixed
// random seed. Set CPULAB_ROBUSTNESS_ITERATIONS for a longer run.
#include "Targets.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <gtest/gtest.h>
#include <optional>
#include <random>
#include <string>

namespace cpulab::fuzz {
namespace {

using Bytes = std::vector<std::uint8_t>;

/// Reads an environment variable. On Windows this uses _dupenv_s, because MSVC rejects getenv
/// as unsafe (warning C4996, an error with warnings as errors).
std::optional<std::string> envValue(const char* name) {
#ifdef _MSC_VER
    char* buffer = nullptr;
    std::size_t size = 0;
    if (_dupenv_s(&buffer, &size, name) != 0 || buffer == nullptr) {
        return std::nullopt;
    }
    std::string value(buffer);
    std::free(buffer);
    return value;
#else
    const char* value = std::getenv(name);
    if (value == nullptr) {
        return std::nullopt;
    }
    return std::string(value);
#endif
}

/// With CPULAB_ROBUSTNESS_TRACE set, every input is printed as hex before it runs, so an input
/// that hangs or crashes can be found and turned into a regression test.
void runTraced(const Target& target, Input input) {
    static const bool trace = envValue("CPULAB_ROBUSTNESS_TRACE").has_value();
    if (trace) {
        std::string hex;
        for (const auto b : input) {
            constexpr char kDigits[] = "0123456789ABCDEF";
            hex += kDigits[b >> 4U];
            hex += kDigits[b & 0xFU];
        }
        std::fprintf(stderr, "%s %s\n", std::string(target.name).c_str(), hex.c_str());
        std::fflush(stderr);
    }
    target.run(input);
}

int iterations() {
    if (const auto text = envValue("CPULAB_ROBUSTNESS_ITERATIONS")) {
        return std::max(1, std::atoi(text->c_str()));
    }
    return 300;
}

/// One random change: flip a bit, overwrite, insert, delete, duplicate a chunk, or insert a
/// "tricky" value (0, FF, 7F, 80, a newline, a quote).
void mutate(Bytes& b, std::mt19937& rng) {
    auto pick = [&](std::size_t n) {
        return n == 0 ? 0 : std::uniform_int_distribution<std::size_t>(0, n - 1)(rng);
    };
    constexpr std::uint8_t kTricky[] = {0x00, 0xFF, 0x7F, 0x80, '\n', '"', ',', ' ', '-', ':'};
    switch (pick(6)) {
    case 0:
        if (!b.empty()) {
            b[pick(b.size())] ^= static_cast<std::uint8_t>(1U << pick(8));
        }
        break;
    case 1:
        if (!b.empty()) {
            b[pick(b.size())] = static_cast<std::uint8_t>(pick(256));
        }
        break;
    case 2:
        b.insert(b.begin() + static_cast<std::ptrdiff_t>(pick(b.size() + 1)),
                 static_cast<std::uint8_t>(pick(256)));
        break;
    case 3:
        if (!b.empty()) {
            const auto at = pick(b.size());
            const auto len = std::min<std::size_t>(b.size() - at, 1 + pick(16));
            b.erase(b.begin() + static_cast<std::ptrdiff_t>(at),
                    b.begin() + static_cast<std::ptrdiff_t>(at + len));
        }
        break;
    case 4:
        if (!b.empty() && b.size() < 64 * 1024) {
            const auto at = pick(b.size());
            const auto len = std::min<std::size_t>(b.size() - at, 1 + pick(64));
            const Bytes chunk(b.begin() + static_cast<std::ptrdiff_t>(at),
                              b.begin() + static_cast<std::ptrdiff_t>(at + len));
            b.insert(b.begin() + static_cast<std::ptrdiff_t>(pick(b.size() + 1)), chunk.begin(),
                     chunk.end());
        }
        break;
    default:
        b.insert(b.begin() + static_cast<std::ptrdiff_t>(pick(b.size() + 1)),
                 kTricky[pick(std::size(kTricky))]);
        break;
    }
}

class Robustness : public ::testing::TestWithParam<std::size_t> {};

TEST_P(Robustness, SurvivesDamagedInput) {
    const Target& target = allTargets().at(GetParam());
    const auto seeds = target.seeds();
    ASSERT_FALSE(seeds.empty());

    // Edge cases first.
    runTraced(target, {});
    runTraced(target, Bytes(1, 0));
    runTraced(target, Bytes(4096, 0xFF));
    runTraced(target, Bytes(4096, 0x00));
    for (const auto& seed : seeds) {
        runTraced(target, seed);
        runTraced(target, Input(seed).first(seed.size() / 2)); // cut in half
    }

    std::mt19937 rng(0xC0FFEEU + static_cast<unsigned>(GetParam()));
    const int n = iterations();
    for (int i = 0; i < n; ++i) {
        Bytes input = seeds[static_cast<std::size_t>(i) % seeds.size()];
        const int changes = 1 + static_cast<int>(rng() % 8U);
        for (int c = 0; c < changes; ++c) {
            mutate(input, rng);
        }
        SCOPED_TRACE("iteration " + std::to_string(i));
        runTraced(target, input);
    }
}

INSTANTIATE_TEST_SUITE_P(AllTargets, Robustness,
                         ::testing::Range<std::size_t>(0, allTargets().size()),
                         [](const ::testing::TestParamInfo<std::size_t>& param) {
                             std::string name(allTargets().at(param.param).name);
                             for (char& c : name) {
                                 if (c == '-') {
                                     c = '_';
                                 }
                             }
                             return name;
                         });

} // namespace
} // namespace cpulab::fuzz
