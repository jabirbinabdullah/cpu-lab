// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/inspect/FileView.hpp"

namespace cpulab::inspect {

std::optional<std::uint64_t> FileView::read(std::uint64_t offset, unsigned size,
                                            bool bigEndian) const noexcept {
    if (!contains(offset, size)) {
        return std::nullopt;
    }
    std::uint64_t value = 0;
    for (unsigned i = 0; i < size; ++i) {
        const unsigned shift = bigEndian ? 8U * (size - 1 - i) : 8U * i;
        value |= static_cast<std::uint64_t>(bytes_[static_cast<std::size_t>(offset) + i]) << shift;
    }
    return value;
}

std::optional<std::uint8_t> FileView::u8(std::uint64_t offset) const noexcept {
    if (offset >= bytes_.size()) {
        return std::nullopt;
    }
    return bytes_[static_cast<std::size_t>(offset)];
}

std::optional<std::uint16_t> FileView::u16(std::uint64_t offset, bool bigEndian) const noexcept {
    const auto v = read(offset, 2, bigEndian);
    if (!v) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(*v);
}

std::optional<std::uint32_t> FileView::u32(std::uint64_t offset, bool bigEndian) const noexcept {
    const auto v = read(offset, 4, bigEndian);
    if (!v) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(*v);
}

std::optional<std::uint64_t> FileView::u64(std::uint64_t offset, bool bigEndian) const noexcept {
    return read(offset, 8, bigEndian);
}

std::span<const std::uint8_t> FileView::slice(std::uint64_t offset,
                                              std::uint64_t length) const noexcept {
    if (!contains(offset, length)) {
        return {};
    }
    return bytes_.subspan(static_cast<std::size_t>(offset), static_cast<std::size_t>(length));
}

std::string FileView::cString(std::uint64_t offset, std::size_t maxLength) const {
    std::string out;
    for (std::size_t i = 0; i < maxLength; ++i) {
        const auto c = u8(offset + i);
        if (!c || *c == 0) {
            break;
        }
        out.push_back(static_cast<char>(*c));
    }
    return out;
}

} // namespace cpulab::inspect
