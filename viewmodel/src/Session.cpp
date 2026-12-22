// SPDX-License-Identifier: GPL-2.0-only
// Saving and opening a whole Debugger session (F-CLS2) and exporting the screen as text (F-CLS3).
//
// A session file is plain text, one item per line, so that a lecturer can read it and a damaged
// file is easy to spot:
//
//   ; CPU Lab session
//   cpulab-session 1
//   cpu x86-16
//   | mov ax, 5            <- source, one line each, as typed
//   program B80500CD20     <- the assembled bytes (they matter when there is no source)
//   register AX 0005       <- every register, in the order the Registers card shows them
//   breakpoint 00007853
//   memory 00007E00 3412   <- bytes that differ from a freshly loaded program
#include "cpulab/core/NumberTools.hpp"
#include "cpulab/viewmodel/DebuggerViewModel.hpp"
#include "cpulab/viewmodel/Format.hpp"
#include "cpulab/viewmodel/Text.hpp"

#include <algorithm>
#include <array>
#include <cctype>

namespace cpulab::viewmodel {

namespace {

constexpr std::string_view kMagic = "cpulab-session 1";
constexpr std::size_t kBytesPerLine = 32;
constexpr std::size_t kMaxChangedBytes = 4U << 20U; ///< keeps a session file below about 10 MB
constexpr std::size_t kMaxProgramBytes = 1U << 20U;
constexpr std::size_t kCompareChunk = 64U << 10U;
constexpr std::size_t kJoinGap = 8; ///< unchanged bytes this close together go on one line

constexpr std::array kModes{Mode::X86_16, Mode::X86_32, Mode::X86_64,
                            Mode::Arm32,  Mode::Thumb,  Mode::Arm64};

struct Region {
    Address start;
    Address size;
};

Region memoryRegion(Mode mode) {
    if (mode == Mode::X86_16) {
        return {0, 0x110000}; // 1 MB plus the 64 KB wrap area
    }
    return {MemoryLayout::kFlatBase, MemoryLayout::kFlatSize};
}

std::string packedHex(std::span<const std::uint8_t> bytes) {
    static constexpr char kDigits[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const auto b : bytes) {
        out += kDigits[b >> 4U];
        out += kDigits[b & 0xFU];
    }
    return out;
}

std::optional<std::vector<std::uint8_t>> parseBytes(std::string_view text) {
    if (text.empty() || text.size() % 2 != 0) {
        return std::nullopt;
    }
    auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    };
    std::vector<std::uint8_t> out;
    out.reserve(text.size() / 2);
    for (std::size_t i = 0; i < text.size(); i += 2) {
        const int hi = digit(text[i]);
        const int lo = digit(text[i + 1]);
        if (hi < 0 || lo < 0) {
            return std::nullopt;
        }
        out.push_back(static_cast<std::uint8_t>(hi * 16 + lo));
    }
    return out;
}

/// "word rest" -> {"word", "rest"}.
std::pair<std::string_view, std::string_view> firstWord(std::string_view line) {
    const auto space = line.find(' ');
    if (space == std::string_view::npos) {
        return {line, {}};
    }
    auto rest = line.substr(space + 1);
    while (!rest.empty() && rest.front() == ' ') {
        rest.remove_prefix(1);
    }
    return {line.substr(0, space), rest};
}

std::string lineError(std::size_t number, std::string_view why) {
    return fill(text("session.error.line"), {std::to_string(number), why});
}

} // namespace

struct DebuggerViewModel::SessionData {
    Mode mode = Mode::X86_16;
    std::string source;
    std::vector<std::uint8_t> program;
    std::vector<std::pair<std::string, std::uint64_t>> registers;
    std::vector<Address> breakpoints;
    std::vector<std::pair<Address, std::vector<std::uint8_t>>> memory;
};

