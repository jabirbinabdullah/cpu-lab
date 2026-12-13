// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/microarch/MicroOp.hpp"

#include <array>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <map>
#include <optional>
#include <sstream>

namespace cpulab::microarch {

std::string_view kindName(OpKind kind) noexcept {
    switch (kind) {
    case OpKind::Alu:
        return "ALU";
    case OpKind::Mul:
        return "Multiply";
    case OpKind::Load:
        return "Load";
    case OpKind::Store:
        return "Store";
    case OpKind::Branch:
        return "Branch";
    case OpKind::Nop:
        return "Nop";
    }
    return "?";
}

namespace {

struct Parsed {
    std::string text;
    std::string op;
    std::vector<std::string> args;
    std::size_t lineNumber = 0;
};

std::string lower(std::string s) {
    for (auto& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string trimmed(std::string_view s) {
    const auto a = s.find_first_not_of(" \t\r");
    if (a == std::string_view::npos) {
        return {};
    }
    const auto b = s.find_last_not_of(" \t\r");
    return std::string(s.substr(a, b - a + 1));
}

std::optional<int> reg(const std::string& s) {
    if (s.size() < 2 || (s[0] != 'r' && s[0] != 'x')) {
        return std::nullopt;
    }
    int n = 0;
    const auto [p, ec] = std::from_chars(s.data() + 1, s.data() + s.size(), n);
    if (ec != std::errc() || p != s.data() + s.size() || n < 0 || n > 31) {
        return std::nullopt;
    }
    return n;
}

/// Register arithmetic wraps around at 64 bits, like a real register, instead of
/// overflowing (which is undefined behaviour for signed numbers in C++).
std::int64_t wrap(std::uint64_t value) {
    return static_cast<std::int64_t>(value);
}
std::int64_t wrapAdd(std::int64_t a, std::int64_t b) {
    return wrap(static_cast<std::uint64_t>(a) + static_cast<std::uint64_t>(b));
}
std::int64_t wrapSub(std::int64_t a, std::int64_t b) {
    return wrap(static_cast<std::uint64_t>(a) - static_cast<std::uint64_t>(b));
}
std::int64_t wrapMul(std::int64_t a, std::int64_t b) {
    return wrap(static_cast<std::uint64_t>(a) * static_cast<std::uint64_t>(b));
}

std::optional<std::int64_t> number(const std::string& s) {
    std::int64_t n = 0;
    const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), n);
    if (ec != std::errc() || p != s.data() + s.size()) {
        return std::nullopt;
    }
    return n;
}

/// "8(r2)" -> {8, 2}
std::optional<std::pair<std::int64_t, int>> memoryOperand(const std::string& s) {
    const auto open = s.find('(');
    if (open == std::string::npos || s.back() != ')') {
        return std::nullopt;
    }
    const auto offset = open == 0 ? std::optional<std::int64_t>(0) : number(s.substr(0, open));
    const auto base = reg(s.substr(open + 1, s.size() - open - 2));
    if (!offset || !base) {
        return std::nullopt;
    }
    return std::make_pair(*offset, *base);
}

Error lineError(const Parsed& p, std::string_view what) {
    return Error{"Line " + std::to_string(p.lineNumber) + " (\"" + p.text +
                 "\"): " + std::string(what)};
}

} // namespace

Expected<std::vector<MicroOp>> traceTeachingProgram(std::string_view source, std::size_t maxSteps) {
    std::vector<Parsed> program;
    std::map<std::string, std::size_t> labels;
    std::istringstream in{std::string(source)};
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(in, line)) {
        ++lineNumber;
        if (const auto hash = line.find('#'); hash != std::string::npos) {
            line.erase(hash);
        }
        std::string text = trimmed(line);
        while (true) {
            const auto colon = text.find(':');
            if (colon == std::string::npos) {
                break;
            }
            const std::string label = lower(trimmed(text.substr(0, colon)));
            if (label.empty() || label.find_first_of(" \t,") != std::string::npos) {
                return Error{"Line " + std::to_string(lineNumber) + ": a label must be one word."};
            }
            labels[label] = program.size();
            text = trimmed(text.substr(colon + 1));
        }
        if (text.empty()) {
            continue;
        }
        Parsed p;
        p.text = text;
        p.lineNumber = lineNumber;
        const auto space = text.find_first_of(" \t");
        p.op = lower(text.substr(0, space));
        if (space != std::string::npos) {
            std::istringstream args(text.substr(space));
            std::string a;
            while (std::getline(args, a, ',')) {
                a = lower(trimmed(a));
                if (!a.empty()) {
                    p.args.push_back(a);
                }
            }
        }
        program.push_back(std::move(p));
    }
    if (program.empty()) {
        return Error{"The program is empty."};
    }

