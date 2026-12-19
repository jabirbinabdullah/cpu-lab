// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/DebugConsole.hpp"

#include "cpulab/core/Assembler.hpp"
#include "cpulab/core/Disassembler.hpp"
#include "cpulab/core/NumberTools.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <vector>

namespace cpulab {

namespace {

constexpr std::string_view kHelp =
    "A [address]            assemble, one instruction per line, empty line to stop\n"
    "U [range]              unassemble (show instructions)\n"
    "R [register [value]]   show registers, or change one\n"
    "T [=address] [count]   trace: run one instruction (or count)\n"
    "P [=address] [count]   proceed: like T, but runs CALL, INT and LOOP to the end\n"
    "G [=address] [stops]   go: run until a stop address or the end\n"
    "D [range]              dump memory as hex and text\n"
    "E address list         enter bytes or 'text' into memory\n"
    "F range list           fill memory with a pattern\n"
    "M range address        move (copy) memory\n"
    "C range address        compare two memory areas\n"
    "S range list           search memory\n"
    "H value1 value2        hex sum and difference\n"
    "BACK                   undo the last T, P or G (CPU Lab extra)\n"
    "Q                      quit\n"
    "A range is: start end, or start L length. Numbers are hexadecimal.\n";

std::string upper(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return out;
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())) != 0) {
        s.remove_prefix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())) != 0) {
        s.remove_suffix(1);
    }
    return s;
}

/// Splits arguments on spaces and commas, keeping 'quoted text' as one token
/// and splitting "L10" into "L" and "10".
std::vector<std::string> tokens(std::string_view s) {
    std::vector<std::string> out;
    std::size_t i = 0;
    while (i < s.size()) {
        const char c = s[i];
        if (std::isspace(static_cast<unsigned char>(c)) != 0 || c == ',') {
            ++i;
            continue;
        }
        if (c == '\'' || c == '"') {
            const std::size_t end = s.find(c, i + 1);
            const std::size_t stop = end == std::string_view::npos ? s.size() : end;
            out.emplace_back(s.substr(i, stop - i + 1));
            i = stop + 1;
            continue;
        }
        if (c == '=') {
            std::size_t j = i + 1;
            while (j < s.size() && std::isspace(static_cast<unsigned char>(s[j])) == 0 &&
                   s[j] != ',') {
                ++j;
            }
            out.emplace_back(s.substr(i, j - i));
            i = j;
            continue;
        }
        std::size_t j = i;
        while (j < s.size() && std::isspace(static_cast<unsigned char>(s[j])) == 0 && s[j] != ',' &&
               s[j] != '\'' && s[j] != '"') {
            ++j;
        }
        std::string tok(s.substr(i, j - i));
        if (tok.size() > 1 && (tok[0] == 'L' || tok[0] == 'l') && parseHex(tok.substr(1))) {
            out.emplace_back("L");
            out.push_back(tok.substr(1));
        } else {
            out.push_back(std::move(tok));
        }
        i = j;
    }
    return out;
}

/// Turns Capstone's "mov ax, 0x1234" into DEBUG's "MOV     AX,1234".
std::string debugStyle(const Instruction& insn) {
    std::string ops = upper(insn.operands);
    std::string cleaned;
    for (std::size_t i = 0; i < ops.size(); ++i) {
        if (ops.compare(i, 2, "0X") == 0) {
            ++i;
            continue;
        }
        if (ops[i] == ' ' && i > 0 && ops[i - 1] == ',') {
            continue;
        }
        cleaned.push_back(ops[i]);
    }
    std::string mnemonic = upper(insn.mnemonic);
    if (!cleaned.empty()) {
        mnemonic.resize(std::max<std::size_t>(mnemonic.size() + 1, 8), ' ');
    }
    return mnemonic + cleaned;
}

std::string error(std::string_view message) {
    return "^ Error: " + std::string(message) + "\n";
}

/// Bytes from a list such as "41 42 'hi'" (the E, F and S commands).
std::optional<Bytes> byteList(const std::vector<std::string>& toks, std::size_t from) {
    Bytes out;
    for (std::size_t i = from; i < toks.size(); ++i) {
        const auto& t = toks[i];
        if (!t.empty() && (t[0] == '\'' || t[0] == '"')) {
            const std::size_t end = t.size() > 1 && t.back() == t[0] ? t.size() - 1 : t.size();
            out.insert(out.end(), t.begin() + 1, t.begin() + static_cast<std::ptrdiff_t>(end));
            continue;
        }
        const auto v = parseHex(t);
        if (!v || *v > 0xFF) {
            return std::nullopt;
        }
        out.push_back(static_cast<std::uint8_t>(*v));
    }
    return out;
}

} // namespace

