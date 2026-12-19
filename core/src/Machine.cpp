// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/Machine.hpp"

#include "cpulab/core/NumberTools.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <deque>
#include <limits>
#include <set>
#include <string_view>
#include <unicorn/unicorn.h>

namespace cpulab {

namespace {

struct RegDef {
    const char* name;
    int id;
    unsigned bits;
};

// clang-format off
const std::vector<RegDef> kX86_16 = {
    {"AX", UC_X86_REG_AX, 16}, {"BX", UC_X86_REG_BX, 16}, {"CX", UC_X86_REG_CX, 16},
    {"DX", UC_X86_REG_DX, 16}, {"SP", UC_X86_REG_SP, 16}, {"BP", UC_X86_REG_BP, 16},
    {"SI", UC_X86_REG_SI, 16}, {"DI", UC_X86_REG_DI, 16}, {"DS", UC_X86_REG_DS, 16},
    {"ES", UC_X86_REG_ES, 16}, {"SS", UC_X86_REG_SS, 16}, {"CS", UC_X86_REG_CS, 16},
    {"IP", UC_X86_REG_IP, 16}, {"FLAGS", UC_X86_REG_FLAGS, 16}};
const std::vector<RegDef> kX86_32 = {
    {"EAX", UC_X86_REG_EAX, 32}, {"EBX", UC_X86_REG_EBX, 32}, {"ECX", UC_X86_REG_ECX, 32},
    {"EDX", UC_X86_REG_EDX, 32}, {"ESP", UC_X86_REG_ESP, 32}, {"EBP", UC_X86_REG_EBP, 32},
    {"ESI", UC_X86_REG_ESI, 32}, {"EDI", UC_X86_REG_EDI, 32}, {"EIP", UC_X86_REG_EIP, 32},
    {"EFLAGS", UC_X86_REG_EFLAGS, 32}};
const std::vector<RegDef> kX86_64 = {
    {"RAX", UC_X86_REG_RAX, 64}, {"RBX", UC_X86_REG_RBX, 64}, {"RCX", UC_X86_REG_RCX, 64},
    {"RDX", UC_X86_REG_RDX, 64}, {"RSI", UC_X86_REG_RSI, 64}, {"RDI", UC_X86_REG_RDI, 64},
    {"RBP", UC_X86_REG_RBP, 64}, {"RSP", UC_X86_REG_RSP, 64}, {"R8", UC_X86_REG_R8, 64},
    {"R9", UC_X86_REG_R9, 64},   {"R10", UC_X86_REG_R10, 64}, {"R11", UC_X86_REG_R11, 64},
    {"R12", UC_X86_REG_R12, 64}, {"R13", UC_X86_REG_R13, 64}, {"R14", UC_X86_REG_R14, 64},
    {"R15", UC_X86_REG_R15, 64}, {"RIP", UC_X86_REG_RIP, 64}, {"RFLAGS", UC_X86_REG_RFLAGS, 64}};
const std::vector<RegDef> kArm32 = {
    {"R0", UC_ARM_REG_R0, 32},   {"R1", UC_ARM_REG_R1, 32},   {"R2", UC_ARM_REG_R2, 32},
    {"R3", UC_ARM_REG_R3, 32},   {"R4", UC_ARM_REG_R4, 32},   {"R5", UC_ARM_REG_R5, 32},
    {"R6", UC_ARM_REG_R6, 32},   {"R7", UC_ARM_REG_R7, 32},   {"R8", UC_ARM_REG_R8, 32},
    {"R9", UC_ARM_REG_R9, 32},   {"R10", UC_ARM_REG_R10, 32}, {"R11", UC_ARM_REG_R11, 32},
    {"R12", UC_ARM_REG_R12, 32}, {"SP", UC_ARM_REG_SP, 32},   {"LR", UC_ARM_REG_LR, 32},
    {"PC", UC_ARM_REG_PC, 32},   {"CPSR", UC_ARM_REG_CPSR, 32}};
// clang-format on

std::vector<RegDef> makeArm64() {
    std::vector<RegDef> regs;
    static const std::array<std::string, 31> names = [] {
        std::array<std::string, 31> n;
        for (std::size_t i = 0; i < n.size(); ++i) {
            n.at(i) = "X" + std::to_string(i);
        }
        return n;
    }();
    for (int i = 0; i <= 28; ++i) {
        regs.push_back({names.at(static_cast<std::size_t>(i)).c_str(), UC_ARM64_REG_X0 + i, 64});
    }
    regs.push_back({"X29", UC_ARM64_REG_X29, 64});
    regs.push_back({"X30", UC_ARM64_REG_X30, 64});
    regs.push_back({"SP", UC_ARM64_REG_SP, 64});
    regs.push_back({"PC", UC_ARM64_REG_PC, 64});
    regs.push_back({"NZCV", UC_ARM64_REG_NZCV, 32});
    return regs;
}

const std::vector<RegDef>& regTable(Mode mode) {
    static const std::vector<RegDef> arm64 = makeArm64();
    switch (mode) {
    case Mode::X86_16:
        return kX86_16;
    case Mode::X86_32:
        return kX86_32;
    case Mode::X86_64:
        return kX86_64;
    case Mode::Arm32:
    case Mode::Thumb:
        return kArm32;
    case Mode::Arm64:
        return arm64;
    }
    return kX86_16;
}

const char* flagsRegName(Mode mode) {
    switch (mode) {
    case Mode::X86_16:
        return "FLAGS";
    case Mode::X86_32:
        return "EFLAGS";
    case Mode::X86_64:
        return "RFLAGS";
    case Mode::Arm64:
        return "NZCV";
    default:
        return "CPSR";
    }
}

Bytes toLittleEndian(std::uint64_t value, std::size_t size) {
    Bytes out(size);
    for (std::size_t i = 0; i < size && i < 8; ++i) {
        out[i] = static_cast<std::uint8_t>(value >> (8U * i));
    }
    return out;
}

constexpr std::uint64_t kNoUntil = std::numeric_limits<std::uint64_t>::max();

} // namespace

struct Machine::Impl {
    Mode mode = Mode::X86_16;
    MachineOptions options;
    uc_engine* uc = nullptr;
    uc_hook hookWrite = 0;
    uc_hook hookCode = 0;
    uc_hook hookIntr = 0;
    uc_hook hookSyscall = 0;