Expected<std::string> DebuggerViewModel::saveSession() const {
    if (!machine_) {
        return Error{std::string(text("session.error.noMachine"))};
    }
    std::string out = "; CPU Lab session. Open it in CPU Lab: Debugger, Open.\n";
    out += kMagic;
    out += "\ncpu ";
    out += modeName(mode_);
    out += '\n';
    if (!source_.empty()) {
        // Every line, including the empty one after a final newline, so the source comes back
        // exactly as typed.
        std::string_view rest = source_;
        for (bool more = true; more;) {
            const auto end = rest.find('\n');
            const auto line = rest.substr(0, end);
            out += line.empty() ? "|" : "| ";
            out += line;
            out += '\n';
            more = end != std::string_view::npos;
            rest = more ? rest.substr(end + 1) : std::string_view{};
        }
    }
    for (std::size_t i = 0; i < program_.size(); i += kBytesPerLine) {
        const auto n = std::min(kBytesPerLine, program_.size() - i);
        out += "program " + packedHex(std::span(program_).subspan(i, n)) + '\n';
    }
    for (const auto& r : machine_->registers().registers) {
        out += "register " + r.name + ' ' + toHex(r.value, std::max(1U, r.bits / 4)) + '\n';
    }
    for (const auto bp : machine_->breakpoints()) {
        out += "breakpoint " + toHex(bp, 8) + '\n';
    }

    // Compare every byte with a freshly loaded copy of the same program.
    auto created = Machine::create(mode_);
    if (!created) {
        return Error{created.error()};
    }
    auto& baseline = *created.value();
    if (auto s = baseline.loadProgram(program_); !s) {
        return Error{s.error()};
    }
    const auto region = memoryRegion(mode_);
    std::size_t changed = 0;
    std::optional<Address> runStart;
    std::vector<std::uint8_t> run;
    std::size_t gap = 0;
    auto flush = [&] {
        if (!runStart) {
            return;
        }
        run.resize(run.size() - gap); // drop the unchanged bytes at the end
        for (std::size_t i = 0; i < run.size(); i += kBytesPerLine) {
            const auto n = std::min(kBytesPerLine, run.size() - i);
            out += "memory " + toHex(*runStart + i, 8) + ' ' +
                   packedHex(std::span(run).subspan(i, n)) + '\n';
        }
        runStart.reset();
        run.clear();
        gap = 0;
    };
    for (Address at = region.start; at < region.start + region.size; at += kCompareChunk) {
        const auto size = static_cast<std::size_t>(
            std::min<Address>(kCompareChunk, region.start + region.size - at));
        const auto now = machine_->readMemory(at, size);
        const auto then = baseline.readMemory(at, size);
        if (!now || !then) {
            return Error{now ? then.error() : now.error()};
        }
        if (std::equal(now->begin(), now->end(), then->begin(), then->end())) {
            // Nothing changed in this chunk, which is nearly always so: skip the byte loop. A
            // run from the chunk before ends here, as the loop would end it after kJoinGap bytes.
            flush();
            continue;
        }
        for (std::size_t i = 0; i < size; ++i) {
            const bool differs = (*now)[i] != (*then)[i];
            if (differs) {
                if (++changed > kMaxChangedBytes) {
                    return Error{std::string(text("session.error.tooMuchMemory"))};
                }
                if (!runStart) {
                    runStart = at + i;
                }
                run.push_back((*now)[i]);
                gap = 0;
            } else if (runStart) {
                if (gap < kJoinGap) {
                    run.push_back((*now)[i]);
                    ++gap;
                } else {
                    flush();
                }
            }
        }
    }
    flush();
    return out;
}

ActionResult DebuggerViewModel::openSession(std::string_view raw) {
    std::string all = normalizeNewlines(raw);
    if (all.rfind("\xEF\xBB\xBF", 0) == 0) { // UTF-8 byte order mark
        all.erase(0, 3);
    }
    SessionData data;
    bool sawMagic = false;
    bool sawCpu = false;
    std::string_view rest = all;
    for (std::size_t number = 1; !rest.empty(); ++number) {
        const auto end = rest.find('\n');
        const std::string_view line = rest.substr(0, end);
        rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
        if (!sawMagic) {
            if (line.empty() || line.front() == ';') {
                continue;
            }
            if (line != kMagic) {
                return finish({false, std::string(text("session.error.notSession"))});
            }
            sawMagic = true;
            continue;
        }
        if (!line.empty() && line.front() == '|') {
            auto source = line.substr(1);
            if (!source.empty() && source.front() == ' ') {
                source.remove_prefix(1);
            }
            data.source += source;
            data.source += '\n';
            continue;
        }
        if (line.empty() || line.front() == ';') {
            continue;
        }
        const auto [key, value] = firstWord(line);
        if (key == "cpu") {
            const auto it = std::find_if(kModes.begin(), kModes.end(),
                                         [&](Mode m) { return modeName(m) == value; });
            if (it == kModes.end()) {
                return finish({false, lineError(number, text("session.error.cpu"))});
            }
            data.mode = *it;
            sawCpu = true;
        } else if (key == "program") {
            const auto bytes = parseBytes(value);
            if (!bytes || data.program.size() + bytes->size() > kMaxProgramBytes) {
                return finish({false, lineError(number, text("session.error.bytes"))});
            }
            data.program.insert(data.program.end(), bytes->begin(), bytes->end());
        } else if (key == "register") {
            const auto [name, number2] = firstWord(value);
            const auto parsed = parseHex(number2);
            if (name.empty() || !parsed) {
                return finish({false, lineError(number, text("session.error.register"))});
            }
            data.registers.emplace_back(std::string(name), *parsed);
        } else if (key == "breakpoint") {
            const auto parsed = parseHex(value);
            if (!parsed) {
                return finish({false, lineError(number, text("session.error.address"))});
            }
            data.breakpoints.push_back(*parsed);
        } else if (key == "memory") {
            const auto [address, bytesText] = firstWord(value);
            const auto parsed = parseHex(address);
            const auto bytes = parseBytes(bytesText);
            if (!parsed || !bytes) {
                return finish({false, lineError(number, text("session.error.bytes"))});
            }
            data.memory.emplace_back(*parsed, *bytes);
        } else {
            return finish({false, lineError(number, text("session.error.unknown"))});
        }
    }
    if (!sawMagic) {
        return finish({false, std::string(text("session.error.notSession"))});
    }
    if (!sawCpu) {
        return finish({false, std::string(text("session.error.noCpu"))});
    }
    if (!data.source.empty()) {
        data.source.pop_back(); // the newline added after the last line
    }

    // Keep what is on screen, so that a file that cannot be applied changes nothing.
    auto backup = saveSession();
    const Mode oldMode = mode_;
    const std::string oldSource = source_;
    const std::vector<std::uint8_t> oldProgram = program_;
    auto result = applySession(data);
    if (!result.ok) {
        bool restored = false;
        if (backup) {
            const auto again = openSession(*backup);
            restored = again.ok;
        }
        if (!restored) {
            if (mode_ != oldMode) {
                (void)setMode(oldMode);
            }
            source_ = oldSource;
            program_ = oldProgram;
            (void)rebuild();
        }
        return finish(result);
    }
    return result;
}

