// SPDX-License-Identifier: GPL-2.0-only
// F-EXPL (extended in 1.1): plain words for the next instruction, the memory address it uses,
// and why the last step set or cleared each flag. Every sentence comes from viewmodel/Text.
#include "cpulab/viewmodel/Explain.hpp"

#include "cpulab/viewmodel/DebuggerViewModel.hpp"
#include "cpulab/viewmodel/Format.hpp"
#include "cpulab/viewmodel/Text.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <limits>
#include <span>

namespace cpulab::viewmodel {

namespace {

constexpr std::size_t kLongestInstruction = 16;
constexpr std::size_t kMostBytesShown = 16;

std::string lower(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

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

bool startsWith(std::string_view s, std::string_view prefix) {
    return s.substr(0, prefix.size()) == prefix;
}

/// "4", "0x10", "-2", "#8", "#-0x10". Anything else gives nothing.
std::optional<std::int64_t> parseNumber(std::string_view s) {
    s = trim(s);
    if (!s.empty() && s.front() == '#') {
        s.remove_prefix(1);
    }
    bool negative = false;
    if (!s.empty() && (s.front() == '-' || s.front() == '+')) {
        negative = s.front() == '-';
        s.remove_prefix(1);
    }
    int base = 10;
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16;
        s.remove_prefix(2);
    }
    if (s.empty()) {
        return std::nullopt;
    }
    std::uint64_t value = 0;
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), value, base);
    if (ec != std::errc{} || end != s.data() + s.size()) {
        return std::nullopt;
    }
    const auto asSigned = static_cast<std::int64_t>(value);
    return negative ? -asSigned : asSigned;
}

bool isRegisterWord(std::string_view s) {
    return !s.empty() && std::isalpha(static_cast<unsigned char>(s.front())) != 0 &&
           std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isalnum(c) != 0; });
}

std::uint64_t maskOf(unsigned bits) {
    return bits >= 64 ? ~std::uint64_t{0} : ((std::uint64_t{1} << bits) - 1);
}

std::int64_t asSigned(std::uint64_t value, unsigned bits) {
    if (bits >= 64) {
        return static_cast<std::int64_t>(value);
    }
    const std::uint64_t sign = std::uint64_t{1} << (bits - 1);
    value &= maskOf(bits);
    return (value & sign) != 0
               ? static_cast<std::int64_t>(value) - static_cast<std::int64_t>(sign) * 2
               : static_cast<std::int64_t>(value);
}

std::string number(std::uint64_t v) {
    return std::to_string(v);
}

/// A signed number in an expression: "5", "(-3)".
std::string signedTerm(std::int64_t v) {
    return v < 0 ? "(" + std::to_string(v) + ")" : std::to_string(v);
}

std::string minimalHex(std::uint64_t v) {
    unsigned digits = 1;
    while (digits < 16 && (v >> (4U * digits)) != 0) {
        ++digits;
    }
    return hex(v, digits);
}

// --- registers --------------------------------------------------------------------------------

struct X86Family {
    std::array<std::string_view, 5> names; // 64, 32, 16, low 8, high 8
};

// clang-format off
constexpr std::array<X86Family, 17> kX86Families = {{
    {{"rax", "eax", "ax", "al", "ah"}}, {{"rbx", "ebx", "bx", "bl", "bh"}},
    {{"rcx", "ecx", "cx", "cl", "ch"}}, {{"rdx", "edx", "dx", "dl", "dh"}},
    {{"rsi", "esi", "si", "sil", ""}},  {{"rdi", "edi", "di", "dil", ""}},
    {{"rbp", "ebp", "bp", "bpl", ""}},  {{"rsp", "esp", "sp", "spl", ""}},
    {{"rip", "eip", "ip", "", ""}},
    {{"r8", "r8d", "r8w", "r8b", ""}},   {{"r9", "r9d", "r9w", "r9b", ""}},
    {{"r10", "r10d", "r10w", "r10b", ""}}, {{"r11", "r11d", "r11w", "r11b", ""}},
    {{"r12", "r12d", "r12w", "r12b", ""}}, {{"r13", "r13d", "r13w", "r13b", ""}},
    {{"r14", "r14d", "r14w", "r14b", ""}}, {{"r15", "r15d", "r15w", "r15b", ""}},
}};
// clang-format on
constexpr std::array<unsigned, 5> kX86Bits = {64, 32, 16, 8, 8};

struct RegisterPlace {
    std::string snapshotName; ///< the name in the machine's register table
    unsigned bits = 0;
    unsigned shift = 0;
    bool zero = false; ///< ARM xzr/wzr
};

std::optional<RegisterPlace> x86Place(Mode mode, const RegisterSet* registers, std::string_view n) {
    static constexpr std::array<std::string_view, 6> kSegments = {"cs", "ds", "es",
                                                                  "ss", "fs", "gs"};
    if (std::find(kSegments.begin(), kSegments.end(), n) != kSegments.end()) {
        return RegisterPlace{upper(n), 16, 0, false};
    }
    for (const auto& family : kX86Families) {
        for (std::size_t width = 0; width < family.names.size(); ++width) {
            if (family.names.at(width).empty() || family.names.at(width) != n) {
                continue;
            }
            RegisterPlace place{"", kX86Bits.at(width), width == 4 ? 8U : 0U, false};
            // The widest register of the family that this CPU mode has.
            const std::size_t first = mode == Mode::X86_64 ? 0 : mode == Mode::X86_32 ? 1 : 2;
            if (width < first) {
                return std::nullopt; // e.g. RAX in 32-bit mode
            }
            place.snapshotName = upper(family.names.at(first));
            if (registers != nullptr && !registers->value(place.snapshotName)) {
                return std::nullopt;
            }
            return place;
        }
    }
    return std::nullopt;
}