    struct HistoryEntry {
        StepRecord record;
        bool exitedBefore = false;
        int exitCodeBefore = 0;
        std::size_t bytes = 0; ///< estimated memory this entry uses
    };
    std::deque<HistoryEntry> history;
    std::set<Address> breakpoints;
    std::string console;
    bool exited = false;
    int exitCode = 0;
    std::uint16_t programSize = 0;

    // State for the run in progress.
    StepRecord* current = nullptr;
    std::size_t currentBytes = 0;
    std::size_t historyBytes = 0;
    bool outputLimitHit = false;
    std::uint64_t executed = 0;
    std::uint64_t instructionLimit = 0;

    // The last instruction started and its latest write, to recognise a restart (see onCode).
    struct LastInstruction {
        std::uint64_t address = 0;
        std::uint64_t count = 0; ///< CX, ECX or RCX when it started
        std::uint64_t stack = 0; ///< SP, ESP or RSP when it started
        bool wrote = false;
        bool recorded = false; ///< the write is in the current record
        std::uint64_t writeAddress = 0;
        std::size_t writeSize = 0;
        std::uint64_t before = 0;
    } last;
    Address startPc = 0;
    bool stoppedAtBreakpoint = false;

    Impl() = default;
    ~Impl() {
        if (uc != nullptr) {
            uc_close(uc);
        }
    }
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    Impl(Impl&&) = delete;
    Impl& operator=(Impl&&) = delete;

    [[nodiscard]] std::uint64_t readReg(int id) const {
        std::uint64_t value = 0;
        uc_reg_read(uc, id, &value);
        return value;
    }
    void writeReg(int id, std::uint64_t value) const { uc_reg_write(uc, id, &value); }

    [[nodiscard]] std::vector<std::uint64_t> snapshot() const {
        std::vector<std::uint64_t> values;
        for (const auto& r : regTable(mode)) {
            values.push_back(readReg(r.id));
        }
        return values;
    }

    [[nodiscard]] bool thumbState() const {
        return (mode == Mode::Arm32 || mode == Mode::Thumb) &&
               ((readReg(UC_ARM_REG_CPSR) >> 5U) & 1U) != 0;
    }

