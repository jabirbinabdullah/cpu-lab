// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/microarch/Cache.hpp"

#include <algorithm>
#include <bit>

namespace cpulab::microarch {

Expected<Cache> Cache::create(const CacheConfig& config) {
    if (!std::has_single_bit(config.lineBytes) || config.lineBytes < 4 || config.lineBytes > 4096) {
        return Error{"The line size must be a power of two from 4 to 4096 bytes."};
    }
    if (!std::has_single_bit(config.sizeBytes) || config.sizeBytes < config.lineBytes ||
        config.sizeBytes > (std::size_t{1} << 26U)) {
        return Error{"The cache size must be a power of two, at least one line, at most 64 MB."};
    }
    const std::size_t lines = config.sizeBytes / config.lineBytes;
    if (config.ways == 0 || !std::has_single_bit(config.ways) || config.ways > lines) {
        return Error{"The number of ways must be a power of two from 1 to " +
                     std::to_string(lines) + " (the number of lines)."};
    }
    return Cache(config);
}

Cache::Cache(const CacheConfig& config) : config_(config), random_(config.randomSeed) {
    const std::size_t lines = config.sizeBytes / config.lineBytes;
    const std::size_t setCount = lines / config.ways;
    offsetBits_ = static_cast<unsigned>(std::countr_zero(config.lineBytes));
    indexBits_ = static_cast<unsigned>(std::countr_zero(setCount));
    sets_.assign(setCount, std::vector<CacheLine>(config.ways));
}

AddressSplit Cache::split(Address address) const noexcept {
    AddressSplit s;
    s.offset = static_cast<std::size_t>(address & ((Address{1} << offsetBits_) - 1));
    s.index = static_cast<std::size_t>((address >> offsetBits_) & ((Address{1} << indexBits_) - 1));
    s.tag = address >> (offsetBits_ + indexBits_);
    return s;
}

CacheAccess Cache::access(Address address, bool write) {
    ++clock_;
    CacheAccess a;
    a.address = address;
    a.write = write;
    a.split = split(address);
    auto& set = sets_[a.split.index];
    const bool writeThrough = config_.writePolicy == WritePolicy::WriteThroughNoAllocate;

    const auto hitIt = std::find_if(set.begin(), set.end(), [&](const CacheLine& l) {
        return l.valid && l.tag == a.split.tag;
    });
    if (hitIt != set.end()) {
        a.hit = true;
        a.way = static_cast<std::size_t>(hitIt - set.begin());
        hitIt->lastUsed = clock_;
        if (write) {
            if (writeThrough) {
                a.memoryWrite = true;
            } else {
                hitIt->dirty = true;
            }
        }
        ++stats_.hits;
        return a;
    }

    ++stats_.misses;
    if (write && writeThrough) {
        a.memoryWrite = true; // no-write-allocate: the line is not loaded
        return a;
    }
    // Choose a way: an empty one first, otherwise by the replacement policy.
    auto victim = std::find_if(set.begin(), set.end(), [](const CacheLine& l) { return !l.valid; });
    if (victim == set.end()) {
        switch (config_.replacement) {
        case Replacement::Lru:
            victim = std::min_element(set.begin(), set.end(), [](const auto& x, const auto& y) {
                return x.lastUsed < y.lastUsed;
            });
            break;
        case Replacement::Fifo:
            victim = std::min_element(set.begin(), set.end(), [](const auto& x, const auto& y) {
                return x.loadedAt < y.loadedAt;
            });
            break;
        case Replacement::Random: {
            std::uniform_int_distribution<std::size_t> pick(0, set.size() - 1);
            victim = set.begin() + static_cast<std::ptrdiff_t>(pick(random_));
            break;
        }
        }
        a.evictedTag = victim->tag;
        ++stats_.evictions;
        if (victim->dirty) {
            a.writeBack = true;
            ++stats_.writeBacks;
        }
    }
    a.way = static_cast<std::size_t>(victim - set.begin());
    *victim = CacheLine{true, write && !writeThrough, a.split.tag, clock_, clock_};
    if (write && writeThrough) {
        a.memoryWrite = true;
    }
    return a;
}

} // namespace cpulab::microarch