ActionResult DebuggerViewModel::applySession(const SessionData& data) {
    if (data.mode != mode_) {
        (void)setMode(data.mode);
    }
    source_ = data.source;
    program_ = data.program;
    if (machine_) {
        machine_->clearBreakpoints();
    }
    if (auto r = rebuild(); !r.ok) {
        return r;
    }
    for (const auto& [address, bytes] : data.memory) {
        if (auto s = machine_->writeMemory(address, bytes); !s) {
            return {false, s.error()};
        }
    }
    // The machine's own order matters: on ARM, CPSR comes after PC so that Thumb state stays.
    for (const auto& [name, value] : data.registers) {
        if (auto s = machine_->setRegister(name, value); !s) {
            return {false, s.error()};
        }
    }
    for (const auto bp : data.breakpoints) {
        machine_->addBreakpoint(bp);
    }
    previous_.reset();
    lastStep_.reset();
    changedMemory_.clear();
    return finish({true, std::string(text("session.opened"))});
}

std::string DebuggerViewModel::exportText(Address memoryStart) const {
    std::string out;
    out += fill(text("export.title"), {modeName(mode_)});
    out += "\n\n";
    if (!machine_ || nothingToRun()) {
        out += text("export.empty");
        out += '\n';
        return out;
    }

    out += text("export.registers");
    out += '\n';
    // Like DEBUG's R command: a few registers to a line, fewer when they are 64 bits wide.
    const std::size_t perLine = wordSize(mode_) >= 8 ? 4 : 6;
    std::size_t column = 0;
    for (const auto& r : registers()) {
        out += "  " + r.name + '=' + r.value;
        if (++column == perLine) {
            out += '\n';
            column = 0;
        }
    }
    if (column != 0) {
        out += '\n';
    }
    out += '\n';

    out += text("export.flags");
    out += "\n  ";
    if (isX86(mode_)) {
        out += flagsLine();
    } else {
        bool first = true;
        for (const auto& f : flags()) {
            out += first ? "" : " ";
            out += f.symbol + '=' + (f.set ? '1' : '0');
            first = false;
        }
    }
    out += "\n\n";

    out += text("export.code");
    out += '\n';
    for (const auto& row : code()) {
        out += row.current ? "> " : "  ";
        out += row.breakpoint ? "* " : "  ";
        std::string bytes = row.bytesText;
        bytes.resize(std::max<std::size_t>(bytes.size(), 20), ' ');
        out += row.addressText + "  " + bytes + "  " + row.text + '\n';
    }
    out += '\n';

    const auto rows = memory(memoryStart, 8);
    out += fill(text("export.memory"),
                {rows.empty() ? toHex(memoryStart, 1) : rows.front().addressText});
    out += '\n';
    for (const auto& row : rows) {
        out += "  " + row.addressText + ' ';
        for (std::size_t i = 0; i < row.cells.size(); ++i) {
            out += (i == 8 ? "-" : " ") + row.cells[i];
        }
        out += "   " + row.ascii + '\n';
    }
    out += '\n';

    out += text("export.stack");
    out += '\n';
    for (const auto& row : stack(8)) {
        out += (row.top ? "> " : "  ") + row.addressText + "  " + row.valueText + '\n';
    }

    if (!output_.empty()) {
        out += '\n';
        out += text("export.output");
        out += '\n';
        out += output_;
        if (output_.back() != '\n') {
            out += '\n';
        }
    }
    return out;
}

} // namespace cpulab::viewmodel