std::optional<RegisterPlace> armPlace(Mode mode, std::string_view n) {
    if (mode == Mode::Arm64) {
        if (n == "sp") {
            return RegisterPlace{"SP", 64, 0, false};
        }
        if (n == "wsp") {
            return RegisterPlace{"SP", 32, 0, false};
        }
        if (n == "xzr" || n == "wzr") {
            return RegisterPlace{"", n == "xzr" ? 64U : 32U, 0, true};
        }
        if (n == "fp") {
            return RegisterPlace{"X29", 64, 0, false};
        }
        if (n == "lr") {
            return RegisterPlace{"X30", 64, 0, false};
        }
        if (n == "pc") {
            return RegisterPlace{"PC", 64, 0, false};
        }
        if (n.size() >= 2 && (n[0] == 'x' || n[0] == 'w')) {
            const auto index = parseNumber(n.substr(1));
            if (index && *index >= 0 && *index <= 30 &&
                std::isdigit(static_cast<unsigned char>(n[1])) != 0) {
                return RegisterPlace{"X" + std::to_string(*index), n[0] == 'x' ? 64U : 32U, 0,
                                     false};
            }
        }
        return std::nullopt;
    }
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 8> kAliases = {
        {{"sb", "R9"},
         {"sl", "R10"},
         {"fp", "R11"},
         {"ip", "R12"},
         {"sp", "SP"},
         {"lr", "LR"},
         {"pc", "PC"},
         {"r13", "SP"}}};
    for (const auto& [alias, name] : kAliases) {
        if (n == alias) {
            return RegisterPlace{std::string(name), 32, 0, false};
        }
    }
    if (n == "r14") {
        return RegisterPlace{"LR", 32, 0, false};
    }
    if (n == "r15") {
        return RegisterPlace{"PC", 32, 0, false};
    }
    if (n.size() >= 2 && n[0] == 'r' && std::isdigit(static_cast<unsigned char>(n[1])) != 0) {
        const auto index = parseNumber(n.substr(1));
        if (index && *index >= 0 && *index <= 12) {
            return RegisterPlace{"R" + std::to_string(*index), 32, 0, false};
        }
    }
    return std::nullopt;
}

std::optional<RegisterPlace> placeOf(Mode mode, const RegisterSet* registers,
                                     std::string_view name) {
    const std::string n = lower(trim(name));
    return isArm(mode) ? armPlace(mode, n) : x86Place(mode, registers, n);
}

// --- operands ---------------------------------------------------------------------------------

std::optional<MemoryOperand> parseX86Memory(std::string_view op) {
    MemoryOperand out;
    out.text = std::string(trim(op));
    std::string_view s = trim(op);
    static constexpr std::array<std::pair<std::string_view, unsigned>, 9> kSizes = {
        {{"byte ptr ", 1},
         {"word ptr ", 2},
         {"dword ptr ", 4},
         {"qword ptr ", 8},
         {"tbyte ptr ", 10},
         {"fword ptr ", 6},
         {"xmmword ptr ", 16},
         {"ymmword ptr ", 32},
         {"zmmword ptr ", 64}}};
    for (const auto& [prefix, size] : kSizes) {
        if (startsWith(s, prefix)) {
            out.size = size;
            s.remove_prefix(prefix.size());
            break;
        }
    }
    const auto open = s.find('[');
    if (open == std::string_view::npos || s.empty() || s.back() != ']') {
        return std::nullopt;
    }
    std::string_view before = trim(s.substr(0, open));
    if (!before.empty()) {
        if (before.back() != ':') {
            return std::nullopt;
        }
        before.remove_suffix(1);
        if (!isRegisterWord(before)) {
            return std::nullopt;
        }
        out.segment = lower(before);
    }
    std::string_view inside = s.substr(open + 1, s.size() - open - 2);
    if (inside.find('[') != std::string_view::npos || trim(inside).empty()) {
        return std::nullopt;
    }
    // The disassembler joins terms with " + " and " - " (spaces around), so a minus without
    // spaces belongs to a number.
    std::string_view rest = trim(inside);
    bool negative = false;
    while (!rest.empty()) {
        const auto plus = rest.find(" + ");
        const auto minus = rest.find(" - ");
        const auto cut = std::min(plus, minus);
        const std::string_view token = trim(rest.substr(0, cut));
        AddressTerm term;
        if (const auto star = token.find('*'); star != std::string_view::npos) {
            const auto scale = parseNumber(token.substr(star + 1));
            const std::string_view reg = trim(token.substr(0, star));
            if (!scale || *scale <= 0 || !isRegisterWord(reg) || negative) {
                return std::nullopt;
            }
            term.reg = lower(reg);
            term.scale = static_cast<std::uint64_t>(*scale);
        } else if (const auto value = parseNumber(token)) {
            term.number = negative ? -*value : *value;
        } else if (isRegisterWord(token) && !negative) {
            term.reg = lower(token);
        } else {
            return std::nullopt;
        }
        out.terms.push_back(std::move(term));
        if (cut == std::string_view::npos) {
            break;
        }
        negative = cut == minus;
        rest = rest.substr(cut + 3);
        if (trim(rest).empty()) {
            return std::nullopt;
        }
    }
    return out.terms.empty() ? std::nullopt : std::optional<MemoryOperand>(std::move(out));
}

std::optional<MemoryOperand> parseArmMemory(std::string_view op) {
    MemoryOperand out;
    out.text = std::string(trim(op));
    std::string_view s = trim(op);
    if (!s.empty() && s.back() == '!') {
        out.writeBack = true;
        s.remove_suffix(1);
        s = trim(s);
    }
    if (s.size() < 3 || s.front() != '[' || s.back() != ']') {
        return std::nullopt;
    }
    const auto parts = splitOperands(s.substr(1, s.size() - 2));
    if (parts.empty() || parts.size() > 3 || !isRegisterWord(parts[0])) {
        return std::nullopt;
    }
    out.terms.push_back({lower(parts[0]), 1, 0, false, false});
    if (parts.size() >= 2) {
        if (const auto value = parseNumber(parts[1]); value && trim(parts[1]).front() == '#') {
            if (parts.size() != 2) {
                return std::nullopt;
            }
            out.terms.push_back({"", 1, *value, false, false});
        } else if (isRegisterWord(parts[1])) {
            AddressTerm index{lower(parts[1]), 1, 0, false, false};
            if (parts.size() == 3) {
                const std::string extend = lower(trim(parts[2]));
                std::string_view kind = extend;
                std::string_view amount;
                if (const auto space = kind.find(' '); space != std::string_view::npos) {
                    amount = trim(kind.substr(space + 1));
                    kind = kind.substr(0, space);
                }
                if (kind == "uxtw" || kind == "sxtw") {
                    index.extendWord = true;
                    index.signExtend = kind == "sxtw";
                } else if (kind != "lsl" && kind != "sxtx" && kind != "uxtx") {
                    return std::nullopt;
                }
                if (!amount.empty()) {
                    const auto shift = parseNumber(amount);
                    if (!shift || *shift < 0 || *shift > 6) {
                        return std::nullopt;
                    }
                    index.scale = std::uint64_t{1} << static_cast<unsigned>(*shift);
                } else if (kind == "lsl") {
                    return std::nullopt;
                }
            }
            out.terms.push_back(std::move(index));
        } else {
            return std::nullopt;
        }
    }
    return out;
}

