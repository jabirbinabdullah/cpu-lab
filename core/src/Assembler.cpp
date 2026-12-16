// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/core/Assembler.hpp"

#include <keystone/keystone.h>
#include <optional>
#include <string>
#include <string_view>

namespace cpulab {

struct Assembler::Impl {
    ks_engine* engine = nullptr;
    std::string openError;
    bool hexNumbers = false;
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
bool isLabelChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == '.' || c == '$' || c == '@' || c == '?';
}

/// Says plainly what is wrong with input that Keystone would only call an "Invalid macro":
///  - a statement that starts with punctuation such as "+", "[" or "]";
///  - a character the assembler cannot read: "?", "`", a byte outside printable ASCII, a zero
///    byte (Keystone would stop reading there), or a quote that is never closed.
/// Before our patch 0110 Keystone looped forever on these (found by the robustness tests in
/// Phase 6), so the Assembler tests also prove that they return at once. "//" and "/*" comments,
/// ".directive" names, labels and quoted text are allowed.
std::optional<std::string> explainBadInput(std::string_view text, bool x86) {
    constexpr std::string_view kUnsafeStart = "!$%&()*+,-./:<=>[\\]^|~";
    auto describe = [](char c) {
        const auto u = static_cast<unsigned char>(c);
        if (u < 0x20 || u >= 0x7F) {
            constexpr char kDigits[] = "0123456789ABCDEF";
            return std::string("a byte that is not plain text (") + kDigits[u >> 4U] +
                   kDigits[u & 0xFU] + "h)";
        }
        return std::string("\"") + c + "\"";
    };
    std::size_t i = 0;
    while (i < text.size()) {
        // At the start of a statement: skip blanks and any "label:" prefixes.
        while (i < text.size() && (text[i] == ' ' || text[i] == '\t' || text[i] == '\r')) {
            ++i;
        }
        for (std::size_t j = i; j < text.size() && isLabelChar(text[j]); ++j) {
            if (j + 1 < text.size() && text[j + 1] == ':') {
                i = j + 2;
                while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) {
                    ++i;
                }
                j = i - 1; // look for another label after this one
            }
        }
        if (i < text.size()) {
            const char c = text[i];
            const char next = i + 1 < text.size() ? text[i + 1] : '\0';
            const bool comment = c == '/' && (next == '/' || next == '*');
            const bool directive = c == '.' && ((next >= 'a' && next <= 'z') ||
                                                (next >= 'A' && next <= 'Z') || next == '_');
            if (!comment && !directive && kUnsafeStart.find(c) != std::string_view::npos) {
                return "an instruction cannot start with " + describe(c) + ".";
            }
        }
        // Check the rest of the statement, up to ';' or a newline.
        char quote = '\0';
        bool lineComment = false;
        bool blockComment = false;
        for (; i < text.size(); ++i) {
            const char c = text[i];
            const char next = i + 1 < text.size() ? text[i + 1] : '\0';
            if (c == '\n') {
                if (quote != '\0') {
                    return "a quote (" + describe(quote) + ") is opened but never closed.";
                }
                ++i;
                break;
            }
            if (lineComment) {
                continue;
            }
            if (blockComment) {
                if (c == '*' && next == '/') {
                    blockComment = false;
                    ++i;
                }
                continue;
            }
            if (c == '\0') {
                // Keystone reads the text only up to here, which would leave a quote open.
                return "it contains " + describe(c) + ", which the assembler cannot read.";
            }
            if (quote != '\0') {
                if (c == '\\') {
                    ++i;
                } else if (c == quote) {
                    quote = '\0';
                }
                continue;
            }
            const auto u = static_cast<unsigned char>(c);
            if (c == '"' || c == '\'') {
                quote = c;
            } else if ((c == '#' && x86) || (c == '/' && next == '/')) {
                lineComment = true;
            } else if (c == '/' && next == '*') {
                blockComment = true;
                ++i;
            } else if (c == ';') {
                ++i;
                break;
            } else if (c == '?' || c == '`' || (u < 0x20 && c != '\t' && c != '\r') || u >= 0x7F) {
                return "it contains " + describe(c) + ", which the assembler cannot read.";
            }
        }
        if (quote != '\0' && i >= text.size()) {
            return "a quote (" + describe(quote) + ") is opened but never closed.";
        }
    }
    return std::nullopt;
}

bool isHexDigit(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}

bool isWordChar(char c) {
    return isHexDigit(c) || (c >= 'G' && c <= 'Z') || (c >= 'g' && c <= 'z') || c == '_' ||
           c == '.' || c == '@' || c == '$';
}

bool equalsIgnoringCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
        if (lower(a[i]) != lower(b[i])) {
            return false;
        }
    }
    return true;
}

/// DEBUG reads every number as hex, so "MOV AL,FF" means 0xFF. Keystone's hex option only reads
/// numbers that start with 0-9 and have no letters, so write each bare hex number in the operands
/// as 0x... first. The mnemonic (and any LOCK/REP prefix) is left alone: ADC, ADD, DAA and DEC
/// are words that look like hex. Text in quotes, and numbers written as 0FFh, stay as they are.
std::string hexOperandsAsPrefixed(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 16);
    std::size_t i = 0;
    while (i < text.size()) {
        // The start of a statement: copy blanks, prefixes and the mnemonic unchanged.
        bool mnemonicDone = false;
        while (!mnemonicDone) {
            while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) {
                out += text[i++];
            }
            const std::size_t start = i;
            while (i < text.size() && isWordChar(text[i])) {
                ++i;
            }
            const std::string_view word = text.substr(start, i - start);
            out += word;
            mnemonicDone = true;
            for (const std::string_view prefix :
                 {"lock", "rep", "repe", "repz", "repne", "repnz"}) {
                if (equalsIgnoringCase(word, prefix)) {
                    mnemonicDone = false;
                }
            }
            if (word.empty()) {
                break;
            }
        }
        // The operands, up to the end of the statement.
        char quote = '\0';
        while (i < text.size()) {
            const char c = text[i];
            if (quote != '\0') {
                out += c;
                ++i;
                if (c == quote) {
                    quote = '\0';
                }
                continue;
            }
            if (c == '\'' || c == '"') {
                quote = c;
                out += c;
                ++i;
                continue;
            }
            if (c == ';' || c == '\n') {
                out += c;
                ++i;
                break;
            }
            if (isWordChar(c)) {
                std::size_t end = i;
                bool allHex = true;
                while (end < text.size() && isWordChar(text[end])) {
                    allHex = allHex && isHexDigit(text[end]);
                    ++end;
                }
                if (allHex) {
                    out += "0x";
                }
                out += text.substr(i, end - i);
                i = end;
                continue;
            }
            out += c;
            ++i;
        }
    }
    return out;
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
        impl_->hexNumbers = options.hexNumbersByDefault;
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
    if (const auto problem = explainBadInput(text, isX86(mode_))) {
        return Error{std::string("Cannot assemble \"") + source + "\": " + *problem};
    }
    const std::string input = impl_->hexNumbers ? hexOperandsAsPrefixed(text) : source;
    unsigned char* encoding = nullptr;
    std::size_t size = 0;
    std::size_t statements = 0;
    if (ks_asm(impl_->engine, input.c_str(), address, &encoding, &size, &statements) != 0) {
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
