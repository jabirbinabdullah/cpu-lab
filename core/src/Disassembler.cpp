// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/Disassembler.hpp"

#include "cpulab/core/NumberTools.hpp"

#include <algorithm>
#include <array>
#include <capstone/capstone.h>

namespace cpulab {

namespace {
constexpr std::array<const char*, 4> kBranchGroups = {"jump", "call", "ret", "branch_relative"};

struct InsnDeleter {
    std::size_t count;
    void operator()(cs_insn* insn) const { cs_free(insn, count); }
};

std::string reg16or32Name(unsigned index, unsigned addressBytes) {
    static constexpr std::array<const char*, 8> k16 = {"AX", "CX", "DX", "BX",
                                                       "SP", "BP", "SI", "DI"};
    static constexpr std::array<const char*, 8> k32 = {"EAX", "ECX", "EDX", "EBX",
                                                       "ESP", "EBP", "ESI", "EDI"};
    return addressBytes == 2 ? k16.at(index & 7U) : k32.at(index & 7U);
}
} // namespace

bool Instruction::isBranch() const {
    return std::any_of(groups.begin(), groups.end(), [](const std::string& g) {
        return std::find(kBranchGroups.begin(), kBranchGroups.end(), g) != kBranchGroups.end();
    });
}

struct Disassembler::Impl {
    csh handle = 0;
    bool open = false;
    std::string openError;
    Impl() = default;
    ~Impl() {
        if (open) {
            cs_close(&handle);
        }
    }
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    Impl(Impl&&) = delete;
    Impl& operator=(Impl&&) = delete;

    [[nodiscard]] Instruction convert(const cs_insn& in) const {
        Instruction out;
        out.address = in.address;
        out.bytes.assign(in.bytes, in.bytes + in.size);
        out.mnemonic = in.mnemonic;
        out.operands = in.op_str;
        if (in.detail != nullptr) {
            for (std::uint8_t i = 0; i < in.detail->groups_count; ++i) {
                if (const char* name = cs_group_name(handle, in.detail->groups[i])) {
                    out.groups.emplace_back(name);
                }
            }
            cs_regs regsRead{};
            cs_regs regsWrite{};
            std::uint8_t readCount = 0;
            std::uint8_t writeCount = 0;
            if (cs_regs_access(handle, &in, regsRead, &readCount, regsWrite, &writeCount) ==
                CS_ERR_OK) {
                for (std::uint8_t i = 0; i < readCount; ++i) {
                    if (const char* name = cs_reg_name(handle, regsRead[i])) {
                        out.regsRead.emplace_back(name);
                    }
                }
                for (std::uint8_t i = 0; i < writeCount; ++i) {
                    if (const char* name = cs_reg_name(handle, regsWrite[i])) {
                        out.regsWritten.emplace_back(name);
                    }
                }
            }
        }
        return out;
    }
};

Disassembler::Disassembler(Mode mode) : mode_(mode), impl_(std::make_unique<Impl>()) {
    cs_arch arch = CS_ARCH_X86;
    int csMode = CS_MODE_16;
    switch (mode) {
    case Mode::X86_16:
        csMode = CS_MODE_16;
        break;
    case Mode::X86_32:
        csMode = CS_MODE_32;
        break;
    case Mode::X86_64:
        csMode = CS_MODE_64;
        break;
    case Mode::Arm32:
        arch = CS_ARCH_ARM;
        csMode = CS_MODE_ARM;
        break;
    case Mode::Thumb:
        arch = CS_ARCH_ARM;
        csMode = CS_MODE_THUMB;
        break;
    case Mode::Arm64:
        arch = CS_ARCH_ARM64;
        csMode = CS_MODE_LITTLE_ENDIAN;
        break;
    }
    const cs_err err = cs_open(arch, static_cast<cs_mode>(csMode), &impl_->handle);
    if (err != CS_ERR_OK) {
        impl_->openError = cs_strerror(err);
        return;
    }
    impl_->open = true;
    cs_option(impl_->handle, CS_OPT_DETAIL, CS_OPT_ON);
}

Disassembler::~Disassembler() = default;
Disassembler::Disassembler(Disassembler&&) noexcept = default;
Disassembler& Disassembler::operator=(Disassembler&&) noexcept = default;

std::vector<Instruction> Disassembler::disassemble(std::span<const std::uint8_t> code,
                                                   Address address, std::size_t maxCount) const {
    std::vector<Instruction> result;
    if (!impl_->open || code.empty()) {
        return result;
    }
    cs_insn* raw = nullptr;
    const std::size_t count =
        cs_disasm(impl_->handle, code.data(), code.size(), address, maxCount, &raw);
    const std::unique_ptr<cs_insn, InsnDeleter> guard(raw, InsnDeleter{count});
    result.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        result.push_back(impl_->convert(raw[i]));
    }
    return result;
}

Expected<Instruction> Disassembler::decodeOne(std::span<const std::uint8_t> code,
                                              Address address) const {
    if (!impl_->open) {
        return Error{"The disassembler could not start: " + impl_->openError};
    }
    auto list = disassemble(code, address, 1);
    if (list.empty()) {
        if (code.empty()) {
            return Error{"There are no bytes to decode."};
        }
        return Error{"The bytes " + toHex(code[0], 2) + "... are not a valid " +
                     std::string(modeName(mode_)) + " instruction."};
    }
    return std::move(list.front());
}