    [[nodiscard]] Address pc() const {
        switch (mode) {
        case Mode::X86_16:
            return MemoryLayout::linear(static_cast<std::uint16_t>(readReg(UC_X86_REG_CS)),
                                        static_cast<std::uint16_t>(readReg(UC_X86_REG_IP)));
        case Mode::X86_32:
            return readReg(UC_X86_REG_EIP);
        case Mode::X86_64:
            return readReg(UC_X86_REG_RIP);
        case Mode::Arm32:
        case Mode::Thumb:
            return readReg(UC_ARM_REG_PC);
        case Mode::Arm64:
            return readReg(UC_ARM64_REG_PC);
        }
        return 0;
    }

    void initialRegisters() {
        for (const auto& r : regTable(mode)) {
            if (std::strcmp(r.name, "CS") == 0 || std::strcmp(r.name, "CPSR") == 0 ||
                std::strcmp(r.name, "PC") == 0) {
                continue; // set below; zeroing them first can confuse the emulator
            }
            writeReg(r.id, 0);
        }
        switch (mode) {
        case Mode::X86_16:
            for (const int seg : {UC_X86_REG_CS, UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS}) {
                writeReg(seg, MemoryLayout::kDosSegment);
            }
            writeReg(UC_X86_REG_IP, 0x0100);
            writeReg(UC_X86_REG_SP, 0xFFFE);
            writeReg(UC_X86_REG_CX, programSize);
            writeReg(UC_X86_REG_FLAGS, 0x0202);
            break;
        case Mode::X86_32:
            writeReg(UC_X86_REG_EIP, MemoryLayout::kFlatCode);
            writeReg(UC_X86_REG_ESP, MemoryLayout::kFlatStackTop);
            writeReg(UC_X86_REG_EFLAGS, 0x0202);
            break;
        case Mode::X86_64:
            writeReg(UC_X86_REG_RIP, MemoryLayout::kFlatCode);
            writeReg(UC_X86_REG_RSP, MemoryLayout::kFlatStackTop);
            writeReg(UC_X86_REG_RFLAGS, 0x0202);
            break;
        case Mode::Arm32:
        case Mode::Thumb:
            writeReg(UC_ARM_REG_SP, MemoryLayout::kFlatStackTop);
            writeReg(UC_ARM_REG_PC, MemoryLayout::kFlatCode);
            break;
        case Mode::Arm64:
            writeReg(UC_ARM64_REG_SP, MemoryLayout::kFlatStackTop);
            writeReg(UC_ARM64_REG_PC, MemoryLayout::kFlatCode);
            break;
        }
        history.clear();
        historyBytes = 0;
        exited = false;
        exitCode = 0;
    }

    void writeDosPsp() const {
        // Program Segment Prefix: INT 20h at offset 0, so a final RET ends the program
        // exactly like it does under DEBUG.COM. The stack starts with a 0000 return address.
        const std::uint8_t int20[2] = {0xCD, 0x20};
        uc_mem_write(uc, MemoryLayout::linear(MemoryLayout::kDosSegment, 0), int20, 2);
        const std::uint8_t zero[2] = {0, 0};
        uc_mem_write(uc, MemoryLayout::linear(MemoryLayout::kDosSegment, 0xFFFE), zero, 2);
    }

    /// Estimated memory one recorded write uses (the struct, two byte copies, allocator overhead).
    static std::size_t changeCost(std::size_t size) { return sizeof(MemoryChange) + 2 * size + 32; }

    /// Adds program output, up to options.consoleLimit; then stops the program (S3).
    void appendConsole(std::string_view text) {
        const std::size_t room =
            console.size() < options.consoleLimit ? options.consoleLimit - console.size() : 0;
        console.append(text.substr(0, room));
        if (text.size() > room && !outputLimitHit) {
            outputLimitHit = true;
            uc_emu_stop(uc);
        }
    }

    void finish(int code) {
        exited = true;
        exitCode = code;
        uc_emu_stop(uc);
    }

    [[nodiscard]] std::string readString(Address address, std::size_t length) const {
        std::string text(std::min<std::size_t>(length, 0x10000), '\0');
        if (!text.empty() && uc_mem_read(uc, address, text.data(), text.size()) != UC_ERR_OK) {
            return {};
        }
        return text;
    }

    // Unicorn keeps a translated copy of code it has run, and does not notice when we (not the
    // program) write to memory. Drop the copies, or the old instructions run again.
    void forgetTranslatedCode() { uc_ctl_flush_tb(uc); }