DebugConsole::DebugConsole(Machine& machine)
    : machine_(machine), x86_16_(machine.mode() == Mode::X86_16) {}

std::string DebugConsole::prompt() const {
    if (changingRegister_) {
        return ":";
    }
    return assembling_ ? formatLocation(*assembling_) + " " : "-";
}

std::uint16_t DebugConsole::segmentRegister(std::string_view name) const {
    return static_cast<std::uint16_t>(machine_.registers().value(name).value_or(0));
}

Address DebugConsole::linear(const Location& loc) const {
    return x86_16_ ? MemoryLayout::linear(loc.segment, static_cast<std::uint16_t>(loc.offset))
                   : loc.offset;
}

std::string DebugConsole::formatLocation(const Location& loc) const {
    if (x86_16_) {
        return toHex(loc.segment, 4) + ":" + toHex(loc.offset & 0xFFFFU, 4);
    }
    return toHex(loc.offset, wordSize(machine_.mode()) == 8 ? 16 : 8);
}

DebugConsole::Location DebugConsole::codeLocation() const {
    if (x86_16_) {
        return {segmentRegister("CS"), machine_.registers().value("IP").value_or(0)};
    }
    return {0, machine_.pc()};
}

std::optional<DebugConsole::Location>
DebugConsole::parseLocation(std::string_view text, std::string_view defaultSegment) const {
    text = trim(text);
    if (!x86_16_) {
        const auto v = parseHex(text);
        if (!v) {
            return std::nullopt;
        }
        return Location{0, *v};
    }
    std::uint16_t segment = segmentRegister(defaultSegment);
    const auto colon = text.find(':');
    if (colon != std::string_view::npos) {
        const std::string segText = upper(trim(text.substr(0, colon)));
        if (segText == "CS" || segText == "DS" || segText == "ES" || segText == "SS") {
            segment = segmentRegister(segText);
        } else if (const auto s = parseHex(segText); s && *s <= 0xFFFF) {
            segment = static_cast<std::uint16_t>(*s);
        } else {
            return std::nullopt;
        }
        text = text.substr(colon + 1);
    }
    const auto off = parseHex(text);
    if (!off || *off > 0xFFFF) {
        return std::nullopt;
    }
    return Location{segment, *off};
}

std::string DebugConsole::execute(std::string_view line) {
    if (assembling_) {
        return assembleLine(line);
    }
    if (changingRegister_) {
        const std::string name = *changingRegister_;
        changingRegister_.reset();
        line = trim(line);
        if (line.empty()) {
            return {}; // keep the old value, as DEBUG.COM does
        }
        return cmdRegister(name + ' ' + std::string(line));
    }
    line = trim(line);
    if (line.empty()) {
        return {};
    }
    const std::string word = upper(line.substr(0, line.find_first_of(" \t")));
    if (word == "BACK") {
        return cmdBack();
    }
    if (word == "HELP") {
        return std::string(kHelp);
    }
    const char cmd = static_cast<char>(std::toupper(static_cast<unsigned char>(line[0])));
    const std::string_view args = line.substr(1);
    std::string out;
    switch (cmd) {
    case 'A':
        out = cmdAssemble(args);
        break;
    case 'U':
        out = cmdUnassemble(args);
        break;
    case 'R':
        out = cmdRegister(args);
        break;
    case 'T':
        out = cmdTrace(args, false);
        break;
    case 'P':
        out = cmdTrace(args, true);
        break;
    case 'G':
        out = cmdGo(args);
        break;
    case 'D':
        out = cmdDump(args);
        break;
    case 'E':
        out = cmdEnter(args);
        break;
    case 'F':
        out = cmdFill(args);
        break;
    case 'M':
        out = cmdMove(args);
        break;
    case 'C':
        out = cmdCompare(args);
        break;
    case 'S':
        out = cmdSearch(args);
        break;
    case 'H':
        out = cmdHex(args);
        break;
    case 'Q':
        quit_ = true;
        break;
    case '?':
        out = std::string(kHelp);
        break;
    case 'N':
    case 'L':
    case 'W':
        out = error("Use the Open and Save buttons to load or save files.");
        break;
    case 'I':
    case 'O':
        out = error("I/O ports are not part of the sandbox yet.");
        break;
    default:
        out = error("Unknown command. Type ? for the list.");
        break;
    }
    return out + machine_.takeConsoleOutput();
}