Expected<std::vector<EncodingPart>> Disassembler::anatomy(std::span<const std::uint8_t> code,
                                                          Address address) const {
    if (!impl_->open) {
        return Error{"The disassembler could not start: " + impl_->openError};
    }
    cs_insn* raw = nullptr;
    const std::size_t count = cs_disasm(impl_->handle, code.data(), code.size(), address, 1, &raw);
    const std::unique_ptr<cs_insn, InsnDeleter> guard(raw, InsnDeleter{count});
    if (count == 0) {
        return Error{"These bytes are not a valid instruction."};
    }
    const cs_insn& in = raw[0];
    std::vector<EncodingPart> parts;

    if (isArm(mode_)) {
        std::string note = "Every ";
        note += mode_ == Mode::Thumb ? "Thumb instruction is 16 or 32 bits"
                                     : "instruction is exactly 32 bits (fixed length, RISC)";
        if (mode_ == Mode::Arm32 && in.size == 4) {
            const unsigned cond = static_cast<unsigned>(in.bytes[3]) >> 4U;
            note += ". The top 4 bits (" + toBinary(cond, 4) + ") are the condition code";
        }
        parts.push_back({"Instruction word", 0, in.size, note + "."});
        return parts;
    }

    const cs_x86& x = in.detail->x86;
    std::size_t pos = 0;
    const std::size_t legacy = static_cast<std::size_t>(std::count_if(
        std::begin(x.prefix), std::end(x.prefix), [](std::uint8_t p) { return p != 0; }));
    if (legacy > 0) {
        parts.push_back({"Prefix", 0, legacy,
                         "Changes how the instruction behaves (size, segment, "
                         "repeat or lock)."});
        pos = legacy;
    }
    const bool vexLike =
        pos < in.size &&
        (in.bytes[pos] == 0xC4 || in.bytes[pos] == 0xC5 || in.bytes[pos] == 0x62) &&
        (mode_ == Mode::X86_64 || (pos + 1 < in.size && (in.bytes[pos + 1] & 0xC0U) == 0xC0U));
    if (vexLike) {
        const std::uint8_t first = in.bytes[pos];
        const std::size_t len = first == 0xC5 ? 2 : (first == 0xC4 ? 3 : 4);
        parts.push_back({first == 0x62 ? "EVEX prefix" : "VEX prefix", pos, len,
                         first == 0x62 ? "AVX-512 prefix: vector length, mask register and "
                                         "extra registers."
                                       : "AVX prefix: vector length and a third register "
                                         "operand."});
        pos += len;
    } else if (x.rex != 0 && pos < in.size) {
        parts.push_back({"REX", pos, 1,
                         "64-bit prefix: W=" + std::to_string((x.rex >> 3U) & 1U) +
                             " selects 64-bit size; R, X, B extend register "
                             "numbers to reach R8-R15."});
        ++pos;
    }
    std::size_t opcodeEnd = in.size;
    if (x.encoding.modrm_offset != 0) {
        opcodeEnd = x.encoding.modrm_offset;
    } else if (x.encoding.disp_offset != 0) {
        opcodeEnd = x.encoding.disp_offset;
    } else if (x.encoding.imm_offset != 0) {
        opcodeEnd = x.encoding.imm_offset;
    }
    if (opcodeEnd > pos) {
        parts.push_back({"Opcode", pos, opcodeEnd - pos,
                         "Says which operation this is (" + std::string(in.mnemonic) + ")."});
    }
    if (x.encoding.modrm_offset != 0) {
        const unsigned modrm = x.modrm;
        const unsigned mod = modrm >> 6U;
        const unsigned reg = (modrm >> 3U) & 7U;
        const unsigned rm = modrm & 7U;
        const unsigned addrBytes = x.addr_size;
        parts.push_back(
            {"ModRM", x.encoding.modrm_offset, 1,
             "mod=" + toBinary(mod, 2) + " reg=" + toBinary(reg, 3) + " rm=" + toBinary(rm, 3) +
                 (mod == 3 ? ": both operands are registers." : ": one operand is in memory.")});
        if (mod != 3 && rm == 4 && addrBytes != 2) {
            const unsigned sib = x.sib;
            parts.push_back({"SIB", static_cast<std::size_t>(x.encoding.modrm_offset) + 1, 1,
                             "scale=" + std::to_string(1U << (sib >> 6U)) +
                                 " index=" + reg16or32Name((sib >> 3U) & 7U, addrBytes) +
                                 " base=" + reg16or32Name(sib & 7U, addrBytes) +
                                 ": address = base + index x scale."});
        }
    }
    if (x.encoding.disp_offset != 0 && x.encoding.disp_size != 0) {
        parts.push_back({"Displacement", x.encoding.disp_offset, x.encoding.disp_size,
                         "A constant added to the address (" + std::to_string(x.disp) + ")."});
    }
    if (x.encoding.imm_offset != 0 && x.encoding.imm_size != 0) {
        parts.push_back({"Immediate", x.encoding.imm_offset, x.encoding.imm_size,
                         "A constant value stored inside the instruction, little-endian."});
    }
    return parts;
}

} // namespace cpulab
