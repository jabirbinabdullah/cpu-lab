// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/platform/CpuInfo.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <thread>

#if defined(_MSC_VER)
#include <intrin.h>
#endif
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#if (defined(__x86_64__) || defined(__i386__)) && !defined(_MSC_VER)
#include <cpuid.h>
#endif
#if defined(__linux__) && defined(__aarch64__)
#include <asm/hwcap.h>
#include <sys/auxv.h>
#endif

namespace cpulab::platform {

bool CpuInfo::has(const std::string& featureName) const {
    return std::any_of(features.begin(), features.end(),
                       [&](const CpuFeature& f) { return f.name == featureName && f.present; });
}

namespace {

#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#define CPULAB_X86 1

struct Regs {
    std::uint32_t eax = 0, ebx = 0, ecx = 0, edx = 0;
};

Regs cpuid(std::uint32_t leaf, std::uint32_t subleaf = 0) {
    Regs r;
#if defined(_MSC_VER)
    std::array<int, 4> out{};
    __cpuidex(out.data(), static_cast<int>(leaf), static_cast<int>(subleaf));
    r.eax = static_cast<std::uint32_t>(out[0]);
    r.ebx = static_cast<std::uint32_t>(out[1]);
    r.ecx = static_cast<std::uint32_t>(out[2]);
    r.edx = static_cast<std::uint32_t>(out[3]);
#else
    __cpuid_count(leaf, subleaf, r.eax, r.ebx, r.ecx, r.edx);
#endif
    return r;
}

std::uint64_t xgetbv0() {
#if defined(_MSC_VER)
    return _xgetbv(0);
#else
    std::uint32_t lo = 0;
    std::uint32_t hi = 0;
    __asm__ volatile("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0));
    return (static_cast<std::uint64_t>(hi) << 32U) | lo;
#endif
}

bool bit(std::uint32_t value, unsigned n) {
    return ((value >> n) & 1U) != 0;
}

void readX86(CpuInfo& info) {
#if defined(_M_X64) || defined(__x86_64__)
    info.architecture = "x86-64";
#else
    info.architecture = "x86";
#endif
    const Regs v = cpuid(0);
    const std::uint32_t maxLeaf = v.eax;
    std::array<char, 13> vendor{};
    std::memcpy(vendor.data(), &v.ebx, 4);
    std::memcpy(vendor.data() + 4, &v.edx, 4);
    std::memcpy(vendor.data() + 8, &v.ecx, 4);
    info.vendor = vendor.data();

    const Regs l1 = maxLeaf >= 1 ? cpuid(1) : Regs{};
    const unsigned baseFamily = (l1.eax >> 8U) & 0xFU;
    const unsigned baseModel = (l1.eax >> 4U) & 0xFU;
    info.stepping = l1.eax & 0xFU;
    info.family = baseFamily == 0xF ? baseFamily + ((l1.eax >> 20U) & 0xFFU) : baseFamily;
    info.model = (baseFamily == 0x6 || baseFamily == 0xF)
                     ? (((l1.eax >> 16U) & 0xFU) << 4U) + baseModel
                     : baseModel;
    const Regs l7 = maxLeaf >= 7 ? cpuid(7) : Regs{};
    const Regs ext = cpuid(0x80000000U);
    const Regs e1 = ext.eax >= 0x80000001U ? cpuid(0x80000001U) : Regs{};
    if (ext.eax >= 0x80000004U) {
        std::array<char, 49> brand{};
        for (std::uint32_t i = 0; i < 3; ++i) {
            const Regs b = cpuid(0x80000002U + i);
            std::memcpy(brand.data() + std::size_t{16} * i, &b, 16);
        }
        std::string s = brand.data();
        s.erase(0, s.find_first_not_of(' '));
        info.brand = s;
    }
    // AVX state must also be switched on by the operating system (OSXSAVE + XCR0).
    const bool osxsave = bit(l1.ecx, 27);
    const std::uint64_t xcr0 = osxsave ? xgetbv0() : 0;
    const bool osAvx = (xcr0 & 0x6U) == 0x6U;
    const bool osAvx512 = (xcr0 & 0xE6U) == 0xE6U;
    if (osxsave && bit(l1.ecx, 28) && !osAvx) {
        info.notes.push_back("The CPU has AVX, but the operating system has not enabled it.");
    }

    auto add = [&](const char* name, const char* group, const char* text, bool present) {
        info.features.push_back({name, group, text, present});
    };
    add("x86-64 (long mode)", "Base", "64-bit registers and addresses.", bit(e1.edx, 29));
    add("MMX", "Vector (SIMD)", "The first 64-bit integer vector instructions (1997).",
        bit(l1.edx, 23));
    add("SSE", "Vector (SIMD)", "128-bit vectors of floating-point numbers.", bit(l1.edx, 25));
    add("SSE2", "Vector (SIMD)", "128-bit vectors of integers and doubles; required by x86-64.",
        bit(l1.edx, 26));
    add("SSE3", "Vector (SIMD)", "Extra SSE instructions, such as horizontal adds.",
        bit(l1.ecx, 0));
    add("SSSE3", "Vector (SIMD)", "Byte shuffles (PSHUFB) and more.", bit(l1.ecx, 9));
    add("SSE4.1", "Vector (SIMD)", "Blends, dot products and rounding.", bit(l1.ecx, 19));
    add("SSE4.2", "Vector (SIMD)", "String compares and the CRC32 instruction.", bit(l1.ecx, 20));
    add("AVX", "Vector (SIMD)", "256-bit vectors with a three-operand form.",
        bit(l1.ecx, 28) && osAvx);
    add("FMA3", "Vector (SIMD)", "Fused multiply-add: a*b+c in one step.",
        bit(l1.ecx, 12) && osAvx);
    add("F16C", "Vector (SIMD)", "Convert between 16-bit and 32-bit floats.",
        bit(l1.ecx, 29) && osAvx);
    add("AVX2", "Vector (SIMD)", "256-bit integer vectors and gathers.", bit(l7.ebx, 5) && osAvx);
    add("AVX-512F", "Vector (SIMD)", "512-bit vectors and 8 mask registers.",
        bit(l7.ebx, 16) && osAvx512);
    add("AVX-512BW", "Vector (SIMD)", "AVX-512 for bytes and words.", bit(l7.ebx, 30) && osAvx512);
    add("AVX-512VL", "Vector (SIMD)", "AVX-512 instructions on 128/256-bit vectors.",
        bit(l7.ebx, 31) && osAvx512);
    add("AES-NI", "Security", "Hardware AES encryption rounds.", bit(l1.ecx, 25));
    add("PCLMULQDQ", "Security", "Carry-less multiply, used by encryption and CRC.",
        bit(l1.ecx, 1));
    add("SHA", "Security", "Hardware SHA-1 and SHA-256.", bit(l7.ebx, 29));
    add("RDRAND", "Security", "Random numbers from a hardware generator.", bit(l1.ecx, 30));
    add("POPCNT", "Bit manipulation", "Counts the 1 bits in a register.", bit(l1.ecx, 23));
    add("BMI1", "Bit manipulation", "ANDN, BEXTR, BLSR and friends.", bit(l7.ebx, 3));
    add("BMI2", "Bit manipulation", "PDEP, PEXT and flag-free shifts.", bit(l7.ebx, 8));
    add("LZCNT", "Bit manipulation", "Counts leading zero bits.", bit(e1.ecx, 5));
    add("Hyper-threading", "System", "One core can run two threads.", bit(l1.edx, 28));
    add(info.vendor == "AuthenticAMD" ? "AMD-V" : "VT-x", "System",
        "Hardware support for virtual machines.",
        info.vendor == "AuthenticAMD" ? bit(e1.ecx, 2) : bit(l1.ecx, 5));
    add("Hypervisor present", "System", "This system is itself running inside a virtual machine.",
        bit(l1.ecx, 31));
}
#endif

#if defined(_WIN32) && (defined(_M_ARM64) || defined(__aarch64__))
#define CPULAB_ARM64_WINDOWS 1
void readArm64Windows(CpuInfo& info) {
    info.architecture = "ARM64";
    info.vendor = "ARM";
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0,
                      KEY_READ, &key) == ERROR_SUCCESS) {
        std::array<char, 256> name{};
        DWORD size = static_cast<DWORD>(name.size() - 1);
        if (RegQueryValueExA(key, "ProcessorNameString", nullptr, nullptr,
                             reinterpret_cast<LPBYTE>(name.data()), &size) == ERROR_SUCCESS) {
            info.brand = name.data();
        }
        RegCloseKey(key);
    }
    auto add = [&](const char* name, const char* group, const char* text, DWORD feature) {
        info.features.push_back({name, group, text, IsProcessorFeaturePresent(feature) != FALSE});
    };
    add("NEON (Advanced SIMD)", "Vector (SIMD)", "128-bit vector instructions.", 19);
    add("ARMv8 crypto", "Security", "Hardware AES and SHA.", 30);
    add("CRC32", "Security", "Hardware CRC32 checksums.", 31);
    add("ARMv8.1 atomics (LSE)", "System", "Fast atomic instructions for multi-core code.", 34);
    add("Dot product (ARMv8.2)", "Vector (SIMD)", "Fast 8-bit dot products for AI workloads.", 43);
    add("JSCVT (ARMv8.3)", "Base", "JavaScript-style float to integer conversion.", 44);
    add("LRCPC (ARMv8.3)", "System", "Release-consistent loads.", 45);
    add("SVE", "Vector (SIMD)", "Scalable vectors of 128 to 2048 bits.", 46);
}
#endif

#if defined(__linux__) && defined(__aarch64__)
#define CPULAB_ARM64_LINUX 1
void readArm64Linux(CpuInfo& info) {
    info.architecture = "ARM64";
    info.vendor = "ARM";
    const unsigned long hw = getauxval(AT_HWCAP);
    auto add = [&](const char* name, const char* group, const char* text, unsigned long mask) {
        info.features.push_back({name, group, text, (hw & mask) != 0});
    };
    add("NEON (Advanced SIMD)", "Vector (SIMD)", "128-bit vector instructions.", HWCAP_ASIMD);
    add("AES", "Security", "Hardware AES.", HWCAP_AES);
    add("SHA-2", "Security", "Hardware SHA-256.", HWCAP_SHA2);
    add("CRC32", "Security", "Hardware CRC32 checksums.", HWCAP_CRC32);
    add("ARMv8.1 atomics (LSE)", "System", "Fast atomic instructions.", HWCAP_ATOMICS);
    add("SVE", "Vector (SIMD)", "Scalable vectors.", HWCAP_SVE);
}
#endif

} // namespace

CpuInfo readCpuInfo() {
    CpuInfo info;
    info.logicalProcessors = std::thread::hardware_concurrency();
#if defined(CPULAB_X86)
    readX86(info);
#elif defined(CPULAB_ARM64_WINDOWS)
    readArm64Windows(info);
#elif defined(CPULAB_ARM64_LINUX)
    readArm64Linux(info);
#else
    info.architecture = "unknown";
    info.notes.push_back("CPU Lab cannot read the features of this processor type yet.");
#endif
    return info;
}

} // namespace cpulab::platform
