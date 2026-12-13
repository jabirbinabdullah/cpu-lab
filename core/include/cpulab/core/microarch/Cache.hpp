// SPDX-License-Identifier: GPL-2.0-only
// A configurable cache: tag/index/offset, associativity, replacement, write policy (F-UA8..F-UA11).
#pragma once

#include "cpulab/core/Expected.hpp"
#include "cpulab/core/Types.hpp"

#include <cstdint>
#include <optional>
#include <random>
#include <vector>

namespace cpulab::microarch {

enum class Replacement { Lru, Fifo, Random };
enum class WritePolicy {
    WriteBackAllocate,      ///< writes stay in the cache until the line is evicted
    WriteThroughNoAllocate, ///< writes go straight to memory; a write miss does not load the line
};

struct CacheConfig {
    std::size_t sizeBytes = 256;
    std::size_t lineBytes = 16;
    std::size_t ways = 1; ///< 1 = direct-mapped; ways == lines = fully associative
    Replacement replacement = Replacement::Lru;
    WritePolicy writePolicy = WritePolicy::WriteBackAllocate;
    std::uint32_t randomSeed = 1;
};

struct AddressSplit {
    std::uint64_t tag = 0;
    std::size_t index = 0;
    std::size_t offset = 0;
};

struct CacheAccess {
    Address address = 0;
    bool write = false;
    bool hit = false;
    AddressSplit split;
    std::size_t way = 0;
    std::optional<std::uint64_t> evictedTag; ///< a valid line was replaced
    bool writeBack = false;                  ///< the evicted line was dirty and went to memory
    bool memoryWrite = false;                ///< write-through sent this write to memory
};

struct CacheLine {
    bool valid = false;
    bool dirty = false;
    std::uint64_t tag = 0;
    std::uint64_t lastUsed = 0;
    std::uint64_t loadedAt = 0;
};

struct CacheStats {
    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
    std::uint64_t evictions = 0;
    std::uint64_t writeBacks = 0;
    [[nodiscard]] double hitRate() const {
        const auto total = hits + misses;
        return total == 0 ? 0.0 : static_cast<double>(hits) / static_cast<double>(total);
    }
};

class Cache {
  public:
    /// Checks the configuration (sizes must be powers of two and fit together).
    static Expected<Cache> create(const CacheConfig& config);

    CacheAccess access(Address address, bool write = false);
    [[nodiscard]] AddressSplit split(Address address) const noexcept;
    [[nodiscard]] unsigned offsetBits() const noexcept { return offsetBits_; }
    [[nodiscard]] unsigned indexBits() const noexcept { return indexBits_; }
    [[nodiscard]] std::size_t sets() const noexcept { return sets_.size(); }
    [[nodiscard]] const std::vector<std::vector<CacheLine>>& lines() const noexcept {
        return sets_;
    }
    [[nodiscard]] const CacheStats& stats() const noexcept { return stats_; }
    [[nodiscard]] const CacheConfig& config() const noexcept { return config_; }

  private:
    explicit Cache(const CacheConfig& config);
    CacheConfig config_;
    unsigned offsetBits_ = 0;
    unsigned indexBits_ = 0;
    std::vector<std::vector<CacheLine>> sets_;
    CacheStats stats_;
    std::uint64_t clock_ = 0;
    std::mt19937 random_;
};

} // namespace cpulab::microarch