/// A register's value with sub-register and alias handling; ARM "pc" reads like the CPU does.
std::optional<std::uint64_t> readRegister(Mode mode, const RegisterSet& registers,
                                          std::string_view name, Address instructionAddress,
                                          std::size_t length) {
    const std::string n = lower(trim(name));
    if (n == "rip" || n == "eip") {
        return instructionAddress + length;
    }
    if (n == "pc" && (mode == Mode::Arm32 || mode == Mode::Thumb)) {
        return mode == Mode::Arm32 ? instructionAddress + 8
                                   : (instructionAddress + 4) & ~Address{3};
    }
    return registerValue(mode, registers, n);
}

/// One line on the address, or nothing when a term cannot be read.
struct WorkedAddress {
    std::uint64_t offset = 0;
    std::string sum; ///< "BX (0200) + SI (0004) + 4"
};

std::optional<WorkedAddress> workOut(Mode mode, const MemoryOperand& op,
                                     const RegisterSet& registers, Address instructionAddress,
                                     std::size_t length, unsigned addressBits) {
    WorkedAddress out;
    bool first = true;
    for (const auto& term : op.terms) {
        std::uint64_t value = 0;
        std::string part;
        if (term.reg.empty()) {
            value = static_cast<std::uint64_t>(term.number);
            part = (term.number < 0 ? "- " : "+ ") +
                   minimalHex(
                       static_cast<std::uint64_t>(term.number < 0 ? -term.number : term.number));
        } else {
            const auto read = readRegister(mode, registers, term.reg, instructionAddress, length);
            if (!read) {
                return std::nullopt;
            }
            value = *read;
            const unsigned bits = std::max(registerBits(mode, term.reg), 8U);
            part = "+ " + upper(term.reg) + " (" + hex(value, (bits + 3) / 4) + ")";
            if (term.extendWord) {
                value &= 0xFFFFFFFFULL;
                if (term.signExtend) {
                    value = static_cast<std::uint64_t>(asSigned(value, 32));
                }
            }
            if (term.scale != 1) {
                part += " x " + std::to_string(term.scale);
                value *= term.scale;
            }
        }
        if (first) {
            part = part.substr(2); // no leading "+ "
            if (term.reg.empty() && term.number < 0) {
                part = "-" + part;
            }
            first = false;
        }
        out.sum += out.sum.empty() ? part : " " + part;
        out.offset += value;
    }
    out.offset &= maskOf(addressBits);
    return out;
}

/// How many bytes an ARM load or store moves, from its name and first register.
unsigned armAccessSize(Mode mode, std::string_view mnemonic, std::string_view firstOperand) {
    const std::string m = lower(mnemonic);
    const auto has = [&](std::string_view part) { return m.find(part) != std::string::npos; };
    if (!startsWith(m, "ld") && !startsWith(m, "st")) {
        return 0;
    }
    if (has("ldm") || has("stm")) {
        return 0;
    }
    unsigned one = registerBits(mode, firstOperand) / 8;
    if (startsWith(m, "ldrb") || startsWith(m, "strb") || startsWith(m, "ldrsb") ||
        startsWith(m, "ldurb") || startsWith(m, "sturb")) {
        one = 1;
    } else if (startsWith(m, "ldrh") || startsWith(m, "strh") || startsWith(m, "ldrsh") ||
               startsWith(m, "ldurh") || startsWith(m, "sturh")) {
        one = 2;
    } else if (startsWith(m, "ldrsw")) {
        one = 4;
    }
    if (startsWith(m, "ldp") || startsWith(m, "stp") || startsWith(m, "ldrd") ||
        startsWith(m, "strd")) {
        one *= 2;
    }
    return one;
}

// --- plain words ------------------------------------------------------------------------------

std::optional<std::string_view> templateFor(std::string_view family, std::string_view base,
                                            std::size_t operandCount) {
    const std::string withCount = "explain." + std::string(family) + "." + std::string(base) + "." +
                                  std::to_string(operandCount);
    if (const auto t = text(withCount); t != withCount) {
        return t;
    }
    const std::string plain = "explain." + std::string(family) + "." + std::string(base);
    if (const auto t = text(plain); t != plain) {
        return t;
    }
    return std::nullopt;
}

std::string fillOperands(std::string_view pattern, const std::vector<std::string>& ops) {
    const auto at = [&](std::size_t i) -> std::string_view {
        return i < ops.size() ? std::string_view(ops[i]) : std::string_view();
    };
    return fill(pattern, {at(0), at(1), at(2), at(3)});
}

std::optional<std::string> conditionText(std::string_view family, std::string_view cond) {
    const std::string key = "explain." + std::string(family) + ".cond." + lower(cond);
    if (const auto t = text(key); t != key) {
        return std::string(t);
    }
    return std::nullopt;
}

std::string counterName(Mode mode) {
    return mode == Mode::X86_64 ? "RCX" : mode == Mode::X86_32 ? "ECX" : "CX";
}