    // DOS services (INT 20h and INT 21h), enough for classic teaching programs.
    void dosInterrupt(std::uint32_t number) {
        if (number == 0x20) {
            finish(0);
            return;
        }
        if (number == 0x03) {
            stoppedAtBreakpoint = true;
            uc_emu_stop(uc);
            return;
        }
        if (number != 0x21) {
            appendConsole("[INT " + toHex(number, 2) + "h is not available in the sandbox]\n");
            return;
        }
        const auto ax = readReg(UC_X86_REG_AX);
        const auto ah = static_cast<unsigned>((ax >> 8U) & 0xFFU);
        switch (ah) {
        case 0x02:
            appendConsole(std::string(1, static_cast<char>(readReg(UC_X86_REG_DX) & 0xFFU)));
            break;
        case 0x09: {
            const auto ds = static_cast<std::uint16_t>(readReg(UC_X86_REG_DS));
            auto dx = static_cast<std::uint16_t>(readReg(UC_X86_REG_DX));
            std::string text;
            for (int i = 0; i < 0x10000; ++i, ++dx) {
                char c = 0;
                if (uc_mem_read(uc, MemoryLayout::linear(ds, dx), &c, 1) != UC_ERR_OK || c == '$') {
                    break;
                }
                text.push_back(c);
            }
            appendConsole(text);
            break;
        }
        case 0x30:
            writeReg(UC_X86_REG_AX, 0x0005);
            break; // report DOS 5.0
        case 0x4C:
            finish(static_cast<int>(ax & 0xFFU));
            break;
        default:
            appendConsole("[INT 21h function AH=" + toHex(ah, 2) +
                          "h is not available in the sandbox]\n");
            break;
        }
    }

    // Linux-style system calls (write and exit) so 32/64-bit and ARM programs can print.
    void linuxSyscall(std::uint64_t number, std::uint64_t a0, std::uint64_t a1, std::uint64_t a2,
                      std::uint64_t exitNr, std::uint64_t writeNr, int resultReg) {
        if (number == exitNr) {
            finish(static_cast<int>(a0 & 0xFFU));
        } else if (number == writeNr && (a0 == 1 || a0 == 2)) {
            appendConsole(readString(a1, a2));
            writeReg(resultReg, a2);
        } else {
            appendConsole("[system call " + std::to_string(number) +
                          " is not available in the sandbox]\n");
        }
    }

    static void onInterrupt(uc_engine* /*uc*/, std::uint32_t intno, void* user) {
        auto* self = static_cast<Impl*>(user);
        switch (self->mode) {
        case Mode::X86_16:
            self->dosInterrupt(intno);
            break;
        case Mode::X86_32:
            if (intno == 0x80) {
                self->linuxSyscall(self->readReg(UC_X86_REG_EAX), self->readReg(UC_X86_REG_EBX),
                                   self->readReg(UC_X86_REG_ECX), self->readReg(UC_X86_REG_EDX), 1,
                                   4, UC_X86_REG_EAX);
            } else if (intno == 3) {
                self->stoppedAtBreakpoint = true;
                uc_emu_stop(self->uc);
            }
            break;
        case Mode::X86_64:
            if (intno == 3) {
                self->stoppedAtBreakpoint = true;
                uc_emu_stop(self->uc);
            }
            break;
        case Mode::Arm32:
        case Mode::Thumb:
            if (intno == 2) {
                self->linuxSyscall(self->readReg(UC_ARM_REG_R7), self->readReg(UC_ARM_REG_R0),
                                   self->readReg(UC_ARM_REG_R1), self->readReg(UC_ARM_REG_R2), 1, 4,
                                   UC_ARM_REG_R0);
            }
            break;
        case Mode::Arm64:
            if (intno == 2) {
                self->linuxSyscall(self->readReg(UC_ARM64_REG_X8), self->readReg(UC_ARM64_REG_X0),
                                   self->readReg(UC_ARM64_REG_X1), self->readReg(UC_ARM64_REG_X2),
                                   93, 64, UC_ARM64_REG_X0);
            }
            break;
        }
    }

    static void onSyscall(uc_engine* /*uc*/, void* user) {
        auto* self = static_cast<Impl*>(user);
        self->linuxSyscall(self->readReg(UC_X86_REG_RAX), self->readReg(UC_X86_REG_RDI),
                           self->readReg(UC_X86_REG_RSI), self->readReg(UC_X86_REG_RDX), 60, 1,
                           UC_X86_REG_RAX);
    }

