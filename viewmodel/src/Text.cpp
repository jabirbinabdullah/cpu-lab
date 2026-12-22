// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/viewmodel/Text.hpp"

#include <array>

namespace cpulab::viewmodel {

namespace {

struct Entry {
    std::string_view key;
    std::string_view english;
    std::string_view indonesian; // empty until version 1.4 translates it
};

// Keep one key per line, grouped by screen. The Indonesian column stays empty for now.
constexpr std::array kTable = {
    // Presentation mode (F-CLS1)
    Entry{"presentation.title", "Presentation mode", ""},
    Entry{"presentation.on", "Presentation mode: on", ""},
    Entry{"presentation.off", "Presentation mode: off", ""},
    Entry{"presentation.tooltip", "Large text and strong contrast for a projector (Ctrl+Shift+P)",
          ""},
    Entry{"presentation.size", "Presentation text size", ""},
    Entry{"presentation.help",
          "Makes every page bigger and its text darker, for the back of the room. Turn it on or "
          "off here, with the Presentation mode button at the bottom of the menu, or with "
          "Ctrl+Shift+P. Menus that pop up keep their normal size.",
          ""},

    // Predict, then step (F-CLS7)
    Entry{"predict.tab", "Predict, then step", ""},
    Entry{"predict.help",
          "Pick a register or flag, type what it will be after the next instruction, then press "
          "Step and check. Register values are hex, as in DEBUG. For a flag, type 1 or 0, or "
          "DEBUG's words such as ZR and NZ.",
          ""},
    Entry{"predict.target", "Register or flag", ""},
    Entry{"predict.guess", "I expect", ""},
    Entry{"predict.guessHint", "for example 0005, or 1 for a flag", ""},
    Entry{"predict.button", "Step and check", ""},
    Entry{"predict.resetScore", "Reset score", ""},
    Entry{"predict.right", "Right: {1} is now {2}.", ""},
    Entry{"predict.wrong", "Not quite: you expected {1}, but {2} is now {3}.", ""},
    Entry{"predict.score.none", "No predictions yet.", ""},
    Entry{"predict.score", "Score: {1} right out of {2}.", ""},
    Entry{"predict.error.noTarget", "Pick a register or flag first.", ""},
    Entry{"predict.error.unknownTarget", "There is no register or flag called {1}.", ""},
    Entry{"predict.error.empty", "Type what you expect first. Nothing was run.", ""},
    Entry{"predict.error.hex",
          "Type the value in hex, for example 1F, 0x1F or 1Fh. Nothing was run.", ""},
    Entry{"predict.error.tooBig",
          "That is more than {1} can hold ({2} hex digits). Nothing was run.", ""},
    Entry{"predict.error.flag",
          "For {1}, type 1 or 0 (set or clear), or DEBUG's word for it. Nothing was run.", ""},

    // Save and open a session (F-CLS2), export as text (F-CLS3)
    Entry{"session.save", "Save session", ""},
    Entry{"session.saveTooltip",
          "Save the source, registers, memory and breakpoints as one .cpulab file", ""},
    Entry{"session.export", "Export as text", ""},
    Entry{"session.exportTooltip",
          "Save the registers, flags, code, memory and stack as a .txt file for a lab report", ""},
    Entry{"session.fileType", "CPU Lab session", ""},
    Entry{"session.textType", "Text file", ""},
    Entry{"session.saved", "Saved the session as {1}.", ""},
    Entry{"session.exported", "Exported the screen as {1}.", ""},
    Entry{"session.opened", "Opened the session. Back cannot go further back than this point.", ""},
    Entry{"session.saveFailed", "The session could not be saved", ""},
    Entry{"session.exportFailed", "The text could not be saved", ""},
    Entry{"session.openFailed", "The session could not be opened", ""},
    Entry{"session.error.noMachine", "There is nothing to save: the CPU did not start.", ""},
    Entry{"session.error.tooMuchMemory",
          "The program changed more than 4 MB of memory, which is too much to save.", ""},
    Entry{"session.error.notSession", "This is not a CPU Lab session file.", ""},
    Entry{"session.error.noCpu", "The session file does not say which CPU it is for.", ""},
    Entry{"session.error.line", "Line {1} of the session file is damaged: {2}", ""},
    Entry{"session.error.cpu", "it names a CPU that CPU Lab does not know.", ""},
    Entry{"session.error.bytes", "its bytes are not pairs of hex digits.", ""},
    Entry{"session.error.register", "it should be a register name and a hex value.", ""},
    Entry{"session.error.address", "it should be a hex address.", ""},
    Entry{"session.error.unknown", "CPU Lab does not know what it means.", ""},
    Entry{"export.title", "CPU Lab: {1}", ""},
    Entry{"export.empty", "No program is loaded.", ""},
    Entry{"export.registers", "Registers", ""},
    Entry{"export.flags", "Flags", ""},
    Entry{"export.code", "Code (> next instruction, * breakpoint)", ""},
    Entry{"export.memory", "Memory from {1}", ""},
    Entry{"export.stack", "Stack (> top)", ""},
    Entry{"export.output", "Program output", ""},
    // Explain the current instruction (F-EXPL)
    Entry{"explain.tab", "Explain", ""},
    Entry{"explain.next", "Next instruction: {1}", ""},
    Entry{"explain.noNext",
          "There is no next instruction to explain: assemble or open a program, or press Reset if "
          "it has ended.",
          ""},
    Entry{"explain.heading.address", "Memory it uses", ""},
    Entry{"explain.heading.flags", "Why the flags are set this way", ""},
    Entry{"explain.last", "Last step: {1}", ""},
    Entry{"explain.noLast",
          "Press Step (F10) to run one instruction. Then this part says why it set or cleared each "
          "flag. Run, Back and DEBUG commands do not count as one step.",
          ""},
    Entry{"explain.unknown",
          "CPU Lab has no plain-words note for {1} yet. Step it and watch which registers, flags "
          "and memory change.",
          ""},
    Entry{"explain.address.sum", "{1} uses the address {2} = {3}.", ""},
    Entry{"explain.address.plain", "{1} uses the address {2}.", ""},
    Entry{"explain.address.segment",
          "In 16-bit mode the CPU adds the segment: {1} ({2}) x 10h + {3} = {4}, the real (linear) "
          "address.",
          ""},
    Entry{"explain.address.otherSegment",
          "It also adds the start of segment {1}, which CPU Lab does not show, so the full address "
          "is not worked out here.",
          ""},
    Entry{"explain.address.holds", "The {1} bytes there hold {2} now, lowest byte first.", ""},
    Entry{"explain.address.holdsOne", "The byte there holds {1} now.", ""},
    Entry{"explain.address.lea", "LEA keeps the address itself and does not read the memory there.",
          ""},
    Entry{"explain.address.writeBack", "Afterwards {1} is set to this address.", ""},
    Entry{"explain.address.postIndex", "Afterwards {1} changes by {2}.", ""},
    Entry{"explain.address.unreadable", "CPU Lab cannot read the memory there.", ""},
    Entry{
        "explain.flag.add.carry",
        "{1} is 1 because the unsigned sum {2} = {3} is more than {4}, the largest {5}-bit number.",
        ""},
    Entry{"explain.flag.add.carry64",
          "{1} is 1 because the unsigned sum {2} is more than {3}, the largest 64-bit number.", ""},
    Entry{"explain.flag.add.noCarry",
          "{1} is 0 because the unsigned sum {2} = {3} fits in {4} bits.", ""},
    Entry{"explain.flag.sub.borrow",
          "{1} is 1 because the unsigned subtraction {2} needs a borrow: it takes away more than "
          "{3}.",
          ""},
    Entry{"explain.flag.sub.noBorrow",
          "{1} is 0 because the unsigned subtraction {2} = {3} needs no borrow.", ""},
    Entry{"explain.flag.armSub.borrow",
          "{1} is 0 because the unsigned subtraction {2} needs a borrow: it takes away more than "
          "{3}. After a subtraction, ARM clears C for a borrow, the opposite of x86's CF.",
          ""},
    Entry{"explain.flag.armSub.noBorrow",
          "{1} is 1 because the unsigned subtraction {2} = {3} needs no borrow. After a "
          "subtraction, ARM sets C when there is no borrow, the opposite of x86's CF.",
          ""},
    Entry{"explain.flag.overflow",
          "{1} is 1 because, as signed numbers, {2} = {3}, which is outside {4} to {5}, the range "
          "of signed {6}-bit numbers.",
          ""},
    Entry{"explain.flag.overflow64",
          "{1} is 1 because, as signed numbers, {2} is outside {3} to {4}, the range of signed "
          "64-bit numbers.",
          ""},
    Entry{"explain.flag.noOverflow",
          "{1} is 0 because, as signed numbers, {2} = {3}, which fits in signed {4} bits.", ""},
    Entry{"explain.flag.incKeepsCarry",
          "{1} stays as it was, because INC and DEC do not change it.", ""},
    Entry{"explain.flag.logic",
          "{1} and {2} are 0, because AND, OR, XOR and TEST always clear them.", ""},
    Entry{"explain.flag.shift.set", "{1} is 1 because the last bit moved out of {2} was 1.", ""},
    Entry{"explain.flag.shift.clear", "{1} is 0 because the last bit moved out of {2} was 0.", ""},
    Entry{"explain.flag.zero.set", "{1} is 1 because the result is 0.", ""},
    Entry{"explain.flag.zero.clear", "{1} is 0 because the result is not 0.", ""},
    Entry{"explain.flag.zero.equal", "{1} is 1 because the two values are equal.", ""},
    Entry{"explain.flag.zero.differ", "{1} is 0 because the two values are different.", ""},
    Entry{"explain.flag.sign.set",
          "{1} is 1 because the top bit of the result is 1: as a signed number it is negative.",
          ""},
    Entry{"explain.flag.sign.clear",
          "{1} is 0 because the top bit of the result is 0: as a signed number it is not negative.",
          ""},
    Entry{"explain.flag.parity.set",
          "{1} is 1 because the lowest 8 bits of the result have an even number of 1 bits.", ""},
    Entry{"explain.flag.parity.clear",
          "{1} is 0 because the lowest 8 bits of the result have an odd number of 1 bits.", ""},
    Entry{"explain.flag.aux.set",
          "{1} is 1 because a carry or borrow passed between bit 3 and bit 4. It is used for "
          "decimal (BCD) arithmetic.",
          ""},
    Entry{"explain.flag.aux.clear",
          "{1} is 0 because no carry or borrow passed between bit 3 and bit 4.", ""},
    Entry{"explain.flag.changed", "{1} changed from {2} to {3}.", ""},
    Entry{"explain.flag.none", "The last step did not change any flags.", ""},
    Entry{"explain.unit.1", "byte", ""},
    Entry{"explain.unit.2", "word", ""},
    Entry{"explain.unit.4", "doubleword", ""},
    Entry{"explain.unit.8", "quadword", ""},
    Entry{"explain.x86.mov", "Copies {2} into {1}. The flags do not change.", ""},
    Entry{"explain.x86.movzx",
          "Copies {2} into the wider {1} and fills the extra high bits with zeros. The flags do "
          "not change.",
          ""},
    Entry{"explain.x86.movsx",
          "Copies {2} into the wider {1} and fills the extra high bits with copies of its sign "
          "bit, so a negative number stays negative. The flags do not change.",
          ""},
    Entry{"explain.x86.movsxd",
          "Copies {2} into the wider {1} and fills the extra high bits with copies of its sign "
          "bit, so a negative number stays negative. The flags do not change.",
          ""},
    Entry{"explain.x86.lea",
          "Works out the address {2} and puts that address itself into {1}, without reading the "
          "memory there. The flags do not change.",
          ""},
    Entry{"explain.x86.xchg", "Swaps the values of {1} and {2}. The flags do not change.", ""},
    Entry{"explain.x86.add",
          "Adds {2} to {1} and keeps the sum in {1}. It sets CF, OF, ZF, SF, AF and PF from the "
          "result.",
          ""},
    Entry{"explain.x86.adc",
          "Adds {2} and the carry flag CF to {1}, and keeps the sum in {1}. Programs use it to add "
          "numbers wider than one register.",
          ""},
    Entry{"explain.x86.sub",
          "Subtracts {2} from {1} and keeps the difference in {1}. It sets CF, OF, ZF, SF, AF and "
          "PF from the result.",
          ""},
    Entry{"explain.x86.sbb",
          "Subtracts {2} and the carry flag CF from {1}, and keeps the difference in {1}. Programs "
          "use it to subtract numbers wider than one register.",
          ""},
    Entry{"explain.x86.cmp",
          "Compares {1} with {2}: it subtracts {2} from {1} only to set the flags, and {1} keeps "
          "its value. A conditional jump usually follows.",
          ""},
    Entry{"explain.x86.inc",
          "Adds 1 to {1}. It sets OF, ZF, SF, AF and PF, but leaves CF as it was.", ""},
    Entry{"explain.x86.dec",
          "Subtracts 1 from {1}. It sets OF, ZF, SF, AF and PF, but leaves CF as it was.", ""},
    Entry{"explain.x86.neg",
          "Changes the sign of {1} (two's complement: 0 minus {1}). CF becomes 1 unless {1} was 0.",
          ""},
    Entry{"explain.x86.and",
          "Bitwise AND: each bit of {1} stays 1 only where {2} also has a 1. CF and OF become 0.",
          ""},
    Entry{"explain.x86.or",
          "Bitwise OR: each bit of {1} becomes 1 where {1} or {2} has a 1. CF and OF become 0.",
          ""},
    Entry{"explain.x86.xor",
          "Bitwise XOR: each bit of {1} flips where {2} has a 1. XOR of a register with itself "
          "makes it 0. CF and OF become 0.",
          ""},
    Entry{"explain.x86.not",
          "Flips every bit of {1}: each 0 becomes 1 and each 1 becomes 0. The flags do not change.",
          ""},
    Entry{"explain.x86.test",
          "ANDs {1} with {2} only to set the flags; {1} keeps its value. CF and OF become 0.", ""},
    Entry{"explain.x86.shl",
          "Shifts the bits of {1} left by {2} places and fills the right with zeros. Each place "
          "doubles an unsigned number. CF gets the last bit shifted out.",
          ""},
    Entry{"explain.x86.sal",
          "Shifts the bits of {1} left by {2} places and fills the right with zeros. Each place "
          "doubles an unsigned number. CF gets the last bit shifted out.",
          ""},
    Entry{"explain.x86.shr",
          "Shifts the bits of {1} right by {2} places and fills the left with zeros. Each place "
          "halves an unsigned number. CF gets the last bit shifted out.",
          ""},
    Entry{"explain.x86.sar",
          "Shifts the bits of {1} right by {2} places and copies the sign bit into the left, so a "
          "signed number is halved and keeps its sign. CF gets the last bit shifted out.",
          ""},
    Entry{"explain.x86.rol",
          "Rotates the bits of {1} left by {2} places: bits that leave on the left come back on "
          "the right. CF gets a copy of the last bit moved.",
          ""},
    Entry{"explain.x86.ror",
          "Rotates the bits of {1} right by {2} places: bits that leave on the right come back on "
          "the left. CF gets a copy of the last bit moved.",
          ""},
    Entry{"explain.x86.rcl",
          "Rotates the bits of {1} and CF together left by {2} places, as if CF were one more bit.",
          ""},
    Entry{
        "explain.x86.rcr",
        "Rotates the bits of {1} and CF together right by {2} places, as if CF were one more bit.",
        ""},
    Entry{"explain.x86.push",
          "Puts {1} on the stack: the stack pointer goes down, then {1} is written at the new top "
          "of the stack.",
          ""},
    Entry{"explain.x86.pop",
          "Takes the value at the top of the stack into {1}, then the stack pointer goes up.", ""},
    Entry{"explain.x86.pushf", "Puts the flags register on the stack.", ""},
    Entry{"explain.x86.pushfd", "Puts the flags register on the stack.", ""},
    Entry{"explain.x86.pushfq", "Puts the flags register on the stack.", ""},
    Entry{"explain.x86.popf",
          "Takes the flags register from the top of the stack, so any flag can change.", ""},
    Entry{"explain.x86.popfd",
          "Takes the flags register from the top of the stack, so any flag can change.", ""},
    Entry{"explain.x86.popfq",
          "Takes the flags register from the top of the stack, so any flag can change.", ""},
    Entry{"explain.x86.call",
          "Calls the routine at {1}: it puts the address of the next instruction (the return "
          "address) on the stack, then jumps to {1}.",
          ""},
    Entry{"explain.x86.ret",
          "Returns from a routine: it takes the return address from the top of the stack and goes "
          "on from there.",
          ""},
    Entry{"explain.x86.ret.1",
          "Returns from a routine: it takes the return address from the stack, then removes {1} "
          "more bytes of arguments from the stack.",
          ""},
    Entry{"explain.x86.jmp",
          "Jumps to {1}: the next instruction comes from there. The flags do not change.", ""},
    Entry{"explain.x86.jcc",
          "Jumps to {1} if {2}. Otherwise it goes on with the next instruction. The flags do not "
          "change.",
          ""},
    Entry{"explain.x86.cond.je", "ZF is 1 (equal, or the result was 0)", ""},
    Entry{"explain.x86.cond.jne", "ZF is 0 (not equal)", ""},
    Entry{"explain.x86.cond.jb", "CF is 1 (unsigned: below)", ""},
    Entry{"explain.x86.cond.jae", "CF is 0 (unsigned: above or equal)", ""},
    Entry{"explain.x86.cond.ja", "CF and ZF are both 0 (unsigned: above)", ""},
    Entry{"explain.x86.cond.jbe", "CF or ZF is 1 (unsigned: below or equal)", ""},
    Entry{"explain.x86.cond.jl", "SF and OF differ (signed: less)", ""},
    Entry{"explain.x86.cond.jge", "SF and OF are equal (signed: greater or equal)", ""},
    Entry{"explain.x86.cond.jg", "ZF is 0 and SF equals OF (signed: greater)", ""},
    Entry{"explain.x86.cond.jle", "ZF is 1 or SF differs from OF (signed: less or equal)", ""},
    Entry{"explain.x86.cond.js", "SF is 1 (negative)", ""},
    Entry{"explain.x86.cond.jns", "SF is 0 (not negative)", ""},
    Entry{"explain.x86.cond.jo", "OF is 1 (signed overflow)", ""},
    Entry{"explain.x86.cond.jno", "OF is 0 (no signed overflow)", ""},
    Entry{"explain.x86.cond.jp", "PF is 1 (even parity)", ""},
    Entry{"explain.x86.cond.jnp", "PF is 0 (odd parity)", ""},
    Entry{"explain.x86.cond.jcxz", "CX is 0", ""},
    Entry{"explain.x86.cond.jecxz", "ECX is 0", ""},
    Entry{"explain.x86.cond.jrcxz", "RCX is 0", ""},
    Entry{"explain.x86.loop",
          "Subtracts 1 from {2} and jumps to {1} if {2} is not 0 yet. The flags do not change.",
          ""},
    Entry{"explain.x86.loope",
          "Subtracts 1 from {2} and jumps to {1} if {2} is not 0 and ZF is 1. The flags do not "
          "change.",
          ""},
    Entry{"explain.x86.loopne",
          "Subtracts 1 from {2} and jumps to {1} if {2} is not 0 and ZF is 0. The flags do not "
          "change.",
          ""},
    Entry{"explain.x86.rep", "REP repeats it {1} times, counting {1} down to 0.", ""},
    Entry{"explain.x86.repe", "REPE repeats it while the values are equal, at most {1} times.", ""},
    Entry{"explain.x86.repne", "REPNE repeats it while the values differ, at most {1} times.", ""},
    Entry{"explain.x86.lock",
          "LOCK makes the memory change in one go, so that no other CPU core can step in.", ""},
    Entry{"explain.x86.movs",
          "Copies one {1} from the address in {2} to the address in {3}, then moves {2} and {3} on "
          "by one {1} (forward when DF is 0).",
          ""},
    Entry{"explain.x86.stos",
          "Writes {4} to the address in {3}, then moves {3} on by one {1} (forward when DF is 0).",
          ""},
    Entry{"explain.x86.lods",
          "Reads one {1} from the address in {2} into {4}, then moves {2} on by one {1} (forward "
          "when DF is 0).",
          ""},
    Entry{"explain.x86.cmps",
          "Compares the {1} at the address in {2} with the {1} at the address in {3}, sets the "
          "flags, then moves {2} and {3} on.",
          ""},
    Entry{"explain.x86.scas",
          "Compares {4} with the {1} at the address in {3}, sets the flags, then moves {3} on.",
          ""},
    Entry{"explain.x86.int",
          "Calls interrupt {1}, a service routine of DOS or the BIOS. In DOS, INT 21h does the "
          "service that AH chooses, and INT 20h ends the program.",
          ""},
    Entry{"explain.x86.int3", "Stops at a breakpoint (interrupt 3).", ""},
    Entry{"explain.x86.syscall", "Asks the operating system for a service; RAX chooses which one.",
          ""},
    Entry{"explain.x86.nop", "Does nothing and goes on with the next instruction.", ""},
    Entry{"explain.x86.hlt", "Stops the CPU until an interrupt arrives.", ""},
    Entry{"explain.x86.mul",
          "Unsigned multiply: multiplies the accumulator (AL, AX, EAX or RAX, the same size as "
          "{1}) by {1}. The result is twice as wide and goes into AX, DX:AX, EDX:EAX or RDX:RAX.",
          ""},
    Entry{"explain.x86.imul.1",
          "Signed multiply: multiplies the accumulator (AL, AX, EAX or RAX, the same size as {1}) "
          "by {1}, treating both as signed. The result goes into AX, DX:AX, EDX:EAX or RDX:RAX.",
          ""},
    Entry{"explain.x86.imul.2", "Signed multiply: {1} becomes {1} times {2}.", ""},
    Entry{"explain.x86.imul.3", "Signed multiply: {1} becomes {2} times {3}.", ""},
    Entry{"explain.x86.div",
          "Unsigned divide: divides AX, DX:AX, EDX:EAX or RDX:RAX (twice the size of {1}) by {1}. "
          "The quotient goes into AL, AX, EAX or RAX and the remainder into AH, DX, EDX or RDX. "
          "Dividing by 0 stops the program.",
          ""},
    Entry{"explain.x86.idiv",
          "Signed divide: like DIV, but both numbers are treated as signed. Dividing by 0 stops "
          "the program.",
          ""},
    Entry{"explain.x86.cbw",
          "Copies the sign bit of AL into all of AH, so AX holds the same signed number as AL.",
          ""},
    Entry{"explain.x86.cwd",
          "Copies the sign bit of AX into all of DX, so DX:AX holds the same signed number as AX.",
          ""},
    Entry{"explain.x86.cwde",
          "Copies the sign bit of AX into the high half of EAX, so EAX holds the same signed "
          "number as AX.",
          ""},
    Entry{"explain.x86.cdq",
          "Copies the sign bit of EAX into all of EDX, so EDX:EAX holds the same signed number as "
          "EAX.",
          ""},
    Entry{"explain.x86.cdqe",
          "Copies the sign bit of EAX into the high half of RAX, so RAX holds the same signed "
          "number as EAX.",
          ""},
    Entry{"explain.x86.cqo",
          "Copies the sign bit of RAX into all of RDX, so RDX:RAX holds the same signed number as "
          "RAX.",
          ""},
    Entry{"explain.x86.clc", "Sets CF to 0.", ""},
    Entry{"explain.x86.stc", "Sets CF to 1.", ""},
    Entry{"explain.x86.cmc", "Flips CF: 0 becomes 1 and 1 becomes 0.", ""},
    Entry{"explain.x86.cld", "Sets DF to 0, so string instructions move forward through memory.",
          ""},
    Entry{"explain.x86.std", "Sets DF to 1, so string instructions move backward through memory.",
          ""},
    Entry{"explain.x86.cli", "Sets IF to 0, so the CPU ignores hardware interrupts.", ""},
    Entry{"explain.x86.sti", "Sets IF to 1, so the CPU accepts hardware interrupts again.", ""},
    Entry{"explain.arm.mov", "Copies {2} into {1}.", ""},
    Entry{"explain.arm.movz", "Puts {2} into {1} and sets every other bit to 0.", ""},
    Entry{"explain.arm.movk", "Writes {2} into one 16-bit part of {1} and keeps the other bits.",
          ""},
    Entry{"explain.arm.movn", "Puts {2} with every bit flipped into {1}.", ""},
    Entry{"explain.arm.movw",
          "Puts {2} into the low 16 bits of {1} and sets the high 16 bits to 0.", ""},
    Entry{"explain.arm.movt", "Puts {2} into the high 16 bits of {1} and keeps the low 16 bits.",
          ""},
    Entry{"explain.arm.mvn", "Copies {2} into {1} with every bit flipped.", ""},
    Entry{"explain.arm.add", "Adds {2} and {3} and puts the sum in {1}.", ""},
    Entry{"explain.arm.add.2", "Adds {2} to {1}.", ""},
    Entry{"explain.arm.adc", "Adds {2}, {3} and the carry flag C, and puts the sum in {1}.", ""},
    Entry{"explain.arm.sub", "Subtracts {3} from {2} and puts the difference in {1}.", ""},
    Entry{"explain.arm.sub.2", "Subtracts {2} from {1}.", ""},
    Entry{"explain.arm.sbc",
          "Subtracts {3} from {2}, takes away 1 more if C is 0 (a borrow), and puts the result in "
          "{1}.",
          ""},
    Entry{"explain.arm.rsb",
          "Subtracts {2} from {3} (reverse subtract) and puts the difference in {1}.", ""},
    Entry{"explain.arm.neg",
          "Puts 0 minus {2} into {1}, which changes the sign of a signed number.", ""},
    Entry{"explain.arm.cmp",
          "Compares {1} with {2}: it subtracts {2} from {1} only to set the N, Z, C and V flags. A "
          "conditional instruction usually follows.",
          ""},
    Entry{
        "explain.arm.cmn",
        "Compares {1} with the negative of {2}: it adds them only to set the N, Z, C and V flags.",
        ""},
    Entry{"explain.arm.tst", "ANDs {1} with {2} only to set the N and Z flags.", ""},
    Entry{"explain.arm.teq",
          "XORs {1} with {2} only to set the N and Z flags; Z becomes 1 when they are equal.", ""},
    Entry{"explain.arm.and",
          "Bitwise AND of {2} and {3} goes into {1}: a bit is 1 only where both have a 1.", ""},
    Entry{"explain.arm.and.2",
          "Bitwise AND of {1} and {2} goes into {1}: a bit is 1 only where both have a 1.", ""},
    Entry{"explain.arm.orr",
          "Bitwise OR of {2} and {3} goes into {1}: a bit is 1 where either has a 1.", ""},
    Entry{"explain.arm.orr.2",
          "Bitwise OR of {1} and {2} goes into {1}: a bit is 1 where either has a 1.", ""},
    Entry{"explain.arm.eor",
          "Bitwise XOR of {2} and {3} goes into {1}: a bit is 1 where they differ.", ""},
    Entry{"explain.arm.eor.2",
          "Bitwise XOR of {1} and {2} goes into {1}: a bit is 1 where they differ.", ""},
    Entry{"explain.arm.bic", "Clears bits: {1} gets {2} with every bit that is 1 in {3} set to 0.",
          ""},
    Entry{"explain.arm.bic.2", "Clears bits: every bit of {1} that is 1 in {2} becomes 0.", ""},
    Entry{"explain.arm.lsl",
          "Shifts the bits of {2} left by {3} places, fills the right with zeros. Each place "
          "doubles an unsigned number, and puts the result in {1}.",
          ""},
    Entry{"explain.arm.lsl.2",
          "Shifts the bits of {1} left by {2} places and fills the right with zeros. Each place "
          "doubles an unsigned number.",
          ""},
    Entry{"explain.arm.lsr",
          "Shifts the bits of {2} right by {3} places, fills the left with zeros. Each place "
          "halves an unsigned number, and puts the result in {1}.",
          ""},
    Entry{"explain.arm.lsr.2",
          "Shifts the bits of {1} right by {2} places and fills the left with zeros. Each place "
          "halves an unsigned number.",
          ""},
    Entry{"explain.arm.asr",
          "Shifts the bits of {2} right by {3} places, fills the left with copies of the sign bit, "
          "so a signed number is halved and keeps its sign, and puts the result in {1}.",
          ""},
    Entry{"explain.arm.asr.2",
          "Shifts the bits of {1} right by {2} places and fills the left with copies of the sign "
          "bit, so a signed number is halved and keeps its sign.",
          ""},
    Entry{"explain.arm.ror",
          "Rotates the bits of {2} right by {3} places (bits that leave on the right come back on "
          "the left) and puts the result in {1}.",
          ""},
    Entry{"explain.arm.ror.2",
          "Rotates the bits of {1} right by {2} places: bits that leave on the right come back on "
          "the left.",
          ""},
    Entry{"explain.arm.mul", "Multiplies {2} by {3} and puts the product in {1}.", ""},
    Entry{"explain.arm.mul.2", "Multiplies {1} by {2}.", ""},
    Entry{"explain.arm.madd", "Multiplies {2} by {3}, adds {4}, and puts the result in {1}.", ""},
    Entry{"explain.arm.msub",
          "Multiplies {2} by {3}, subtracts the product from {4}, and puts the result in {1}.", ""},
    Entry{"explain.arm.udiv",
          "Unsigned divide: puts {2} divided by {3} into {1} and drops any remainder.", ""},
    Entry{"explain.arm.sdiv",
          "Signed divide: puts {2} divided by {3} into {1} and drops any remainder.", ""},
    Entry{"explain.arm.ldr", "Loads {1} from memory at {2}.", ""},
    Entry{"explain.arm.ldur", "Loads {1} from memory at {2}.", ""},
    Entry{"explain.arm.ldrb",
          "Loads one byte from memory at {2} into {1} and sets the other bits to 0.", ""},
    Entry{"explain.arm.ldrh",
          "Loads two bytes (a halfword) from memory at {2} into {1} and sets the other bits to 0.",
          ""},
    Entry{"explain.arm.ldrsb",
          "Loads one byte from memory at {2} into {1} and copies its sign bit into the other bits.",
          ""},
    Entry{"explain.arm.ldrsh",
          "Loads two bytes from memory at {2} into {1} and copies their sign bit into the other "
          "bits.",
          ""},
    Entry{"explain.arm.ldrsw",
          "Loads four bytes from memory at {2} into {1} and copies their sign bit into the other "
          "bits.",
          ""},
    Entry{"explain.arm.str", "Stores {1} into memory at {2}.", ""},
    Entry{"explain.arm.stur", "Stores {1} into memory at {2}.", ""},
    Entry{"explain.arm.strb", "Stores the lowest byte of {1} into memory at {2}.", ""},
    Entry{"explain.arm.strh", "Stores the lowest two bytes of {1} into memory at {2}.", ""},
    Entry{"explain.arm.ldp",
          "Loads two registers, {1} and {2}, from memory at {3}, one after the other.", ""},
    Entry{"explain.arm.stp", "Stores {1} and {2} into memory at {3}, one after the other.", ""},
    Entry{"explain.arm.ldrd",
          "Loads two registers, {1} and {2}, from memory at {3}, one after the other.", ""},
    Entry{"explain.arm.strd", "Stores {1} and {2} into memory at {3}, one after the other.", ""},
    Entry{"explain.arm.push",
          "Puts the registers {1} on the stack: SP goes down by 4 bytes for each register.", ""},
    Entry{"explain.arm.pop",
          "Takes the registers {1} from the stack: SP goes up by 4 bytes for each. Taking PC from "
          "the stack returns from a routine.",
          ""},
    Entry{"explain.arm.ldm", "Loads the registers {2} from memory, starting at the address in {1}.",
          ""},
    Entry{"explain.arm.stm",
          "Stores the registers {2} into memory, starting at the address in {1}.", ""},
    Entry{"explain.arm.b", "Jumps to {1}. The flags do not change.", ""},
    Entry{"explain.arm.bcond",
          "Jumps to {1} if {2}. Otherwise it goes on with the next instruction.", ""},
    Entry{"explain.arm.bl",
          "Calls the routine at {1}: it puts the return address in LR (X30 on ARM64), then jumps "
          "to {1}.",
          ""},
    Entry{"explain.arm.blx",
          "Calls the routine at {1}: it puts the return address in LR, then jumps. It can switch "
          "between ARM and Thumb code.",
          ""},
    Entry{"explain.arm.bx",
          "Jumps to the address in {1}; BX LR returns from a routine. The lowest bit of the "
          "address chooses Thumb (1) or ARM (0) code.",
          ""},
    Entry{"explain.arm.br", "Jumps to the address in {1}.", ""},
    Entry{"explain.arm.blr",
          "Calls the routine at the address in {1}: it puts the return address in X30, then jumps.",
          ""},
    Entry{"explain.arm.ret", "Returns from a routine: it jumps to the return address in X30 (LR).",
          ""},
    Entry{"explain.arm.ret.1", "Returns from a routine: it jumps to the return address in {1}.",
          ""},
    Entry{"explain.arm.cbz", "Jumps to {2} if {1} is 0. The flags do not change.", ""},
    Entry{"explain.arm.cbnz", "Jumps to {2} if {1} is not 0. The flags do not change.", ""},
    Entry{"explain.arm.tbz", "Jumps to {3} if bit {2} of {1} is 0. The flags do not change.", ""},
    Entry{"explain.arm.tbnz", "Jumps to {3} if bit {2} of {1} is 1. The flags do not change.", ""},
    Entry{"explain.arm.adr", "Puts the address {2} into {1}.", ""},
    Entry{"explain.arm.adrp", "Puts the address of the 4 KB page that holds {2} into {1}.", ""},
    Entry{"explain.arm.svc",
          "Asks the operating system for a service (a system call). On Linux, X8 (ARM64) or R7 "
          "(ARM32) chooses which one.",
          ""},
    Entry{"explain.arm.nop", "Does nothing and goes on with the next instruction.", ""},
    Entry{"explain.arm.cset", "Puts 1 into {1} if {2}, otherwise 0.", ""},
    Entry{"explain.arm.csel", "Puts {2} into {1} if {4}, otherwise {3}.", ""},
    Entry{"explain.arm.sxtb",
          "Copies the lowest byte of {2} into {1} and copies its sign bit into the other bits.",
          ""},
    Entry{"explain.arm.sxth",
          "Copies the lowest two bytes of {2} into {1} and copies their sign bit into the other "
          "bits.",
          ""},
    Entry{"explain.arm.sxtw",
          "Copies the lowest four bytes of {2} into {1} and copies their sign bit into the other "
          "bits.",
          ""},
    Entry{"explain.arm.uxtb",
          "Copies the lowest byte of {2} into {1} and sets the other bits to 0.", ""},
    Entry{"explain.arm.uxth",
          "Copies the lowest two bytes of {2} into {1} and sets the other bits to 0.", ""},
    Entry{"explain.arm.it",
          "Starts an IT block in Thumb code: the next one to four instructions run only if {1}.",
          ""},
    Entry{"explain.arm.onlyIf", "It runs only if {1}; otherwise it is skipped.", ""},
    Entry{
        "explain.arm.setsFlags",
        "The S at the end of its name means it also sets the N, Z, C and V flags from the result.",
        ""},
    Entry{"explain.arm.cond.eq", "Z is 1 (equal)", ""},
    Entry{"explain.arm.cond.ne", "Z is 0 (not equal)", ""},
    Entry{"explain.arm.cond.cs", "C is 1 (unsigned: higher or same)", ""},
    Entry{"explain.arm.cond.hs", "C is 1 (unsigned: higher or same)", ""},
    Entry{"explain.arm.cond.cc", "C is 0 (unsigned: lower)", ""},
    Entry{"explain.arm.cond.lo", "C is 0 (unsigned: lower)", ""},
    Entry{"explain.arm.cond.mi", "N is 1 (negative)", ""},
    Entry{"explain.arm.cond.pl", "N is 0 (not negative)", ""},
    Entry{"explain.arm.cond.vs", "V is 1 (signed overflow)", ""},
    Entry{"explain.arm.cond.vc", "V is 0 (no signed overflow)", ""},
    Entry{"explain.arm.cond.hi", "C is 1 and Z is 0 (unsigned: higher)", ""},
    Entry{"explain.arm.cond.ls", "C is 0 or Z is 1 (unsigned: lower or same)", ""},
    Entry{"explain.arm.cond.ge", "N equals V (signed: greater or equal)", ""},
    Entry{"explain.arm.cond.lt", "N differs from V (signed: less)", ""},
    Entry{"explain.arm.cond.gt", "Z is 0 and N equals V (signed: greater)", ""},
    Entry{"explain.arm.cond.le", "Z is 1 or N differs from V (signed: less or equal)", ""},
    Entry{"explain.arm.cond.al", "always", ""},
};

} // namespace

std::string_view text(std::string_view key, Language language) {
    for (const auto& entry : kTable) {
        if (entry.key == key) {
            if (language == Language::Indonesian && !entry.indonesian.empty()) {
                return entry.indonesian;
            }
            return entry.english;
        }
    }
    return key;
}

std::string fill(std::string_view pattern, std::initializer_list<std::string_view> values) {
    std::string out;
    out.reserve(pattern.size());
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        const auto close = pattern.find('}', i);
        if (pattern[i] == '{' && close != std::string_view::npos && close > i + 1) {
            const auto digits = pattern.substr(i + 1, close - i - 1);
            std::size_t n = 0;
            bool number = digits.size() <= 3;
            for (const char c : digits) {
                number = number && c >= '0' && c <= '9';
                n = n * 10 + static_cast<std::size_t>(c - '0');
            }
            if (number && n >= 1 && n <= values.size()) {
                out += *(values.begin() + (n - 1));
                i = close;
                continue;
            }
        }
        out += pattern[i];
    }
    return out;
}

std::vector<std::string_view> textKeys() {
    std::vector<std::string_view> keys;
    keys.reserve(kTable.size());
    for (const auto& entry : kTable) {
        keys.push_back(entry.key);
    }
    return keys;
}

} // namespace cpulab::viewmodel