std::string DebugConsole::cmdAssemble(std::string_view args) {
    Location loc = codeLocation();
    if (!trim(args).empty()) {
        const auto parsed = parseLocation(args, "CS");
        if (!parsed) {
            return error("That is not a valid address.");
        }
        loc = *parsed;
    }
    assembling_ = loc;
    return {};
}

std::string DebugConsole::assembleLine(std::string_view text) {
    if (!assembling_) {
        return error("Not in assemble mode. Type A to start.");
    }
    text = trim(text);
    if (text.empty()) {
        nextUnassemble_ = assembling_;
        assembling_.reset();
        return {};
    }
    const Assembler as(machine_.mode(), {.hexNumbersByDefault = isX86(machine_.mode())});
    auto code = as.assemble(text, x86_16_ ? assembling_->offset : linear(*assembling_));
    if (!code) {
        return error(code.error());
    }
    if (auto s = machine_.writeMemory(linear(*assembling_), *code); !s) {
        return error(s.error());
    }
    noteWrite(linear(*assembling_), code->size());
    assembling_->offset += code->size();
    return {};
}

std::string DebugConsole::disassembleAt(Location& loc, int count) const {
    const Disassembler dis(machine_.mode());
    std::ostringstream out;
    for (int i = 0; i < count; ++i) {
        const auto bytes = machine_.readMemory(linear(loc), 16);
        if (!bytes) {
            out << error(bytes.error());
            break;
        }
        // x86-16 shows offsets inside the code segment; other modes show linear addresses.
        auto insn = dis.decodeOne(*bytes, loc.offset);
        std::string hex;
        std::size_t size = 1;
        std::string text = "???";
        if (insn) {
            size = insn->bytes.size();
            text = debugStyle(*insn);
        }
        for (std::size_t b = 0; b < size; ++b) {
            hex += toHex((*bytes)[b], 2);
        }
        hex.resize(std::max<std::size_t>(hex.size() + 1, 14), ' ');
        out << formatLocation(loc) << ' ' << hex << text << '\n';
        loc.offset += size;
    }
    return out.str();
}

std::string DebugConsole::cmdUnassemble(std::string_view args) {
    const auto toks = tokens(args);
    Location loc = nextUnassemble_.value_or(codeLocation());
    int count = 16;
    if (!toks.empty()) {
        const auto parsed = parseLocation(toks[0], "CS");
        if (!parsed) {
            return error("That is not a valid address.");
        }
        loc = *parsed;
        if (toks.size() == 3 && upper(toks[1]) == "L") {
            const auto n = parseHex(toks[2]);
            count = n ? static_cast<int>(std::min<std::uint64_t>(*n, 0x200)) : 1;
        }
    }
    std::string out = disassembleAt(loc, count);
    nextUnassemble_ = loc;
    return out;
}

std::string DebugConsole::registerDump() const {
    const auto regs = machine_.registers();
    std::ostringstream out;
    if (x86_16_) {
        const char* row1[] = {"AX", "BX", "CX", "DX", "SP", "BP", "SI", "DI"};
        const char* row2[] = {"DS", "ES", "SS", "CS", "IP"};
        for (std::size_t i = 0; i < 8; ++i) {
            out << row1[i] << '=' << toHex(regs.value(row1[i]).value_or(0), 4)
                << (i < 7 ? "  " : "\n");
        }
        for (const char* r : row2) {
            out << r << '=' << toHex(regs.value(r).value_or(0), 4) << "  ";
        }
        out << ' ' << regs.debugFlagLine() << '\n';
    } else {
        int column = 0;
        for (const auto& r : regs.registers) {
            out << r.name << '=' << toHex(r.value, r.bits / 4) << (++column % 4 == 0 ? "\n" : "  ");
        }
        if (column % 4 != 0) {
            out << '\n';
        }
        for (const auto& f : regs.flags) {
            out << f.symbol << '=' << (f.set ? '1' : '0') << ' ';
        }
        out << '\n';
    }
    Location loc = codeLocation();
    out << disassembleAt(loc, 1);
    return out.str();
}