    static bool onMemWrite(uc_engine* uc, uc_mem_type /*type*/, std::uint64_t address, int size,
                           std::int64_t value, void* user) {
        auto* self = static_cast<Impl*>(user);
        if (self->current != nullptr && size > 0) {
            auto& last = self->last;
            last.wrote = true;
            last.recorded = false;
            last.writeAddress = address;
            last.writeSize = std::min<std::size_t>(static_cast<std::size_t>(size), 8);
            last.before = 0;
            uc_mem_read(uc, address, &last.before, last.writeSize);
        }
        if (self->current == nullptr || size <= 0 || !self->current->undoable) {
            return true;
        }
        const std::size_t cost = changeCost(static_cast<std::size_t>(size));
        if (self->currentBytes + cost > self->options.recordByteLimit) {
            // Too much to keep for undo: drop this record's changes instead of using
            // unbounded memory. Earlier history is cleared after the run, since undo
            // could no longer step back past this point.
            self->current->undoable = false;
            std::vector<MemoryChange>().swap(self->current->memory);
            return true;
        }
        self->currentBytes += cost;
        MemoryChange change;
        change.address = address;
        change.before.resize(static_cast<std::size_t>(size));
        uc_mem_read(uc, address, change.before.data(), change.before.size());
        change.after = toLittleEndian(static_cast<std::uint64_t>(value), change.before.size());
        self->current->memory.push_back(std::move(change));
        self->last.recorded = true;
        return true;
    }

    [[nodiscard]] std::pair<std::uint64_t, std::uint64_t> countAndStack() const {
        switch (mode) {
        case Mode::X86_16:
            return {readReg(UC_X86_REG_CX), readReg(UC_X86_REG_SP)};
        case Mode::X86_32:
            return {readReg(UC_X86_REG_ECX), readReg(UC_X86_REG_ESP)};
        case Mode::X86_64:
            return {readReg(UC_X86_REG_RCX), readReg(UC_X86_REG_RSP)};
        case Mode::Arm32:
        case Mode::Thumb:
        case Mode::Arm64:
            break;
        }
        return {0, 0};
    }

    /// An x86 instruction that writes close to the code is abandoned by Unicorn and started
    /// again. That second start is the same instruction: nothing was written and no register
    /// moved on (a REP instruction changes CX, a CALL to itself changes SP).
    [[nodiscard]] bool isRestart(std::uint64_t address) const {
        if (isArm(mode) || !last.wrote || address != last.address ||
            countAndStack() != std::pair{last.count, last.stack}) {
            return false;
        }
        std::uint64_t now = 0;
        uc_mem_read(uc, last.writeAddress, &now, last.writeSize);
        return now == last.before;
    }

    static void onCode(uc_engine* uc, std::uint64_t address, std::uint32_t /*size*/, void* user) {
        auto* self = static_cast<Impl*>(user);
        if (self->isRestart(address)) {
            if (self->last.recorded) { // it will be recorded again
                self->currentBytes -= changeCost(self->current->memory.back().before.size());
                self->current->memory.pop_back();
            }
            self->last.wrote = false;
            return;
        }
        // Counted here, not by Unicorn, which would count a restarted instruction twice.
        if (self->instructionLimit != 0 && self->executed == self->instructionLimit) {
            uc_emu_stop(uc);
            return;
        }
        if (self->executed > 0 && self->breakpoints.count(address) != 0) {
            self->stoppedAtBreakpoint = true;
            uc_emu_stop(uc);
            return;
        }
        ++self->executed;
        const auto [count, stack] = self->countAndStack();
        self->last = {};
        self->last.address = address;
        self->last.count = count;
        self->last.stack = stack;
    }

    [[nodiscard]] Address beginAddress() const {
        const Address begin = pc();
        return thumbState() ? (begin | 1U) : begin;
    }

