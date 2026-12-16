// SPDX-License-Identifier: GPL-2.0-only
// Small executables built byte by byte, so the tests need no binary files.
#pragma once

#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

namespace cpulab::inspect::samples {

using Bytes = std::vector<std::uint8_t>;

inline void put16(Bytes& b, std::size_t at, std::uint16_t v) {
    b.at(at) = static_cast<std::uint8_t>(v);
    b.at(at + 1) = static_cast<std::uint8_t>(v >> 8U);
}
inline void put32(Bytes& b, std::size_t at, std::uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) {
        b.at(at + i) = static_cast<std::uint8_t>(v >> (8U * i));
    }
}
inline void put64(Bytes& b, std::size_t at, std::uint64_t v) {
    for (unsigned i = 0; i < 8; ++i) {
        b.at(at + i) = static_cast<std::uint8_t>(v >> (8U * i));
    }
}
inline void putText(Bytes& b, std::size_t at, std::string_view s) {
    std::memcpy(b.data() + at, s.data(), s.size());
}

/// A 64-bit console PE: headers (0-1FF), .text (200-3FF), .data (400-5FF), 32 bytes of overlay.
inline Bytes minimalPe64() {
    Bytes b(0x620, 0);
    putText(b, 0, "MZ");
    put16(b, 0x02, 0x90);
    put16(b, 0x04, 3);
    put16(b, 0x08, 4);
    put32(b, 0x3C, 0x80);
    putText(b, 0x4E, "This program cannot be run in DOS mode.");
    putText(b, 0x80, std::string_view("PE\0\0", 4));
    const std::size_t coff = 0x84;
    put16(b, coff, 0x8664);    // x86-64
    put16(b, coff + 2, 2);     // two sections
    put16(b, coff + 16, 0xF0); // optional header size
    put16(b, coff + 18, 0x22); // executable, large-address aware
    const std::size_t opt = coff + 20;
    put16(b, opt, 0x20B);               // PE32+
    put32(b, opt + 16, 0x1010);         // entry point RVA
    put64(b, opt + 24, 0x140000000ULL); // image base
    put32(b, opt + 60, 0x200);          // size of headers
    put16(b, opt + 68, 3);              // console
    put32(b, opt + 108, 16);            // data directories
    const std::size_t sec = opt + 0xF0;
    putText(b, sec, ".text");
    put32(b, sec + 8, 0x100);
    put32(b, sec + 12, 0x1000);
    put32(b, sec + 16, 0x200);
    put32(b, sec + 20, 0x200);
    put32(b, sec + 36, 0x60000020U);
    putText(b, sec + 40, ".data");
    put32(b, sec + 48, 0x80);
    put32(b, sec + 52, 0x2000);
    put32(b, sec + 56, 0x200);
    put32(b, sec + 60, 0x400);
    put32(b, sec + 76, 0xC0000040U);
    putText(b, 0x400, "Hello from the data section");
    putText(b, 0x600, "OVERLAY: installer payload here");
    return b;
}

/// A 64-bit ELF with one loadable segment and no sections; entry point at file offset 0x78.
inline Bytes minimalElf64() {
    Bytes b(0x100, 0x90);
    std::memset(b.data(), 0, 0x78);
    putText(b, 0,
            "\x7F"
            "ELF");
    b[4] = 2; // 64-bit
    b[5] = 1; // little-endian
    b[6] = 1;
    put16(b, 16, 2);    // executable
    put16(b, 18, 0x3E); // x86-64
    put32(b, 20, 1);
    put64(b, 24, 0x400078);
    put64(b, 32, 0x40); // program headers right after the ELF header
    put16(b, 52, 64);
    put16(b, 54, 56);
    put16(b, 56, 1);
    put32(b, 0x40, 1); // PT_LOAD
    put32(b, 0x44, 5); // read + execute
    put64(b, 0x48, 0);
    put64(b, 0x50, 0x400000);
    put64(b, 0x58, 0x400000);
    put64(b, 0x60, 0x100);
    put64(b, 0x68, 0x100);
    return b;
}

/// A classic DOS .EXE: 32-byte header, 64 bytes of code, entry at CS:IP = 0000:0010.
inline Bytes minimalMz() {
    Bytes b(0x60, 0x90);
    std::memset(b.data(), 0, 0x20);
    putText(b, 0, "MZ");
    put16(b, 0x02, 0x60); // 0x60 bytes in the only page
    put16(b, 0x04, 1);
    put16(b, 0x08, 2);    // header is 2 paragraphs = 32 bytes
    put16(b, 0x14, 0x10); // IP
    put16(b, 0x16, 0);    // CS
    return b;
}

} // namespace cpulab::inspect::samples