std::optional<std::string> describeX86String(Mode mode, const std::string& m,
                                             const std::vector<std::string>& ops) {
    static constexpr std::array<std::string_view, 5> kBases = {"movs", "stos", "lods", "cmps",
                                                               "scas"};
    if (m.size() != 5) {
        return std::nullopt;
    }
    const std::string_view base(m.data(), 4);
    if (std::find(kBases.begin(), kBases.end(), base) == kBases.end()) {
        return std::nullopt;
    }
    for (const auto& op : ops) {
        if (op.find("mm") != std::string::npos) {
            return std::nullopt; // SSE MOVSD/CMPSD with xmm registers
        }
    }
    unsigned size = 0;
    switch (m[4]) {
    case 'b':
        size = 1;
        break;
    case 'w':
        size = 2;
        break;
    case 'd':
        size = 4;
        break;
    case 'q':
        size = 8;
        break;
    default:
        return std::nullopt;
    }
    const auto pattern = templateFor("x86", base, 0);
    if (!pattern) {
        return std::nullopt;
    }
    static constexpr std::array<std::string_view, 9> kAccumulator = {"", "AL", "AX", "",   "EAX",
                                                                     "", "",   "",   "RAX"};
    const std::string si = mode == Mode::X86_64 ? "RSI" : mode == Mode::X86_32 ? "ESI" : "DS:SI";
    const std::string di = mode == Mode::X86_64 ? "RDI" : mode == Mode::X86_32 ? "EDI" : "ES:DI";
    return fill(*pattern,
                {text("explain.unit." + std::to_string(size)), si, di, kAccumulator.at(size)});
}

std::string describeX86(Mode mode, std::string m, const std::vector<std::string>& ops) {
    std::string prefixNote;
    static constexpr std::array<std::string_view, 4> kPrefixes = {"rep", "repe", "repne", "lock"};
    for (const auto prefix : kPrefixes) {
        if (startsWith(m, std::string(prefix) + " ")) {
            prefixNote = fill(text("explain.x86." + std::string(prefix)), {counterName(mode)});
            m = m.substr(prefix.size() + 1);
            break;
        }
    }
    std::optional<std::string> what;
    if (auto s = describeX86String(mode, m, ops)) {
        what = std::move(s);
    } else if (const auto cond = conditionText("x86", m); cond && m.front() == 'j') {
        what = fill(text("explain.x86.jcc"), {ops.empty() ? std::string_view() : ops[0], *cond});
    } else if (startsWith(m, "loop")) {
        if (const auto pattern = templateFor("x86", m, ops.size())) {
            what = fill(*pattern, {ops.empty() ? std::string_view() : ops[0], counterName(mode)});
        }
    } else if (const auto pattern = templateFor("x86", m, ops.size())) {
        what = fillOperands(*pattern, ops);
    }
    if (!what) {
        return std::string(fill(text("explain.unknown"), {upper(m)}));
    }
    return prefixNote.empty() ? *what : *what + " " + prefixNote;
}

constexpr std::array<std::string_view, 17> kArmConditions = {"eq", "ne", "cs", "hs", "cc", "lo",
                                                             "mi", "pl", "vs", "vc", "hi", "ls",
                                                             "ge", "lt", "gt", "le", "al"};

std::optional<std::string> describeArmBase(std::string_view m, std::vector<std::string> ops) {
    // Conditional select and set: the last operand is a condition word such as "eq".
    if ((m == "cset" || m == "csel" || m == "csetm" || m == "cinc") && !ops.empty()) {
        if (const auto cond = conditionText("arm", trim(ops.back()))) {
            ops.back() = *cond;
        }
    }
    if (const auto pattern = templateFor("arm", m, ops.size())) {
        return fillOperands(*pattern, ops);
    }
    return std::nullopt;
}

std::string describeArm(std::string m, const std::vector<std::string>& ops) {
    // ARM64 "b.eq"
    if (startsWith(m, "b.")) {
        if (const auto cond = conditionText("arm", m.substr(2))) {
            return fill(text("explain.arm.bcond"),
                        {ops.empty() ? std::string_view() : ops[0], *cond});
        }
    }
    // Thumb IT blocks: "it", "ite", "itte", ...
    if (m.size() >= 2 && m.size() <= 4 && startsWith(m, "it") &&
        m.find_first_not_of("te", 2) == std::string::npos) {
        const auto cond = ops.empty() ? std::nullopt : conditionText("arm", trim(ops[0]));
        return fill(text("explain.arm.it"), {cond ? std::string_view(*cond) : std::string_view()});
    }
    if (auto exact = describeArmBase(m, ops)) {
        return *exact;
    }
    // ARM32 names can end in a condition ("addeq") and an S before it ("addseq").
    std::string condition;
    std::string base = m;
    for (const auto cond : kArmConditions) {
        if (base.size() > cond.size() && base.ends_with(cond)) {
            const std::string stripped = base.substr(0, base.size() - cond.size());
            if (stripped == "b" || templateFor("arm", stripped, ops.size()) ||
                (stripped.ends_with('s') &&
                 templateFor("arm", stripped.substr(0, stripped.size() - 1), ops.size()))) {
                condition = cond;
                base = stripped;
                break;
            }
        }
    }
    if (base == "b" && !condition.empty()) {
        if (const auto cond = conditionText("arm", condition)) {
            return fill(text("explain.arm.bcond"),
                        {ops.empty() ? std::string_view() : ops[0], *cond});
        }
    }
    std::string what;
    std::string setsFlags;
    if (auto plain = describeArmBase(base, ops)) {
        what = *plain;
    } else if (base.size() > 1 && base.ends_with('s')) {
        if (auto withoutS = describeArmBase(base.substr(0, base.size() - 1), ops)) {
            what = *withoutS;
            setsFlags = text("explain.arm.setsFlags");
        }
    }
    if (what.empty()) {
        return fill(text("explain.unknown"), {upper(m)});
    }
    if (!setsFlags.empty()) {
        what += " " + setsFlags;
    }
    if (!condition.empty()) {
        if (const auto cond = conditionText("arm", condition)) {
            what += " " + fill(text("explain.arm.onlyIf"), {*cond});
        }
    }
    return what;
}

// --- flags ------------------------------------------------------------------------------------

enum class Kind { Other, Add, Sub, Inc, Dec, Logic, Shift };

