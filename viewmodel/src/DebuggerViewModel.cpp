// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/viewmodel/DebuggerViewModel.hpp"

#include "cpulab/core/Assembler.hpp"
#include "cpulab/core/DebugConsole.hpp"
#include "cpulab/viewmodel/Format.hpp"

#include <algorithm>

namespace cpulab::viewmodel {

namespace {

constexpr std::size_t kBytesPerRow = 16;
constexpr const char* kNoProgram =
    "No program yet. Type one in Source and assemble it, or load the example.";
constexpr std::size_t kOutputLimit = MachineOptions{}.consoleLimit;

std::string outputFullMessage() {
    return "Stopped: the program printed more than " + std::to_string(kOutputLimit / 1024) +
           " KB of text, the sandbox's limit.";
}

/// In 16-bit mode the disassembler and assembler work with offsets inside the code segment,
/// so jump targets read "0105" like in DEBUG.COM; everywhere else they use flat addresses.
Address segmentBase(Mode mode) {
    return mode == Mode::X86_16 ? MemoryLayout::linear(MemoryLayout::kDosSegment, 0) : 0;
}

std::string stackRegister(Mode mode) {
    switch (mode) {
    case Mode::X86_16:
        return "SP";
    case Mode::X86_32:
        return "ESP";
    case Mode::X86_64:
        return "RSP";
    case Mode::Arm32:
    case Mode::Thumb:
    case Mode::Arm64:
        return "SP";
    }
    return "SP";
}

/// Removes comments so the assembler only sees instructions. Keystone would read ';' as
/// "next instruction" and '@' as an error, but students expect both to start a comment.
/// Lines are kept, so later error messages can still name a line.
std::string stripComments(Mode mode, std::string_view source) {
    std::string out;
    out.reserve(source.size());
    bool inString = false;
    bool inComment = false;
    bool lineStart = true;
    for (std::size_t i = 0; i < source.size(); ++i) {
        const char c = source[i];
        if (c == '\n') {
            out += c;
            inString = false;
            inComment = false;
            lineStart = true;
            continue;
        }
        if (inComment) {
            continue;
        }
        if (inString) {
            out += c;
            if (c == '\\' && i + 1 < source.size() && source[i + 1] != '\n') {
                out += source[++i];
            } else if (c == '"') {
                inString = false;
            }
            continue;
        }
        const bool slashSlash = c == '/' && i + 1 < source.size() && source[i + 1] == '/';
        const bool hashAtStart = c == '#' && lineStart;
        if (c == ';' || slashSlash || hashAtStart || (c == '@' && isArm(mode))) {
            inComment = true;
            continue;
        }
        if (c == '"') {
            inString = true;
        }
        if (c != ' ' && c != '\t') {
            lineStart = false;
        }
        out += c;
    }
    return out;
}

std::uint64_t littleEndian(std::span<const std::uint8_t> bytes) {
    std::uint64_t value = 0;
    for (std::size_t i = bytes.size(); i > 0; --i) {
        value = (value << 8U) | bytes[i - 1];
    }
    return value;
}

} // namespace

DebuggerViewModel::DebuggerViewModel(Mode mode) : mode_(mode), disassembler_(mode) {}
DebuggerViewModel::~DebuggerViewModel() = default;

Expected<std::unique_ptr<DebuggerViewModel>> DebuggerViewModel::create(Mode mode) {
    std::unique_ptr<DebuggerViewModel> vm(new DebuggerViewModel(mode));
    // The Debugger starts empty; sampleProgram() is loaded only when the user asks for it.
    if (const auto r = vm->rebuild(); !r.ok) {
        return Error{r.message};
    }
    return vm;
}

std::string DebuggerViewModel::sampleProgram(Mode mode) {
    switch (mode) {
    case Mode::X86_16:
        return "; Print a message with DOS, then end the program.\n"
               "    mov dx, msg      ; DX = address of the text\n"
               "    mov ah, 9        ; DOS function 9: print text up to '$'\n"
               "    int 0x21         ; call DOS\n"
               "    int 0x20         ; end the program\n"
               "msg:\n"
               "    .ascii \"Hello, world!$\"\n";
    case Mode::X86_32:
        return "; Linux-style system calls: write(1, msg, 14), then exit(0).\n"
               "    mov eax, 4       ; system call 4: write\n"
               "    mov ebx, 1       ; to the screen\n"
               "    mov ecx, msg     ; address of the text\n"
               "    mov edx, 14      ; number of bytes\n"
               "    int 0x80\n"
               "    mov eax, 1       ; system call 1: exit\n"
               "    xor ebx, ebx     ; exit code 0\n"
               "    int 0x80\n"
               "msg:\n"
               "    .ascii \"Hello, world!\\n\"\n";
    case Mode::X86_64:
        return "; Linux-style system calls: write(1, msg, 14), then exit(0).\n"
               "    mov rax, 1       ; system call 1: write\n"
               "    mov rdi, 1       ; to the screen\n"
               "    lea rsi, [rip + msg]\n"
               "    mov rdx, 14      ; number of bytes\n"
               "    syscall\n"
               "    mov rax, 60      ; system call 60: exit\n"
               "    xor rdi, rdi     ; exit code 0\n"
               "    syscall\n"
               "msg:\n"
               "    .ascii \"Hello, world!\\n\"\n";
    case Mode::Arm32:
        return "@ Linux-style system calls: write(1, msg, 14), then exit(0).\n"
               "    mov r7, #4       @ system call 4: write\n"
               "    mov r0, #1       @ to the screen\n"
               "    adr r1, msg      @ address of the text\n"
               "    mov r2, #14      @ number of bytes\n"
               "    svc #0\n"
               "    mov r7, #1       @ system call 1: exit\n"
               "    mov r0, #0       @ exit code 0\n"
               "    svc #0\n"
               "msg:\n"
               "    .ascii \"Hello, world!\\n\"\n";
    case Mode::Thumb:
        return "@ Thumb: the same program with 16-bit instructions.\n"
               "    movs r7, #4      @ system call 4: write\n"
               "    movs r0, #1      @ to the screen\n"
               "    adr r1, msg      @ address of the text\n"
               "    movs r2, #14     @ number of bytes\n"
               "    svc #0\n"
               "    movs r7, #1      @ system call 1: exit\n"
               "    movs r0, #0      @ exit code 0\n"
               "    svc #0\n"
               "    .align 2\n"
               "msg:\n"
               "    .ascii \"Hello, world!\\n\"\n";
    case Mode::Arm64:
        return "// Linux-style system calls: write(1, msg, 14), then exit(0).\n"
               "    mov x8, #64      // system call 64: write\n"
               "    mov x0, #1       // to the screen\n"
               "    adr x1, msg      // address of the text\n"
               "    mov x2, #14      // number of bytes\n"
               "    svc #0\n"
               "    mov x8, #93      // system call 93: exit\n"
               "    mov x0, #0       // exit code 0\n"
               "    svc #0\n"
               "msg:\n"
               "    .ascii \"Hello, world!\\n\"\n";
    }
    return {};
}

Address DebuggerViewModel::programStart(Mode mode) {
    return mode == Mode::X86_16 ? MemoryLayout::linear(MemoryLayout::kDosSegment, 0x100)
                                : MemoryLayout::kFlatCode;
}

ActionResult DebuggerViewModel::finish(ActionResult result) {
    status_ = result.message;
    return result;
}

ActionResult DebuggerViewModel::rebuild() {
    if (machine_) {
        savedBreakpoints_ = machine_->breakpoints();
    }
    console_.reset();
    auto created = Machine::create(mode_);
    if (!created) {
        machine_.reset();
        return finish({false, created.error()});
    }
    machine_ = std::move(created).value();
    if (auto s = machine_->loadProgram(program_); !s) {
        return finish({false, s.error()});
    }
    for (const auto bp : savedBreakpoints_) {
        machine_->addBreakpoint(bp);
    }
    console_ = std::make_unique<DebugConsole>(*machine_);
    previous_.reset();
    lastStep_.reset();
    changedMemory_.clear();
    output_.clear();
    instructions_ = 0;
    if (program_.empty()) {
        return finish({true, kNoProgram});
    }
    return finish({true, "Ready. Press Step to run one instruction, or Run to run them all."});
}

ActionResult DebuggerViewModel::setMode(Mode mode) {
    mode_ = mode;
    disassembler_ = Disassembler(mode);
    machine_.reset();
    console_.reset();
    savedBreakpoints_.clear();
    source_.clear();
    program_.clear();
    return rebuild();
}

ActionResult DebuggerViewModel::loadSource(std::string_view text) {
    const std::string source = normalizeNewlines(text);
    const Assembler assembler(mode_);
    const Address at = programStart(mode_) - segmentBase(mode_);
    auto code = assembler.assemble(stripComments(mode_, source), at);
    if (!code) {
        return finish({false, code.error()});
    }
    if (code->empty()) {
        return finish({false, "There are no instructions to load."});
    }
    source_ = source;
    program_ = std::move(code).value();
    if (machine_) {
        machine_->clearBreakpoints();
    }
    return rebuild();
}

ActionResult DebuggerViewModel::loadBinary(std::span<const std::uint8_t> bytes) {
    if (bytes.empty()) {
        return finish({false, "The file is empty."});
    }
    std::vector<std::uint8_t> previousProgram = program_;
    program_.assign(bytes.begin(), bytes.end());
    if (machine_) {
        machine_->clearBreakpoints();
    }
    auto result = rebuild();
    if (!result.ok) {
        program_ = std::move(previousProgram); // keep the old program usable
        rebuild();
        return finish(result);
    }
    source_.clear();
    return result;
}

ActionResult DebuggerViewModel::reset() {
    return rebuild();
}

void DebuggerViewModel::beforeAction() {
    previous_ = machine_->registers();
    lastStep_.reset();
    changedMemory_.clear();
}

void DebuggerViewModel::afterAction(bool fromStepRecord) {
    // The machine limits what one run prints; output_ keeps every run, so limit it too (S3).
    const std::string printed = machine_->takeConsoleOutput();
    const std::size_t room = kOutputLimit - std::min(output_.size(), kOutputLimit);
    output_.append(printed, 0, room);
    outputDropped_ = printed.size() > room;
    if (!fromStepRecord) {
        return;
    }
    if (const auto* record = machine_->lastStep()) {
        for (const auto& change : record->memory) {
            for (std::size_t i = 0; i < change.after.size(); ++i) {
                changedMemory_.insert(change.address + i);
            }
        }
    }
}

// Nothing was assembled or opened, and nothing was typed into memory at the next instruction.
bool DebuggerViewModel::nothingToRun() const {
    if (!program_.empty() || !machine_) {
        return false;
    }
    const auto bytes = machine_->readMemory(machine_->pc(), kBytesPerRow);
    return bytes && std::all_of(bytes->begin(), bytes->end(), [](auto b) { return b == 0; });
}

ActionResult DebuggerViewModel::step() {
    if (!machine_) {
        return finish({false, "No program is loaded."});
    }
    if (nothingToRun()) {
        return finish({true, kNoProgram});
    }
    if (machine_->exited()) {
        return finish({false, "The program has ended. Press Reset to start it again."});
    }
    std::string text;
    const Address at = machine_->pc();
    if (auto bytes = machine_->readMemory(at, kBytesPerRow)) {
        if (auto ins = disassembler_.decodeOne(*bytes, at - segmentBase(mode_))) {
            text = ins->text();
        }
    }
    beforeAction();
    auto record = machine_->step();
    if (!record) {
        afterAction(false);
        return finish({false, record.error()});
    }
    instructions_ += record->instructions;
    if (record->instructions == 1 && previous_) {
        lastStep_ = LastStep{record->startPc, *previous_, record->memory};
    }
    afterAction(true);
    if (outputDropped_) {
        return finish({true, outputFullMessage()});
    }
    if (machine_->exited()) {
        return finish(
            {true, "The program ended with code " + std::to_string(machine_->exitCode()) + "."});
    }
    return finish({true, text.empty() ? "Ran one instruction." : "Ran " + text + "."});
}

ActionResult DebuggerViewModel::run() {
    if (!machine_) {
        return finish({false, "No program is loaded."});
    }
    if (nothingToRun()) {
        return finish({true, kNoProgram});
    }
    beforeAction();
    const auto result = machine_->run();
    instructions_ += result.executed;
    afterAction(result.executed > 0);
    const bool ok = result.reason != StopReason::Fault;
    if (ok && outputDropped_) {
        return finish({true, outputFullMessage()});
    }
    return finish({ok, result.message.empty() ? "Finished." : result.message});
}

bool DebuggerViewModel::canStepBack() const {
    return machine_ && machine_->historySize() > 0;
}

bool DebuggerViewModel::finished() const {
    return machine_ && machine_->exited();
}

ActionResult DebuggerViewModel::stepBack() {
    if (!canStepBack()) {
        return finish({false, "There is nothing to undo."});
    }
    std::set<Address> undone;
    std::uint64_t count = 0;
    if (const auto* record = machine_->lastStep()) {
        count = record->instructions;
        for (const auto& change : record->memory) {
            for (std::size_t i = 0; i < change.before.size(); ++i) {
                undone.insert(change.address + i);
            }
        }
    }
    beforeAction();
    if (!machine_->undo()) {
        return finish({false, "There is nothing to undo."});
    }
    instructions_ -= std::min(instructions_, count);
    changedMemory_ = std::move(undone);
    return finish({true, "Went back one step."});
}

void DebuggerViewModel::toggleBreakpoint(Address address) {
    if (!machine_) {
        return;
    }
    const auto list = machine_->breakpoints();
    if (std::find(list.begin(), list.end(), address) != list.end()) {
        machine_->removeBreakpoint(address);
    } else {
        machine_->addBreakpoint(address);
    }
}

std::vector<Address> DebuggerViewModel::breakpoints() const {
    return machine_ ? machine_->breakpoints() : std::vector<Address>{};
}

Address DebuggerViewModel::pc() const {
    return machine_ ? machine_->pc() : 0;
}

std::vector<RegisterRow> DebuggerViewModel::registers() const {
    std::vector<RegisterRow> rows;
    if (!machine_) {
        return rows;
    }
    const auto set = machine_->registers();
    rows.reserve(set.registers.size());
    for (const auto& r : set.registers) {
        RegisterRow row;
        row.name = r.name;
        row.bits = r.bits;
        row.value = hex(r.value, std::max(1U, r.bits / 4));
        row.changed = previous_ && previous_->value(r.name) != r.value;
        rows.push_back(std::move(row));
    }
    return rows;
}

std::vector<FlagRow> DebuggerViewModel::flags() const {
    std::vector<FlagRow> rows;
    if (!machine_) {
        return rows;
    }
    const auto set = machine_->registers();
    for (const auto& f : set.flags) {
        FlagRow row;
        row.symbol = f.symbol;
        row.name = f.name;
        row.meaning = f.meaning;
        row.debugText = f.debugText;
        row.set = f.set;
        row.changed = previous_ && previous_->flag(f.symbol) != f.set;
        rows.push_back(std::move(row));
    }
    return rows;
}

std::string DebuggerViewModel::flagsLine() const {
    return machine_ ? machine_->registers().debugFlagLine() : std::string{};
}

std::vector<CodeRow> DebuggerViewModel::code(std::size_t maxRows) const {
    std::vector<CodeRow> rows;
    if (!machine_ || maxRows == 0 || nothingToRun()) {
        return rows;
    }
    const Address base = segmentBase(mode_);
    const Address current = machine_->pc();
    const auto bps = machine_->breakpoints();
    auto addRange = [&](Address start, std::size_t length, std::size_t count) {
        auto bytes = machine_->readMemory(start, length);
        if (!bytes) {
            return;
        }
        for (const auto& ins : disassembler_.disassemble(*bytes, start - base, count)) {
            const Address linear = ins.address + base;
            if (std::any_of(rows.begin(), rows.end(),
                            [&](const CodeRow& r) { return r.address == linear; })) {
                continue;
            }
            CodeRow row;
            row.address = linear;
            row.addressText = address(mode_, linear);
            row.bytesText = hexBytes(ins.bytes);
            row.text = ins.text();
            row.current = linear == current;
            row.breakpoint = std::find(bps.begin(), bps.end(), linear) != bps.end();
            row.branch = ins.isBranch();
            rows.push_back(std::move(row));
        }
    };
    const Address start = programStart(mode_);
    addRange(start, program_.size(), maxRows);
    const bool inProgram = current >= start && current < start + program_.size();
    if (!inProgram && !machine_->exited()) {
        addRange(current, kBytesPerRow * 4, 8); // the program jumped elsewhere: show that too
        std::sort(rows.begin(), rows.end(),
                  [](const CodeRow& a, const CodeRow& b) { return a.address < b.address; });
    }
    return rows;
}

std::vector<MemoryRow> DebuggerViewModel::memory(Address start, std::size_t rows) const {
    std::vector<MemoryRow> out;
    if (!machine_) {
        return out;
    }
    out.reserve(rows);
    for (std::size_t r = 0; r < rows; ++r) {
        MemoryRow row;
        row.address = start + r * kBytesPerRow;
        row.addressText = address(mode_, row.address);
        auto bytes = machine_->readMemory(row.address, kBytesPerRow);
        for (std::size_t i = 0; i < kBytesPerRow; ++i) {
            if (bytes) {
                row.cells.push_back(hex((*bytes)[i], 2));
            } else {
                row.cells.emplace_back("??");
            }
            row.changed.push_back(changedMemory_.contains(row.address + i));
        }
        row.ascii = bytes ? asciiColumn(*bytes) : std::string(kBytesPerRow, ' ');
        out.push_back(std::move(row));
    }
    return out;
}

std::vector<StackRow> DebuggerViewModel::stack(std::size_t rows) const {
    std::vector<StackRow> out;
    if (!machine_) {
        return out;
    }
    const auto set = machine_->registers();
    Address sp = set.value(stackRegister(mode_)).value_or(0);
    if (mode_ == Mode::X86_16) {
        sp = MemoryLayout::linear(static_cast<std::uint16_t>(set.value("SS").value_or(0)),
                                  static_cast<std::uint16_t>(sp));
    }
    const unsigned width = mode_ == Mode::X86_16 ? 2U : wordSize(mode_);
    for (std::size_t i = 0; i < rows; ++i) {
        const Address at = sp + i * width;
        auto bytes = machine_->readMemory(at, width);
        if (!bytes) {
            break;
        }
        out.push_back({address(mode_, at), hex(littleEndian(*bytes), width * 2), i == 0});
    }
    return out;
}

std::vector<AnatomyRow> DebuggerViewModel::anatomy() const {
    std::vector<AnatomyRow> rows;
    if (!machine_) {
        return rows;
    }
    const Address at = machine_->pc();
    auto bytes = machine_->readMemory(at, kBytesPerRow);
    if (!bytes) {
        return rows;
    }
    auto parts = disassembler_.anatomy(*bytes, at - segmentBase(mode_));
    if (!parts) {
        rows.push_back({"Unknown", hexBytes(std::span(*bytes).first(1)), parts.error()});
        return rows;
    }
    for (const auto& p : *parts) {
        const auto first = std::min(p.offset, bytes->size());
        const auto length = std::min(p.length, bytes->size() - first);
        rows.push_back({p.name, hexBytes(std::span(*bytes).subspan(first, length)), p.explanation});
    }
    return rows;
}

std::string DebuggerViewModel::consolePrompt() const {
    return console_ ? console_->prompt() : "-";
}

Expected<std::string> DebuggerViewModel::sourceFromMemory() const {
    const Address start = programStart(mode_);
    Address end = start + program_.size();
    if (console_) {
        end = std::max(end, console_->writtenEnd());
    }
    if (!machine_ || end <= start) {
        return Error{"There is no program to copy. Type one with A first; it has to start at " +
                     address(mode_, start) + "."};
    }
    if (end - start > 0x10000) {
        return Error{"The program is too long to copy to Source (more than 64 KB)."};
    }
    const auto bytes = machine_->readMemory(start, static_cast<std::size_t>(end - start));
    if (!bytes) {
        return Error{bytes.error()};
    }
    const Assembler assembler(mode_);
    const Address first = start - segmentBase(mode_);
    std::string source;
    for (std::size_t at = 0; at < bytes->size();) {
        const auto rest = std::span<const std::uint8_t>(*bytes).subspan(at);
        // A long stretch of zeros (the gap before data) is one line, not many instructions.
        const auto nonZero = std::find_if(rest.begin(), rest.end(), [](auto b) { return b != 0; });
        if (const auto zeros = static_cast<std::size_t>(nonZero - rest.begin()); zeros >= 8) {
            const std::size_t skip = isArm(mode_) ? zeros - zeros % 4 : zeros;
            source += ".fill " + std::to_string(skip) + ", 1, 0\n";
            at += skip;
            continue;
        }
        const auto ins = disassembler_.decodeOne(rest, first + at);
        const std::size_t length = ins ? ins->bytes.size() : 1;
        // Keep the instruction only if assembling its text gives the same bytes back.
        const auto back = ins ? assembler.assemble(ins->text(), first + at)
                              : Expected<Bytes>(Error{"not an instruction"});
        if (back && *back == ins->bytes) {
            source += ins->text() + "\n";
        } else {
            for (std::size_t i = 0; i < length; ++i) {
                source += ".byte " + std::to_string(rest[i]) + "\n";
            }
        }
        at += length;
    }
    if (const auto whole = assembler.assemble(source, first); !whole || *whole != *bytes) {
        return Error{"This code cannot be written out as source."};
    }
    return source;
}

std::string DebuggerViewModel::sourceHint() {
    return "Type a program\n"
           "here, then press\n"
           "Ctrl+Enter.\n\n"
           "Or type A 100 in\n"
           "the DEBUG console\n"
           "below (x86-16).\n\n"
           "Or press Example\n"
           "or Open.";
}

std::string DebuggerViewModel::consoleHint() const {
    const std::string prompt = consolePrompt();
    if (prompt == "-") {
        return "Command: R, A, D, T. Type ? for help.";
    }
    if (prompt == ":") {
        return "New value, or Enter to keep the old one.";
    }
    return "Empty line + Enter to finish.";
}

std::string DebuggerViewModel::console(std::string_view line) {
    if (!console_) {
        return "^ Error: No program is loaded.\n";
    }
    beforeAction();
    std::string out = console_->execute(line);
    afterAction(false);
    return out;
}

} // namespace cpulab::viewmodel
