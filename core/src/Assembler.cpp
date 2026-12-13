// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/Assembler.hpp"

#include <keystone/keystone.h>
#include <string>

namespace cpulab {

struct Assembler::Impl {
    ks_engine* engine = nullptr;
    std::string openError;
    ~Impl() {
        if (engine != nullptr) {
            ks_close(engine);
        }
    }
    Impl() = default;
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    Impl(Impl&&) = delete;
    Impl& operator=(Impl&&) = delete;
};

namespace {
void archFor(Mode mode, ks_arch& arch, int& ksMode) {
    switch (mode) {
    case Mode::X86_16:
        arch = KS_ARCH_X86;
        ksMode = KS_MODE_16;
        break;
    case Mode::X86_32:
        arch = KS_ARCH_X86;
        ksMode = KS_MODE_32;
        break;
    case Mode::X86_64:
        arch = KS_ARCH_X86;
        ksMode = KS_MODE_64;
        break;
    case Mode::Arm32:
        arch = KS_ARCH_ARM;
        ksMode = KS_MODE_ARM;
        break;
    case Mode::Thumb:
        arch = KS_ARCH_ARM;
        ksMode = KS_MODE_THUMB;
        break;
    case Mode::Arm64:
        arch = KS_ARCH_ARM64;
        ksMode = KS_MODE_LITTLE_ENDIAN;
        break;
    }
}
} // namespace

Assembler::Assembler(Mode mode, AssembleOptions options)
    : mode_(mode), impl_(std::make_unique<Impl>()) {
    ks_arch arch = KS_ARCH_X86;
    int ksMode = KS_MODE_16;
    archFor(mode, arch, ksMode);
    const ks_err err = ks_open(arch, ksMode, &impl_->engine);
    if (err != KS_ERR_OK) {
        impl_->engine = nullptr;
        impl_->openError = ks_strerror(err);
        return;
    }
    if (isX86(mode)) {
        std::size_t syntax = KS_OPT_SYNTAX_INTEL;
        if (options.hexNumbersByDefault) {
            syntax |= KS_OPT_SYNTAX_RADIX16;
        }
        ks_option(impl_->engine, KS_OPT_SYNTAX, syntax);
    }
}

Assembler::~Assembler() = default;
Assembler::Assembler(Assembler&&) noexcept = default;
Assembler& Assembler::operator=(Assembler&&) noexcept = default;

Expected<Bytes> Assembler::assemble(std::string_view text, Address address) const {
    if (impl_->engine == nullptr) {
        return Error{"The assembler could not start: " + impl_->openError};
    }
    if (text.find_first_not_of(" \t\r\n;") == std::string_view::npos) {
        return Error{"There is no instruction to assemble."};
    }
    const std::string source(text);
    unsigned char* encoding = nullptr;
    std::size_t size = 0;
    std::size_t statements = 0;
    if (ks_asm(impl_->engine, source.c_str(), address, &encoding, &size, &statements) != 0) {
        return Error{std::string("Cannot assemble \"") + source +
                     "\": " + ks_strerror(ks_errno(impl_->engine))};
    }
    Bytes result(encoding, encoding + size);
    ks_free(encoding);
    if (result.empty()) {
        return Error{std::string("Cannot assemble \"") + source + "\": no machine code produced."};
    }
    return result;
}

} // namespace cpulab