struct Classified {
    Kind kind = Kind::Other;
    bool withCarry = false; ///< ADC/SBB, ARM ADCS/SBCS
    bool compare = false;   ///< CMP: Z means equal
    bool negate = false;    ///< NEG: 0 minus the operand
    bool reverse = false;   ///< ARM RSBS: third operand minus second
};

Classified classifyX86(std::string m) {
    if (startsWith(m, "lock ")) {
        m = m.substr(5);
    }
    if (m == "add") {
        return {Kind::Add};
    }
    if (m == "adc") {
        return {Kind::Add, true};
    }
    if (m == "sub") {
        return {Kind::Sub};
    }
    if (m == "sbb") {
        return {Kind::Sub, true};
    }
    if (m == "cmp") {
        return {Kind::Sub, false, true};
    }
    if (m == "neg") {
        return {Kind::Sub, false, false, true};
    }
    if (m == "inc") {
        return {Kind::Inc};
    }
    if (m == "dec") {
        return {Kind::Dec};
    }
    if (m == "and" || m == "or" || m == "xor" || m == "test") {
        return {Kind::Logic};
    }
    if (m == "shl" || m == "sal" || m == "shr" || m == "sar" || m == "rol" || m == "ror" ||
        m == "rcl" || m == "rcr") {
        return {Kind::Shift};
    }
    return {};
}

Classified classifyArm(std::string m) {
    // Drop an ARM32 condition suffix: "addseq" -> "adds".
    for (const auto cond : kArmConditions) {
        if (m.size() > cond.size() + 2 && m.ends_with(cond)) {
            const std::string stripped = m.substr(0, m.size() - cond.size());
            if (stripped.ends_with('s') || stripped == "cmp" || stripped == "cmn" ||
                stripped == "tst" || stripped == "teq") {
                m = stripped;
                break;
            }
        }
    }
    if (m == "adds" || m == "cmn") {
        return {Kind::Add, false, false};
    }
    if (m == "adcs") {
        return {Kind::Add, true};
    }
    if (m == "subs") {
        return {Kind::Sub};
    }
    if (m == "sbcs") {
        return {Kind::Sub, true};
    }
    if (m == "cmp") {
        return {Kind::Sub, false, true};
    }
    if (m == "negs") {
        return {Kind::Sub, false, false, true};
    }
    if (m == "rsbs") {
        return {Kind::Sub, false, false, false, true};
    }
    if (m == "ands" || m == "tst" || m == "bics" || m == "eors" || m == "orrs" || m == "teq" ||
        m == "movs" || m == "mvns") {
        return {Kind::Logic};
    }
    if (m == "lsls" || m == "lsrs" || m == "asrs" || m == "rors") {
        return {Kind::Shift};
    }
    return {};
}

/// Reads what the step's operands held just before it ran.
class BeforeReader {
  public:
    BeforeReader(Mode mode, const Machine& machine, const RegisterSet& before,
                 const std::vector<MemoryChange>& changes, Address instructionAddress,
                 std::size_t length)
        : mode_(mode), machine_(machine), before_(before), changes_(changes),
          at_(instructionAddress), length_(length) {}

    /// The value and width of a register, an immediate or a memory operand.
    std::optional<std::pair<std::uint64_t, unsigned>> operand(std::string_view text) const {
        const std::string_view t = trim(text);
        if (const auto bits = registerBits(mode_, t); bits != 0) {
            const auto v = readRegister(mode_, before_, t, at_, length_);
            if (!v) {
                return std::nullopt;
            }
            return std::pair{*v, bits};
        }
        if (const auto n = parseNumber(t)) {
            return std::pair{static_cast<std::uint64_t>(*n), 0U};
        }
        const auto mems = memoryOperands(mode_, t);
        if (mems.size() != 1 || mems[0].size == 0 || mems[0].size > 8) {
            return std::nullopt;
        }
        const auto linear = linearAddress(mems[0]);
        if (!linear) {
            return std::nullopt;
        }
        const auto bytes = read(*linear, mems[0].size);
        if (!bytes) {
            return std::nullopt;
        }
        std::uint64_t v = 0;
        for (std::size_t i = bytes->size(); i-- > 0;) {
            v = (v << 8U) | bytes->at(i);
        }
        return std::pair{v, mems[0].size * 8};
    }

    std::optional<Address> linearAddress(const MemoryOperand& op) const {
        const unsigned addressBits = mode_ == Mode::X86_16 ? 16 : wordSize(mode_) * 8;
        const auto worked = workOut(mode_, op, before_, at_, length_, addressBits);
        if (!worked) {
            return std::nullopt;
        }
        if (mode_ != Mode::X86_16) {
            return op.segment.empty() || op.segment == "ds" || op.segment == "ss" ||
                           op.segment == "es" || op.segment == "cs"
                       ? std::optional<Address>(worked->offset)
                       : std::nullopt;
        }
        const auto seg = registerValue(mode_, before_, segmentOf(op));
        if (!seg) {
            return std::nullopt;
        }
        return (*seg << 4U) + worked->offset;
    }

    /// Memory as it was before the step: what is there now, with the step's changes undone.
    std::optional<Bytes> read(Address address, std::size_t size) const {
        auto current = machine_.readMemory(address, size);
        if (!current) {
            return std::nullopt;
        }
        Bytes bytes = *current;
        for (const auto& change : changes_) {
            for (std::size_t i = 0; i < change.before.size(); ++i) {
                const Address a = change.address + i;
                if (a >= address && a < address + bytes.size()) {
                    bytes.at(a - address) = change.before[i];
                }
            }
        }
        return bytes;
    }

    static std::string segmentOf(const MemoryOperand& op) {
        if (!op.segment.empty()) {
            return op.segment;
        }
        const bool stack = std::any_of(op.terms.begin(), op.terms.end(), [](const AddressTerm& t) {
            return t.reg == "bp" || t.reg == "sp" || t.reg == "ebp" || t.reg == "esp";
        });
        return stack ? "ss" : "ds";
    }

  private:
    Mode mode_;
    const Machine& machine_;
    const RegisterSet& before_;
    const std::vector<MemoryChange>& changes_;
    Address at_;
    std::size_t length_;
};