std::string DebugConsole::cmdRegister(std::string_view args) {
    const auto toks = tokens(args);
    if (toks.empty()) {
        return registerDump();
    }
    const std::string name = upper(toks[0]);
    if (name == "F") {
        return machine_.registers().debugFlagLine() + '\n';
    }
    const auto current = machine_.registers().value(name);
    if (!current) {
        return error("There is no register called " + name + ".");
    }
    if (toks.size() == 1) {
        changingRegister_ = name;
        return name + ' ' + toHex(*current, 4) + '\n';
    }
    const auto v = parseHex(toks[1]);
    if (!v) {
        return error("The new value must be a hex number.");
    }
    if (auto s = machine_.setRegister(name, *v); !s) {
        return error(s.error());
    }
    return {};
}

std::string DebugConsole::cmdTrace(std::string_view args, bool proceed) {
    auto toks = tokens(args);
    if (!toks.empty() && toks[0][0] == '=') {
        const auto loc = parseLocation(std::string_view(toks[0]).substr(1), "CS");
        if (!loc || !machine_.setPc(linear(*loc))) {
            return error("That is not a valid start address.");
        }
        toks.erase(toks.begin());
    }
    std::uint64_t count = 1;
    if (!toks.empty()) {
        const auto n = parseHex(toks[0]);
        if (!n || *n == 0) {
            return error("The count must be a hex number above 0.");
        }
        count = std::min<std::uint64_t>(*n, 0x1000);
    }
    std::string out;
    const Disassembler dis(machine_.mode());
    for (std::uint64_t i = 0; i < count; ++i) {
        bool stepped = false;
        if (proceed) {
            const auto bytes = machine_.readMemory(machine_.pc(), 16);
            if (bytes) {
                if (auto insn = dis.decodeOne(*bytes, machine_.pc())) {
                    const std::string m = insn->mnemonic;
                    const bool runsToEnd = m.rfind("call", 0) == 0 || m == "int" ||
                                           m.rfind("loop", 0) == 0 || m.rfind("rep", 0) == 0 ||
                                           m == "bl" || m == "blx";
                    if (runsToEnd) {
                        const Address next = machine_.pc() + insn->bytes.size();
                        const auto existing = machine_.breakpoints();
                        const bool had =
                            std::find(existing.begin(), existing.end(), next) != existing.end();
                        machine_.addBreakpoint(next);
                        const auto result = machine_.run();
                        if (!had) {
                            machine_.removeBreakpoint(next);
                        }
                        stepped = true;
                        if (result.reason == StopReason::Exited) {
                            return out + machine_.takeConsoleOutput() +
                                   "\nProgram terminated normally\n";
                        }
                        if (result.reason == StopReason::Fault ||
                            result.reason == StopReason::Limit) {
                            return out + error(result.message);
                        }
                    }
                }
            }
        }
        if (!stepped) {
            auto step = machine_.step();
            if (!step) {
                return out + error(step.error());
            }
        }
        out += machine_.takeConsoleOutput();
        if (machine_.exited()) {
            return out + "\nProgram terminated normally\n";
        }
        out += '\n' + registerDump();
    }
    return out;
}

std::string DebugConsole::cmdGo(std::string_view args) {
    auto toks = tokens(args);
    if (!toks.empty() && toks[0][0] == '=') {
        const auto loc = parseLocation(std::string_view(toks[0]).substr(1), "CS");
        if (!loc || !machine_.setPc(linear(*loc))) {
            return error("That is not a valid start address.");
        }
        toks.erase(toks.begin());
    }
    std::vector<Address> temporary;
    const auto existing = machine_.breakpoints();
    for (const auto& t : toks) {
        const auto loc = parseLocation(t, "CS");
        if (!loc) {
            return error("\"" + t + "\" is not a valid stop address.");
        }
        const Address a = linear(*loc);
        if (std::find(existing.begin(), existing.end(), a) == existing.end()) {
            temporary.push_back(a);
            machine_.addBreakpoint(a);
        }
    }
    const auto result = machine_.run();
    for (const Address a : temporary) {
        machine_.removeBreakpoint(a);
    }
    std::string out = machine_.takeConsoleOutput();
    switch (result.reason) {
    case StopReason::Exited:
        return out + "\nProgram terminated normally\n";
    case StopReason::Fault:
    case StopReason::Limit:
        return out + error(result.message) + registerDump();
    default:
        return out + (out.empty() ? "" : "\n") + registerDump();
    }
}