    std::array<std::int64_t, 32> regs{};
    std::map<std::int64_t, std::int64_t> memory;
    std::vector<MicroOp> trace;
    std::size_t pc = 0;
    while (pc < program.size()) {
        if (trace.size() >= maxSteps) {
            return Error{"The program ran for " + std::to_string(maxSteps) +
                         " steps without ending. Check the loop condition."};
        }
        const Parsed& p = program[pc];
        MicroOp op;
        op.text = p.text;
        op.pc = static_cast<Address>(pc * 4);
        std::size_t next = pc + 1;
        const auto& a = p.args;
        auto needRegs = [&](std::size_t count) -> std::optional<Error> {
            if (a.size() != count) {
                return lineError(p, "expects " + std::to_string(count) + " operands.");
            }
            return std::nullopt;
        };

        if (p.op == "add" || p.op == "sub" || p.op == "and" || p.op == "or" || p.op == "xor" ||
            p.op == "slt" || p.op == "mul") {
            if (auto e = needRegs(3)) {
                return *e;
            }
            const auto rd = reg(a[0]);
            const auto rs = reg(a[1]);
            const auto rt = reg(a[2]);
            if (!rd || !rs || !rt) {
                return lineError(p, "use registers r0 to r31.");
            }
            const auto x = regs.at(static_cast<std::size_t>(*rs));
            const auto y = regs.at(static_cast<std::size_t>(*rt));
            std::int64_t r = 0;
            if (p.op == "add") {
                r = wrapAdd(x, y);
            } else if (p.op == "sub") {
                r = wrapSub(x, y);
            } else if (p.op == "and") {
                r = x & y;
            } else if (p.op == "or") {
                r = x | y;
            } else if (p.op == "xor") {
                r = x ^ y;
            } else if (p.op == "slt") {
                r = x < y ? 1 : 0;
            } else {
                r = wrapMul(x, y);
            }
            op.kind = p.op == "mul" ? OpKind::Mul : OpKind::Alu;
            op.dest = *rd;
            op.sources = {*rs, *rt};
            if (*rd != 0) {
                regs.at(static_cast<std::size_t>(*rd)) = r;
            }
        } else if (p.op == "addi") {
            if (auto e = needRegs(3)) {
                return *e;
            }
            const auto rd = reg(a[0]);
            const auto rs = reg(a[1]);
            const auto imm = number(a[2]);
            if (!rd || !rs || !imm) {
                return lineError(p, "use: addi rd, rs, number");
            }
            op.dest = *rd;
            op.sources = {*rs};
            if (*rd != 0) {
                regs.at(static_cast<std::size_t>(*rd)) =
                    wrapAdd(regs.at(static_cast<std::size_t>(*rs)), *imm);
            }
        } else if (p.op == "lw" || p.op == "sw") {
            if (auto e = needRegs(2)) {
                return *e;
            }
            const auto rt = reg(a[0]);
            const auto mem = memoryOperand(a[1]);
            if (!rt || !mem) {
                return lineError(p, "use: " + p.op + " rt, offset(rs)");
            }
            const std::int64_t address =
                wrapAdd(regs.at(static_cast<std::size_t>(mem->second)), mem->first);
            op.memoryAddress = static_cast<Address>(address);
            if (p.op == "lw") {
                op.kind = OpKind::Load;
                op.dest = *rt;
                op.sources = {mem->second};
                if (*rt != 0) {
                    regs.at(static_cast<std::size_t>(*rt)) = memory[address];
                }
            } else {
                op.kind = OpKind::Store;
                op.sources = {*rt, mem->second};
                memory[address] = regs.at(static_cast<std::size_t>(*rt));
            }
        } else if (p.op == "beq" || p.op == "bne") {
            if (auto e = needRegs(3)) {
                return *e;
            }
            const auto rs = reg(a[0]);
            const auto rt = reg(a[1]);
            const auto target = labels.find(a[2]);
            if (!rs || !rt || target == labels.end()) {
                return lineError(p, "use: " + p.op + " rs, rt, label (and define the label)");
            }
            const bool equal =
                regs.at(static_cast<std::size_t>(*rs)) == regs.at(static_cast<std::size_t>(*rt));
            op.kind = OpKind::Branch;
            op.sources = {*rs, *rt};
            op.taken = p.op == "beq" ? equal : !equal;
            if (op.taken) {
                next = target->second;
            }
        } else if (p.op == "j") {
            if (auto e = needRegs(1)) {
                return *e;
            }
            const auto target = labels.find(a[0]);
            if (target == labels.end()) {
                return lineError(p, "unknown label.");
            }
            op.kind = OpKind::Branch;
            op.taken = true;
            next = target->second;
        } else if (p.op == "nop") {
            op.kind = OpKind::Nop;
        } else {
            return lineError(p, "unknown instruction \"" + p.op + "\".");
        }
        trace.push_back(std::move(op));
        pc = next;
    }
    return trace;
}

} // namespace cpulab::microarch