struct Arithmetic {
    std::uint64_t a = 0;
    std::uint64_t b = 0;
    unsigned bits = 0;
    bool carryIn = false; ///< adds 1 (ADC/ADCS) or takes 1 more away (SBB, SBCS with C clear)
};

std::string carryLine(bool arm, const Classified& c, const Arithmetic& x, bool flagNow,
                      bool& matches) {
    const std::string name = arm ? "C" : "CF";
    const std::uint64_t mask = maskOf(x.bits);
    const std::uint64_t in = x.carryIn ? 1 : 0;
    if (c.kind == Kind::Add) {
        const std::uint64_t s1 = (x.a + x.b) & mask;
        const bool c1 = x.bits >= 64 ? s1 < x.a : (x.a + x.b) > mask;
        const std::uint64_t r = (s1 + in) & mask;
        const bool carry = c1 || (in != 0 && r == 0 && s1 == mask);
        matches = carry == flagNow;
        std::string expr = number(x.a) + " + " + number(x.b);
        if (in != 0) {
            expr += " + 1";
        }
        if (!carry) {
            return fill(text("explain.flag.add.noCarry"),
                        {name, expr, number(r), std::to_string(x.bits)});
        }
        if (x.bits >= 64) {
            return fill(text("explain.flag.add.carry64"), {name, expr, number(mask)});
        }
        return fill(text("explain.flag.add.carry"),
                    {name, expr, number(x.a + x.b + in), number(mask), std::to_string(x.bits)});
    }
    // Subtraction: a - b - in
    const bool borrow = x.a < x.b || (in != 0 && x.a == x.b);
    const std::uint64_t r = (x.a - x.b - in) & mask;
    std::string expr = number(x.a) + " - " + number(x.b);
    if (in != 0) {
        expr += " - 1";
    }
    if (arm) {
        matches = borrow != flagNow; // ARM: C means no borrow
        return borrow ? fill(text("explain.flag.armSub.borrow"), {name, expr, number(x.a)})
                      : fill(text("explain.flag.armSub.noBorrow"), {name, expr, number(r)});
    }
    matches = borrow == flagNow;
    return borrow ? fill(text("explain.flag.sub.borrow"), {name, expr, number(x.a)})
                  : fill(text("explain.flag.sub.noBorrow"), {name, expr, number(r)});
}

std::string overflowLine(bool arm, bool add, const Arithmetic& x, bool flagNow, bool& matches) {
    const std::string name = arm ? "V" : "OF";
    const std::uint64_t mask = maskOf(x.bits);
    const std::uint64_t sign = std::uint64_t{1} << (x.bits - 1);
    const std::uint64_t in = x.carryIn ? 1 : 0;
    const std::uint64_t r = add ? (x.a + x.b + in) & mask : (x.a - x.b - in) & mask;
    const bool overflow =
        add ? ((x.a ^ r) & (x.b ^ r) & sign) != 0 : ((x.a ^ x.b) & (x.a ^ r) & sign) != 0;
    matches = overflow == flagNow;
    const std::int64_t sa = asSigned(x.a, x.bits);
    const std::int64_t sb = asSigned(x.b, x.bits);
    std::string expr = signedTerm(sa) + (add ? " + " : " - ") + signedTerm(sb);
    if (in != 0) {
        expr += add ? " + 1" : " - 1";
    }
    if (!overflow) {
        return fill(text("explain.flag.noOverflow"),
                    {name, expr, std::to_string(asSigned(r, x.bits)), std::to_string(x.bits)});
    }
    const std::string lowest = x.bits >= 64
                                   ? std::to_string(std::numeric_limits<std::int64_t>::min())
                                   : std::to_string(-static_cast<std::int64_t>(sign));
    const std::string highest = std::to_string(static_cast<std::int64_t>(sign - 1));
    if (x.bits >= 64) {
        return fill(text("explain.flag.overflow64"), {name, expr, lowest, highest});
    }
    const std::int64_t exact =
        add ? sa + sb + static_cast<std::int64_t>(in) : sa - sb - static_cast<std::int64_t>(in);
    return fill(text("explain.flag.overflow"),
                {name, expr, std::to_string(exact), lowest, highest, std::to_string(x.bits)});
}

/// The operands' values for an arithmetic step, when CPU Lab can read them all.
std::optional<Arithmetic> arithmeticOperands(Mode mode, const Classified& c,
                                             const std::vector<std::string>& ops,
                                             const BeforeReader& reader,
                                             const RegisterSet& before) {
    const bool arm = isArm(mode);
    std::string_view first;
    std::string_view second;
    std::string_view widthFrom;
    std::optional<std::uint64_t> fixedFirst;
    std::optional<std::uint64_t> fixedSecond;
    if (c.kind == Kind::Inc || c.kind == Kind::Dec) {
        if (ops.size() != 1) {
            return std::nullopt;
        }
        first = ops[0];
        fixedSecond = 1;
        widthFrom = ops[0];
    } else if (c.negate) {
        // x86 "neg al"; ARM64 "negs x0, x1"
        if (ops.empty() || ops.size() > 2) {
            return std::nullopt;
        }
        fixedFirst = 0;
        second = ops.back();
        widthFrom = ops[0];
    } else if (arm && ops.size() == 3 && !c.compare) {
        first = c.reverse ? ops[2] : ops[1];
        second = c.reverse ? ops[1] : ops[2];
        widthFrom = ops[0];
    } else if (ops.size() == 2) {
        first = ops[0];
        second = ops[1];
        widthFrom = ops[0];
    } else {
        return std::nullopt;
    }
    const auto width = reader.operand(widthFrom);
    if (!width || width->second == 0) {
        return std::nullopt;
    }
    Arithmetic x;
    x.bits = width->second;
    const auto valueOf = [&](std::string_view op,
                             std::optional<std::uint64_t> fixed) -> std::optional<std::uint64_t> {
        if (fixed) {
            return fixed;
        }
        const auto v = reader.operand(op);
        if (!v) {
            return std::nullopt;
        }
        return v->first & maskOf(x.bits);
    };
    const auto a = valueOf(first, fixedFirst);
    const auto b = valueOf(second, fixedSecond);
    if (!a || !b) {
        return std::nullopt;
    }
    x.a = *a;
    x.b = *b;
    if (c.withCarry) {
        const auto carry = before.flag(arm ? "C" : "CF");
        if (!carry) {
            return std::nullopt;
        }
        // x86 SBB and ARM SBCS differ: SBCS takes 1 more away when C is 0.
        x.carryIn = (arm && c.kind == Kind::Sub) ? !*carry : *carry;
    }
    return x;
}