std::string DebugConsole::cmdDump(std::string_view args) {
    const auto toks = tokens(args);
    Location loc = nextDump_.value_or(Location{x86_16_ ? segmentRegister("DS") : std::uint16_t{0},
                                               x86_16_ ? 0x100 : machine_.pc()});
    std::uint64_t length = 0x80;
    if (!toks.empty()) {
        const auto parsed = parseLocation(toks[0], "DS");
        if (!parsed) {
            return error("That is not a valid address.");
        }
        loc = *parsed;
        if (toks.size() == 3 && upper(toks[1]) == "L") {
            length = parseHex(toks[2]).value_or(0x80);
        } else if (toks.size() == 2) {
            const auto end = parseHex(toks[1]);
            if (!end || *end < loc.offset) {
                return error("The end address is before the start.");
            }
            length = *end - loc.offset + 1;
        }
    }
    length = std::min<std::uint64_t>(length, 0x10000);
    const auto data = machine_.readMemory(linear(loc), length);
    if (!data) {
        return error(data.error());
    }
    std::ostringstream out;
    std::size_t i = 0;
    while (i < data->size()) {
        const Address rowStart = loc.offset + i;
        const std::size_t skip = rowStart % 16;
        Location rowLoc{loc.segment, rowStart - skip};
        std::string hex(skip * 3, ' ');
        std::string text(skip, ' ');
        for (std::size_t col = skip; col < 16 && i < data->size(); ++col, ++i) {
            const auto b = (*data)[i];
            hex += toHex(b, 2);
            hex += (col == 7) ? '-' : ' ';
            text.push_back(b >= 0x20 && b < 0x7F ? static_cast<char>(b) : '.');
        }
        hex.resize(48, ' ');
        out << formatLocation(rowLoc) << "  " << hex << "  " << text << '\n';
    }
    nextDump_ = Location{loc.segment, loc.offset + length};
    return out.str();
}

void DebugConsole::noteWrite(Address at, std::size_t size) {
    writtenEnd_ = std::max(writtenEnd_, at + size);
}

std::string DebugConsole::cmdEnter(std::string_view args) {
    const auto toks = tokens(args);
    if (toks.size() < 2) {
        return error("Give an address and the bytes, for example: E 200 41 42 'Hi'");
    }
    const auto loc = parseLocation(toks[0], "DS");
    const auto bytes = byteList(toks, 1);
    if (!loc || !bytes) {
        return error("Use hex bytes (00 to FF) or 'text' after the address.");
    }
    if (auto s = machine_.writeMemory(linear(*loc), *bytes); !s) {
        return error(s.error());
    }
    noteWrite(linear(*loc), bytes->size());
    return {};
}

namespace {
struct Range {
    Address start;
    std::uint64_t length;
};
} // namespace

std::string DebugConsole::cmdFill(std::string_view args) {
    const auto toks = tokens(args);
    if (toks.size() < 3) {
        return error("Use: F start end list, or F start L length list");
    }
    const auto loc = parseLocation(toks[0], "DS");
    if (!loc) {
        return error("That is not a valid address.");
    }
    std::uint64_t length = 0;
    std::size_t listStart = 2;
    if (upper(toks[1]) == "L" && toks.size() >= 4) {
        length = parseHex(toks[2]).value_or(0);
        listStart = 3;
    } else if (const auto end = parseHex(toks[1]); end && *end >= loc->offset) {
        length = *end - loc->offset + 1;
    }
    const auto pattern = byteList(toks, listStart);
    if (length == 0 || !pattern || pattern->empty()) {
        return error("Use: F start end list, or F start L length list");
    }
    Bytes fill(std::min<std::uint64_t>(length, 0x10000));
    for (std::size_t i = 0; i < fill.size(); ++i) {
        fill[i] = (*pattern)[i % pattern->size()];
    }
    if (auto s = machine_.writeMemory(linear(*loc), fill); !s) {
        return error(s.error());
    }
    noteWrite(linear(*loc), fill.size());
    return {};
}