    /// Runs up to `count` instructions and records what changed.
    std::pair<uc_err, StepRecord> execute(std::uint64_t count) {
        StepRecord record;
        record.startPc = pc();
        const auto before = snapshot();
        const bool exitedBefore = exited;
        const int exitCodeBefore = exitCode;
        current = &record;
        currentBytes = 0;
        outputLimitHit = false;
        executed = 0;
        instructionLimit = count;
        last = {};
        stoppedAtBreakpoint = false;
        const uc_err err = uc_emu_start(uc, beginAddress(), kNoUntil, 0, 0);
        current = nullptr;
        record.instructions = executed;
        const auto after = snapshot();
        const auto& table = regTable(mode);
        for (std::size_t i = 0; i < table.size(); ++i) {
            if (before[i] != after[i]) {
                record.registers.push_back({table[i].name, before[i], after[i]});
            }
        }
        if (!record.undoable) {
            history.clear();
            historyBytes = 0;
        } else if (!record.registers.empty() || !record.memory.empty() || exited != exitedBefore) {
            const std::size_t bytes = currentBytes + sizeof(HistoryEntry) +
                                      record.registers.size() * sizeof(RegisterChange);
            history.push_back({record, exitedBefore, exitCodeBefore, bytes});
            historyBytes += bytes;
            while (history.size() > 1 && (history.size() > options.historyLimit ||
                                          historyBytes > options.historyByteLimit)) {
                historyBytes -= history.front().bytes;
                history.pop_front();
            }
        }
        return {err, record};
    }
};

Machine::Machine(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
Machine::~Machine() = default;

Expected<std::unique_ptr<Machine>> Machine::create(Mode mode, MachineOptions options) {
    auto impl = std::make_unique<Impl>();
    impl->mode = mode;
    impl->options = options;
    uc_arch arch = UC_ARCH_X86;
    int ucMode = UC_MODE_16;
    switch (mode) {
    case Mode::X86_16:
        ucMode = UC_MODE_16;
        break;
    case Mode::X86_32:
        ucMode = UC_MODE_32;
        break;
    case Mode::X86_64:
        ucMode = UC_MODE_64;
        break;
    case Mode::Arm32:
        arch = UC_ARCH_ARM;
        ucMode = UC_MODE_ARM;
        break;
    case Mode::Thumb:
        arch = UC_ARCH_ARM;
        ucMode = UC_MODE_THUMB;
        break;
    case Mode::Arm64:
        arch = UC_ARCH_ARM64;
        ucMode = UC_MODE_ARM;
        break;
    }
    uc_err err = uc_open(arch, static_cast<uc_mode>(ucMode), &impl->uc);
    if (err != UC_ERR_OK) {
        impl->uc = nullptr;
        return Error{std::string("The sandbox could not start: ") + uc_strerror(err)};
    }
    if (mode == Mode::X86_16) {
        err = uc_mem_map(impl->uc, 0, 0x110000, UC_PROT_ALL); // 1 MB plus the 64 KB wrap area
    } else {
        err = uc_mem_map(impl->uc, MemoryLayout::kFlatBase, MemoryLayout::kFlatSize, UC_PROT_ALL);
    }
    if (err != UC_ERR_OK) {
        return Error{std::string("The sandbox could not reserve memory: ") + uc_strerror(err)};
    }
    Impl* raw = impl.get();
    uc_hook_add(raw->uc, &raw->hookWrite, UC_HOOK_MEM_WRITE,
                reinterpret_cast<void*>(&Impl::onMemWrite), raw, 1, 0);
    uc_hook_add(raw->uc, &raw->hookCode, UC_HOOK_CODE, reinterpret_cast<void*>(&Impl::onCode), raw,
                1, 0);
    uc_hook_add(raw->uc, &raw->hookIntr, UC_HOOK_INTR, reinterpret_cast<void*>(&Impl::onInterrupt),
                raw, 1, 0);
    if (mode == Mode::X86_64) {
        uc_hook_add(raw->uc, &raw->hookSyscall, UC_HOOK_INSN,
                    reinterpret_cast<void*>(&Impl::onSyscall), raw, 1, 0, UC_X86_INS_SYSCALL);
    }
    if (mode == Mode::X86_16) {
        raw->writeDosPsp();
    }
    if (mode == Mode::Thumb) {
        // Start in Thumb state by setting the T bit (bit 5) of CPSR.
        raw->writeReg(UC_ARM_REG_CPSR, raw->readReg(UC_ARM_REG_CPSR) | (1U << 5U));
    }
    raw->initialRegisters();
    if (mode == Mode::Thumb) {
        raw->writeReg(UC_ARM_REG_CPSR, raw->readReg(UC_ARM_REG_CPSR) | (1U << 5U));
    }
    return std::unique_ptr<Machine>(new Machine(std::move(impl)));
}

Mode Machine::mode() const noexcept {
    return impl_->mode;
}

RegisterSet Machine::registers() const {
    RegisterSet set;
    set.mode = impl_->mode;
    const auto& table = regTable(impl_->mode);
    const std::string flagsName = flagsRegName(impl_->mode);
    for (const auto& r : table) {
        const auto value = impl_->readReg(r.id);
        set.registers.push_back({r.name, value, r.bits});
        if (flagsName == r.name) {
            set.flagsValue = value;
        }
    }
    set.flags = decodeFlags(impl_->mode, set.flagsValue);
    return set;
}

Status Machine::setRegister(std::string_view name, std::uint64_t value) {
    const auto& table = regTable(impl_->mode);
    const auto it = std::find_if(table.begin(), table.end(), [&](const RegDef& r) {
        const std::string_view n(r.name);
        return std::equal(n.begin(), n.end(), name.begin(), name.end(),
                          [](char a, char b) { return (a | 0x20) == (b | 0x20); });
    });
    if (it == table.end()) {
        return Error{"There is no register called " + std::string(name) + " in " +
                     std::string(modeName(impl_->mode)) + " mode."};
    }
    if (it->bits < 64 && value >= (std::uint64_t{1} << it->bits)) {
        return Error{std::string(it->name) + " holds " + std::to_string(it->bits) +
                     " bits; the value " + toHex(value, 1) + " is too large."};
    }
    impl_->writeReg(it->id, value);
    return {};
}

Address Machine::pc() const {
    return impl_->pc();
}

Status Machine::setPc(Address address) {
    switch (impl_->mode) {
    case Mode::X86_16: {
        const Address base = static_cast<Address>(impl_->readReg(UC_X86_REG_CS)) << 4U;
        if (address < base || address - base > 0xFFFF) {
            return Error{"That address is outside the current code segment (CS)."};
        }
        impl_->writeReg(UC_X86_REG_IP, address - base);
        return {};
    }
    case Mode::X86_32:
        impl_->writeReg(UC_X86_REG_EIP, address);
        return {};
    case Mode::X86_64:
        impl_->writeReg(UC_X86_REG_RIP, address);
        return {};
    case Mode::Arm32:
    case Mode::Thumb:
        impl_->writeReg(UC_ARM_REG_PC, address);
        return {};
    case Mode::Arm64:
        impl_->writeReg(UC_ARM64_REG_PC, address);
        return {};
    }
    return {};
}

Expected<Bytes> Machine::readMemory(Address address, std::size_t size) const {
    Bytes data(size);
    if (size != 0 && uc_mem_read(impl_->uc, address, data.data(), size) != UC_ERR_OK) {
        return Error{"Memory at " + toHex(address, 8) + " is outside the sandbox."};
    }
    return data;
}

Status Machine::writeMemory(Address address, std::span<const std::uint8_t> bytes) {
    if (!bytes.empty() &&
        uc_mem_write(impl_->uc, address, bytes.data(), bytes.size()) != UC_ERR_OK) {
        return Error{"Memory at " + toHex(address, 8) + " is outside the sandbox."};
    }
    impl_->forgetTranslatedCode();
    return {};
}

Expected<StepRecord> Machine::step() {
    if (impl_->exited) {
        return Error{"The program has ended. Reload it or reset the registers to run again."};
    }
    auto [err, record] = impl_->execute(1);
    if (err != UC_ERR_OK) {
        return Error{std::string("The instruction at ") + toHex(record.startPc, 8) +
                     " stopped the CPU: " + uc_strerror(err)};
    }
    return record;
}

RunResult Machine::run(std::uint64_t limit) {
    RunResult result;
    if (impl_->exited) {
        result.reason = StopReason::Exited;
        result.message = "The program has already ended.";
        return result;
    }
    if (limit == 0) {
        limit = impl_->options.defaultRunLimit;
    }
    auto [err, record] = impl_->execute(limit);
    result.executed = record.instructions;
    if (err != UC_ERR_OK) {
        result.reason = StopReason::Fault;
        result.message =
            std::string("The CPU stopped at ") + toHex(impl_->pc(), 8) + ": " + uc_strerror(err);
    } else if (impl_->outputLimitHit) {
        result.reason = StopReason::Limit;
        result.message = "Stopped: the program printed more than " +
                         std::to_string(impl_->options.consoleLimit / 1024) +
                         " KB of text, the sandbox's limit.";
    } else if (impl_->stoppedAtBreakpoint) {
        result.reason = StopReason::Breakpoint;
        result.message = "Stopped at breakpoint " + toHex(impl_->pc(), 8) + ".";
    } else if (impl_->exited) {
        result.reason = StopReason::Exited;
        result.message = "The program ended with code " + std::to_string(impl_->exitCode) + ".";
    } else if (record.instructions >= limit) {
        result.reason = StopReason::Limit;
        result.message = "Stopped after " + std::to_string(limit) +
                         " instructions (the safety limit). Press Run again to continue.";
    } else {
        result.reason = StopReason::Completed;
    }
    if (!record.undoable) {
        result.message += std::string(result.message.empty() ? "" : " ") +
                          "This run changed too much memory to keep for Back, so Back cannot go "
                          "before this point.";
    }
    return result;
}

bool Machine::undo() {
    if (impl_->history.empty()) {
        return false;
    }
    const auto entry = std::move(impl_->history.back());
    impl_->history.pop_back();
    impl_->historyBytes -= entry.bytes;
    const auto& rec = entry.record;
    for (auto it = rec.memory.rbegin(); it != rec.memory.rend(); ++it) {
        uc_mem_write(impl_->uc, it->address, it->before.data(), it->before.size());
    }
    impl_->forgetTranslatedCode();
    const auto& table = regTable(impl_->mode);
    for (const auto& change : rec.registers) {
        const auto def = std::find_if(table.begin(), table.end(),
                                      [&](const RegDef& r) { return change.name == r.name; });
        if (def != table.end()) {
            impl_->writeReg(def->id, change.before);
        }
    }
    impl_->exited = entry.exitedBefore;
    impl_->exitCode = entry.exitCodeBefore;
    return true;
}

std::size_t Machine::historySize() const noexcept {
    return impl_->history.size();
}

const StepRecord* Machine::lastStep() const noexcept {
    return impl_->history.empty() ? nullptr : &impl_->history.back().record;
}

void Machine::addBreakpoint(Address address) {
    impl_->breakpoints.insert(address);
}
void Machine::removeBreakpoint(Address address) {
    impl_->breakpoints.erase(address);
}
void Machine::clearBreakpoints() {
    impl_->breakpoints.clear();
}
std::vector<Address> Machine::breakpoints() const {
    return {impl_->breakpoints.begin(), impl_->breakpoints.end()};
}

Status Machine::loadProgram(std::span<const std::uint8_t> bytes) {
    if (impl_->mode == Mode::X86_16) {
        if (bytes.size() > 0xFF00) {
            return Error{"A .COM program must fit in one 64 KB segment (at most FF00h bytes)."};
        }
        if (auto s = writeMemory(MemoryLayout::linear(MemoryLayout::kDosSegment, 0x100), bytes);
            !s) {
            return s;
        }
        impl_->writeDosPsp();
        impl_->programSize = static_cast<std::uint16_t>(bytes.size());
    } else {
        if (bytes.size() > MemoryLayout::kFlatStackTop - MemoryLayout::kFlatCode - 0x10000) {
            return Error{"The program is too large for the sandbox memory."};
        }
        if (auto s = writeMemory(MemoryLayout::kFlatCode, bytes); !s) {
            return s;
        }
    }
    impl_->console.clear();
    impl_->initialRegisters();
    if (impl_->mode == Mode::Thumb) {
        impl_->writeReg(UC_ARM_REG_CPSR, impl_->readReg(UC_ARM_REG_CPSR) | (1U << 5U));
    }
    return {};
}

void Machine::resetRegisters() {
    impl_->initialRegisters();
    if (impl_->mode == Mode::Thumb) {
        impl_->writeReg(UC_ARM_REG_CPSR, impl_->readReg(UC_ARM_REG_CPSR) | (1U << 5U));
    }
}

std::string Machine::takeConsoleOutput() {
    std::string out;
    out.swap(impl_->console);
    return out;
}

bool Machine::exited() const noexcept {
    return impl_->exited;
}
int Machine::exitCode() const noexcept {
    return impl_->exitCode;
}

} // namespace cpulab