std::string flagChanged(const std::string& symbol, bool before, bool after) {
    return fill(text("explain.flag.changed"), {symbol, before ? "1" : "0", after ? "1" : "0"});
}

std::vector<std::string> flagLines(Mode mode, const Instruction& ins, const RegisterSet& before,
                                   const RegisterSet& after, const BeforeReader& reader) {
    const bool arm = isArm(mode);
    const std::string m = lower(ins.mnemonic);
    const Classified c = arm ? classifyArm(m) : classifyX86(m);
    const auto ops = splitOperands(ins.operands);
    std::vector<std::string> lines;
    std::vector<std::string> explained;

    const std::string carryName = arm ? "C" : "CF";
    const std::string overflowName = arm ? "V" : "OF";
    const auto now = [&](const std::string& s) { return after.flag(s).value_or(false); };
    const auto was = [&](const std::string& s) { return before.flag(s).value_or(false); };

    if (c.kind == Kind::Add || c.kind == Kind::Sub || c.kind == Kind::Inc || c.kind == Kind::Dec) {
        Classified asArith = c;
        if (c.kind == Kind::Inc) {
            asArith.kind = Kind::Add;
        } else if (c.kind == Kind::Dec) {
            asArith.kind = Kind::Sub;
        }
        if (const auto x = arithmeticOperands(mode, c, ops, reader, before)) {
            if (c.kind == Kind::Inc || c.kind == Kind::Dec) {
                if (now(carryName) == was(carryName)) {
                    lines.push_back(fill(text("explain.flag.incKeepsCarry"), {carryName}));
                    explained.push_back(carryName);
                }
            } else {
                bool ok = false;
                auto line = carryLine(arm, asArith, *x, now(carryName), ok);
                if (ok) {
                    lines.push_back(std::move(line));
                    explained.push_back(carryName);
                }
            }
            bool ok = false;
            auto line = overflowLine(arm, asArith.kind == Kind::Add, *x, now(overflowName), ok);
            if (ok) {
                lines.push_back(std::move(line));
                explained.push_back(overflowName);
            }
        }
    } else if (c.kind == Kind::Logic && !arm) {
        if (!now("CF") && !now("OF")) {
            lines.push_back(fill(text("explain.flag.logic"), {"CF", "OF"}));
            explained.push_back("CF");
            explained.push_back("OF");
        }
    } else if (c.kind == Kind::Shift && !ops.empty()) {
        std::optional<std::uint64_t> count;
        if (ops.size() >= 2) {
            if (const auto v = reader.operand(ops.back())) {
                count = v->first & (wordSize(mode) == 8 ? 0x3FU : 0x1FU);
            }
        } else {
            count = 1;
        }
        if (count && *count != 0) {
            lines.push_back(
                fill(text(now(carryName) ? "explain.flag.shift.set" : "explain.flag.shift.clear"),
                     {carryName, arm && ops.size() == 3 ? ops[1] : ops[0]}));
            explained.push_back(carryName);
        }
    }

    const bool resultFlags = c.kind != Kind::Other;
    const bool cmpLike = c.compare;
    for (const auto& flag : after.flags) {
        if (std::find(explained.begin(), explained.end(), flag.symbol) != explained.end()) {
            continue;
        }
        const bool wasSet = was(flag.symbol);
        if (wasSet == flag.set) {
            continue;
        }
        std::string key;
        if (resultFlags) {
            const std::string& s = flag.symbol;
            if (s == "ZF" || s == "Z") {
                key = cmpLike ? (flag.set ? "explain.flag.zero.equal" : "explain.flag.zero.differ")
                              : (flag.set ? "explain.flag.zero.set" : "explain.flag.zero.clear");
            } else if (s == "SF" || s == "N") {
                key = flag.set ? "explain.flag.sign.set" : "explain.flag.sign.clear";
            } else if (s == "PF") {
                key = flag.set ? "explain.flag.parity.set" : "explain.flag.parity.clear";
            } else if (s == "AF") {
                key = flag.set ? "explain.flag.aux.set" : "explain.flag.aux.clear";
            }
        }
        lines.push_back(key.empty() ? flagChanged(flag.symbol, wasSet, flag.set)
                                    : fill(text(key), {flag.symbol}));
    }
    if (lines.empty()) {
        lines.emplace_back(text("explain.flag.none"));
    }
    return lines;
}

} // namespace

// --- public helpers ---------------------------------------------------------------------------

std::vector<std::string> splitOperands(std::string_view operands) {
    std::vector<std::string> out;
    int depth = 0;
    std::size_t start = 0;
    for (std::size_t i = 0; i <= operands.size(); ++i) {
        const char c = i < operands.size() ? operands[i] : ',';
        if (c == '[' || c == '{' || c == '(') {
            ++depth;
        } else if ((c == ']' || c == '}' || c == ')') && depth > 0) {
            --depth;
        } else if (c == ',' && (depth == 0 || i == operands.size())) {
            const auto part = trim(operands.substr(start, i - start));
            if (!part.empty()) {
                out.emplace_back(part);
            }
            start = i + 1;
        }
    }
    return out;
}