std::string DebugConsole::cmdMove(std::string_view args) {
    const auto toks = tokens(args);
    const bool withL = toks.size() == 4 && upper(toks[1]) == "L";
    if (toks.size() != 3 && !withL) {
        return error("Use: M start end destination");
    }
    const auto from = parseLocation(toks[0], "DS");
    const auto to = parseLocation(toks.back(), "DS");
    std::uint64_t length = 0;
    if (withL) {
        length = parseHex(toks[2]).value_or(0);
    } else if (const auto end = parseHex(toks[1]); from && end && *end >= from->offset) {
        length = *end - from->offset + 1;
    }
    if (!from || !to || length == 0) {
        return error("Use: M start end destination");
    }
    const auto data = machine_.readMemory(linear(*from), length);
    if (!data) {
        return error(data.error());
    }
    if (auto s = machine_.writeMemory(linear(*to), *data); !s) {
        return error(s.error());
    }
    noteWrite(linear(*to), data->size());
    return {};
}

std::string DebugConsole::cmdCompare(std::string_view args) {
    const auto toks = tokens(args);
    const bool withL = toks.size() == 4 && upper(toks[1]) == "L";
    if (toks.size() != 3 && !withL) {
        return error("Use: C start end other-start");
    }
    const auto a = parseLocation(toks[0], "DS");
    const auto b = parseLocation(toks.back(), "DS");
    std::uint64_t length = 0;
    if (withL) {
        length = parseHex(toks[2]).value_or(0);
    } else if (const auto end = parseHex(toks[1]); a && end && *end >= a->offset) {
        length = *end - a->offset + 1;
    }
    if (!a || !b || length == 0) {
        return error("Use: C start end other-start");
    }
    const auto da = machine_.readMemory(linear(*a), length);
    const auto db = machine_.readMemory(linear(*b), length);
    if (!da || !db) {
        return error("Part of that range is outside the sandbox.");
    }
    std::ostringstream out;
    for (std::size_t i = 0; i < da->size(); ++i) {
        if ((*da)[i] != (*db)[i]) {
            out << formatLocation({a->segment, a->offset + i}) << "  " << toHex((*da)[i], 2) << "  "
                << toHex((*db)[i], 2) << "  " << formatLocation({b->segment, b->offset + i})
                << '\n';
        }
    }
    return out.str();
}

std::string DebugConsole::cmdSearch(std::string_view args) {
    const auto toks = tokens(args);
    if (toks.size() < 3) {
        return error("Use: S start end list");
    }
    const auto loc = parseLocation(toks[0], "DS");
    std::uint64_t length = 0;
    std::size_t listStart = 2;
    if (upper(toks[1]) == "L" && toks.size() >= 4) {
        length = parseHex(toks[2]).value_or(0);
        listStart = 3;
    } else if (const auto end = parseHex(toks[1]); loc && end && *end >= loc->offset) {
        length = *end - loc->offset + 1;
    }
    const auto pattern = byteList(toks, listStart);
    if (!loc || length == 0 || !pattern || pattern->empty()) {
        return error("Use: S start end list");
    }
    const auto data = machine_.readMemory(linear(*loc), std::min<std::uint64_t>(length, 0x100000));
    if (!data) {
        return error(data.error());
    }
    std::ostringstream out;
    auto it = data->begin();
    while ((it = std::search(it, data->end(), pattern->begin(), pattern->end())) != data->end()) {
        out << formatLocation(
                   {loc->segment, loc->offset + static_cast<Address>(it - data->begin())})
            << '\n';
        ++it;
    }
    return out.str();
}

std::string DebugConsole::cmdHex(std::string_view args) {
    const auto toks = tokens(args);
    if (toks.size() != 2) {
        return error("Use: H value1 value2");
    }
    const auto a = parseHex(toks[0]);
    const auto b = parseHex(toks[1]);
    if (!a || !b || *a > 0xFFFF || *b > 0xFFFF) {
        return error("Both values must be hex numbers from 0 to FFFF.");
    }
    const auto r =
        debugHexArithmetic(static_cast<std::uint16_t>(*a), static_cast<std::uint16_t>(*b));
    return toHex(r.sum, 4) + "  " + toHex(r.difference, 4) + '\n';
}

std::string DebugConsole::cmdBack() {
    if (!machine_.undo()) {
        return error("There is nothing to undo.");
    }
    return registerDump();
}

} // namespace cpulab