std::vector<MemoryOperand> memoryOperands(Mode mode, std::string_view operands) {
    std::vector<MemoryOperand> out;
    const auto ops = splitOperands(operands);
    for (std::size_t i = 0; i < ops.size(); ++i) {
        if (ops[i].find('[') == std::string::npos) {
            continue;
        }
        auto parsed = isArm(mode) ? parseArmMemory(ops[i]) : parseX86Memory(ops[i]);
        if (!parsed) {
            continue;
        }
        // ARM post-index: "[x1], #8" - the address is the base alone, then the base grows.
        if (isArm(mode) && !parsed->writeBack && parsed->terms.size() == 1 && i + 1 < ops.size()) {
            if (const auto step = parseNumber(ops[i + 1]);
                step && trim(ops[i + 1]).front() == '#') {
                parsed->hasPostIndex = true;
                parsed->postIndex = *step;
            }
        }
        out.push_back(std::move(*parsed));
    }
    return out;
}

std::string describeInstruction(Mode mode, std::string_view mnemonic, std::string_view operands) {
    const std::string m = lower(trim(mnemonic));
    if (m.empty()) {
        return std::string(text("explain.noNext"));
    }
    const auto ops = splitOperands(operands);
    return isArm(mode) ? describeArm(m, ops) : describeX86(mode, m, ops);
}

std::optional<std::uint64_t> registerValue(Mode mode, const RegisterSet& registers,
                                           std::string_view name) {
    const auto place = placeOf(mode, &registers, name);
    if (!place) {
        return std::nullopt;
    }
    if (place->zero) {
        return 0;
    }
    const auto value = registers.value(place->snapshotName);
    if (!value) {
        return std::nullopt;
    }
    return (*value >> place->shift) & maskOf(place->bits);
}

unsigned registerBits(Mode mode, std::string_view name) {
    const auto place = placeOf(mode, nullptr, name);
    return place ? place->bits : 0;
}

// --- the Explain tab --------------------------------------------------------------------------

Explanation DebuggerViewModel::explanation() const {
    Explanation out;
    if (!machine_ || nothingToRun()) {
        return out;
    }
    const RegisterSet now = machine_->registers();
    const Address base =
        mode_ == Mode::X86_16 ? MemoryLayout::linear(MemoryLayout::kDosSegment, 0) : 0;

    if (!finished()) {
        const Address at = machine_->pc();
        std::optional<Instruction> ins;
        if (const auto bytes = machine_->readMemory(at, kLongestInstruction)) {
            if (auto decoded = disassembler_.decodeOne(*bytes, at - base)) {
                ins = std::move(decoded).value();
            }
        }
        if (ins) {
            out.next = fill(text("explain.next"), {ins->text()});
            out.what = describeInstruction(mode_, ins->mnemonic, ins->operands);
            const std::vector<MemoryChange> none;
            const BeforeReader reader(mode_, *machine_, now, none, at - base, ins->bytes.size());
            const unsigned addressBits = mode_ == Mode::X86_16 ? 16 : wordSize(mode_) * 8;
            const bool lea = lower(ins->mnemonic) == "lea";
            const auto ops = splitOperands(ins->operands);
            for (const auto& op : memoryOperands(mode_, ins->operands)) {
                const auto worked =
                    workOut(mode_, op, now, at - base, ins->bytes.size(), addressBits);
                if (!worked) {
                    continue;
                }
                const std::string offsetText = hex(worked->offset, (addressBits + 3) / 4);
                const bool plain = op.terms.size() == 1 && op.terms[0].reg.empty();
                out.address.push_back(
                    plain ? fill(text("explain.address.plain"), {op.text, offsetText})
                          : fill(text("explain.address.sum"), {op.text, worked->sum, offsetText}));
                Address linear = worked->offset;
                bool haveLinear = true;
                if (mode_ == Mode::X86_16) {
                    const std::string seg = BeforeReader::segmentOf(op);
                    if (const auto segValue = registerValue(mode_, now, seg)) {
                        linear = (*segValue << 4U) + worked->offset;
                        out.address.push_back(
                            fill(text("explain.address.segment"),
                                 {upper(seg), hex(*segValue, 4), offsetText, hex(linear, 5)}));
                    } else {
                        haveLinear = false;
                    }
                } else if (!op.segment.empty() && op.segment != "ds" && op.segment != "es" &&
                           op.segment != "ss" && op.segment != "cs") {
                    out.address.push_back(
                        fill(text("explain.address.otherSegment"), {upper(op.segment)}));
                    haveLinear = false;
                }
                if (op.writeBack && !op.terms.empty()) {
                    out.address.push_back(
                        fill(text("explain.address.writeBack"), {upper(op.terms[0].reg)}));
                }
                if (op.hasPostIndex && !op.terms.empty()) {
                    out.address.push_back(
                        fill(text("explain.address.postIndex"),
                             {upper(op.terms[0].reg), std::to_string(op.postIndex)}));
                }
                if (lea) {
                    out.address.emplace_back(text("explain.address.lea"));
                    continue;
                }
                const unsigned size =
                    isArm(mode_) ? armAccessSize(mode_, ins->mnemonic, ops.empty() ? "" : ops[0])
                                 : op.size;
                if (!haveLinear || size == 0) {
                    continue;
                }
                const auto shown = std::min<std::size_t>(size, kMostBytesShown);
                if (const auto held = reader.read(linear, shown)) {
                    out.address.push_back(
                        shown == 1 ? fill(text("explain.address.holdsOne"), {hexBytes(*held)})
                                   : fill(text("explain.address.holds"),
                                          {std::to_string(shown), hexBytes(*held)}));
                } else {
                    out.address.emplace_back(text("explain.address.unreadable"));
                }
            }
        }
    }

    if (lastStep_) {
        const Address at = lastStep_->pc;
        const BeforeReader probe(mode_, *machine_, lastStep_->before, lastStep_->memory, at - base,
                                 0);
        std::optional<Instruction> ins;
        if (const auto bytes = probe.read(at, kLongestInstruction)) {
            if (auto decoded = disassembler_.decodeOne(*bytes, at - base)) {
                ins = std::move(decoded).value();
            }
        }
        if (ins) {
            out.last = fill(text("explain.last"), {ins->text()});
            const BeforeReader reader(mode_, *machine_, lastStep_->before, lastStep_->memory,
                                      at - base, ins->bytes.size());
            out.flags = flagLines(mode_, *ins, lastStep_->before, now, reader);
        }
    }
    return out;
}

} // namespace cpulab::viewmodel
