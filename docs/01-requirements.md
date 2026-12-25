# CPU Lab: Requirements (Phase 1)

Version 1.1, 13 December 2026. Status: draft for the lecturer's review.
Change in 1.1: added the "Inside the CPU" microarchitecture simulator (F-UA1 to F-UA13, checks 10 to 13).

CPU Lab is a native Windows app for teaching Sistem Mikroprosesor. It keeps everything that made
MS-DOS DEBUG.COM useful in class and brings it up to date for modern x86 (CISC) and ARM (RISC)
processors, inside a modern dashboard-style interface.

## 1. Who uses it

| User | What they need |
|---|---|
| Lecturer | Demonstrate registers, flags, instruction encoding and file structure live on a projector. Prepare lab exercises. |
| Student | Practise at home or in the lab on any Windows PC, safely, without breaking anything. |
| Self-learner | Explore how a CPU works without installing old DOS tools. |

## 2. Priority labels

- **Must**: version 1 is not finished without it.
- **Should**: planned for version 1, dropped only if time runs out.
- **Could**: nice to have, later version.
- **Won't (v1)**: left out on purpose, with the reason given.

## 3. Key idea: the sandbox CPU

DEBUG.COM ran code on the real processor in real mode. Modern Windows does not allow that, and it
would only ever show x86. CPU Lab instead uses a **sandbox CPU**: a simulated processor inside the
app. Students load or type code, then step through it and watch every register, flag and memory
byte change. Nothing they do can harm the PC.

Sandbox CPU modes:

| ID | Mode | Teaching use | Priority |
|---|---|---|---|
| M1 | x86 16-bit real mode, segment:offset addressing (like DOS) | Classic 8086 lessons, same feel as DEBUG | Must |
| M2 | x86 32-bit (flat memory) | 80386 and later | Must |
| M3 | x86-64 (64-bit) | Modern PCs | Must |
| M4 | ARM64 (A64) | Modern RISC: phones, Apple M-series, Windows on ARM | Must |
| M5 | ARM32 (A32 and Thumb) | Classic RISC, microcontrollers | Must |
| M6 | Minimal DOS services in x86 16-bit mode (INT 21h: print character and string, read key, exit) so simple .COM programs run | Running classic DEBUG lab programs unchanged | Should |

The app also reads facts about the **real CPU** in the PC (see F-CPU below), read-only.

## 4. DEBUG.COM commands and what replaces them

Every DEBUG command stays available in a **command console** with the same short syntax, so old
lab sheets still work. Each one also has a modern panel in the dashboard.

| DEBUG | What it did | CPU Lab replacement | Priority |
|---|---|---|---|
| A | Assemble 8086 instructions into memory | Assembler for every sandbox mode (x86 16/32/64, ARM32, ARM64), with the bytes of each instruction shown as it is typed | Must |
| U | Unassemble (disassemble) memory | Code view for every mode, plus an **instruction anatomy** panel (see F-ANAT) | Must |
| R | Show or change registers and flags | Register panel with every register of the chosen CPU; click to edit; changed values light up after each step | Must |
| T | Trace one instruction | Step Into (F11) | Must |
| P | Proceed over a call or loop | Step Over (F10), plus Step Out | Must |
| G | Go, with breakpoints | Run (F5), Run to cursor, breakpoints with a list panel | Must |
| D | Dump memory as hex and ASCII | Memory panel: hex, ASCII, and a data interpreter (byte, word, dword, qword, signed, unsigned, float) | Must |
| E | Enter bytes into memory | Edit directly in the memory panel, or type bytes or a string in the console | Must |
| F | Fill memory with a pattern | Fill command and menu action | Must |
| M | Move (copy) memory | Copy command and menu action | Must |
| C | Compare two memory ranges | Compare command, with differences highlighted | Must |
| S | Search memory for bytes or text | Search for bytes, ASCII text, UTF-16 text, with wildcards; results listed and highlighted | Must |
| H | Hex add and subtract | Number tool: hex, decimal, binary, two's complement, add, subtract, and bit view | Must |
| N, L | Name a file, then load it | Open a file into the sandbox memory or into the file inspector | Must |
| W | Write memory to a file | Save a memory range to a file, always with a confirmation | Must |
| L, W (disk sectors) | Read or write raw disk sectors | Load and save **disk image files** (for example a floppy .img) instead of real disks | Should |
| I, O | Read or write a hardware I/O port | Simulated ports with small virtual devices (LEDs, switches, a 7-segment display) so IN and OUT can be taught safely | Should |
| XA, XD, XM, XS | Expanded memory (EMS) | Replaced by a memory map panel (segments in 16-bit mode, pages in 32/64-bit mode) | Could |
| Q | Quit | Close, with "save session?" | Must |
| ? | Help | Help panel and console help, with examples for each command | Must |

DEBUG's classic register line (AX BX CX DX SP BP SI DI DS ES SS CS IP and flags as NV UP EI PL NZ NA PO NC)
is offered as an optional **classic view**, so lecture slides that use it still match.

## 5. New features beyond DEBUG.COM

### Registers and flags

| ID | Feature | Priority |
|---|---|---|
| F-REG1 | x86-64 registers: RAX to R15, with their 32, 16 and 8-bit parts (EAX, AX, AH, AL), segment registers, RIP, RFLAGS | Must |
| F-REG2 | ARM64 registers: X0 to X30 (and W views), SP, PC, NZCV flags | Must |
| F-REG3 | ARM32 registers: R0 to R15, CPSR with N, Z, C, V, T bits | Must |
| F-REG4 | Every flag shown by name with a one-line explanation (for example ZF: "the last result was zero") | Must |
| F-REG5 | SSE and AVX vector registers (XMM, YMM) for x86, NEON (V0 to V31) for ARM | Should |
| F-REG6 | x87 floating-point stack | Could |

### Understanding instructions

| ID | Feature | Priority |
|---|---|---|
| F-ANAT | **Instruction anatomy**: for x86, splits an instruction into prefixes, opcode, ModRM, SIB, displacement and immediate; for ARM, shows the 32 bits with each field labelled | Must |
| F-CMP | CISC vs RISC side by side: the same small program in x86 and ARM, showing variable-length vs fixed-length instructions and instruction counts | Should |
| F-HIST | Step back: undo the last steps to see what changed (state history) | Should |
| F-STACK | Stack panel: shows pushes and pops and the stack pointer moving | Must |
| F-EXPL | Short plain-language explanation of the current instruction (what it does to registers and flags). Since 1.1: an **Explain** tab on the Debugger page says in plain words what the next instruction does, works out any memory address it uses step by step (registers, offset, and in 16-bit mode the segment) with the bytes held there, and after a single Step says why each flag changed, with the numbers (for example why carry or overflow was set); it covers x86 and ARM | Should |

### File inspection

| ID | Feature | Priority |
|---|---|---|
| F-FILE1 | Hex view of any file, including large files (at least 1 GB) without loading it all at once | Must |
| F-FILE2 | File start and end: shows offset 0, the last byte, the file size, and any extra data after the real end of a program file (overlay) | Must |
| F-FILE3 | Header recognition: MZ (DOS), PE (Windows .exe and .dll: DOS header, PE header, sections, imports, exports), with each field explained | Must |
| F-FILE4 | Magic-number detection for common formats (ELF, PNG, JPEG, ZIP, PDF and others) | Should |
| F-FILE5 | Strings: list readable ASCII and UTF-16 text with their offsets, with a minimum length setting | Must |
| F-FILE6 | ELF header details (Linux programs, ARM firmware) | Should |
| F-FILE7 | Compare two files byte by byte | Should |
| F-FILE8 | Entropy graph (finds packed or encrypted parts, useful for malware lessons) | Could |
| F-FILE9 | Disassemble the code section of a PE or ELF file | Should |

### Real CPU information

| ID | Feature | Priority |
|---|---|---|
| F-CPU1 | Show the real processor: vendor, model, family, number of cores, cache sizes | Must |
| F-CPU2 | Show supported features (for example SSE4.2, AVX2, AVX-512 on x86; NEON, crypto on ARM) with short explanations | Must |
| F-CPU3 | Raw CPUID explorer on x86 PCs (leaf and sub-leaf values) | Should |

### Classroom features

| ID | Feature | Priority |
|---|---|---|
| F-CLS1 | Presentation mode: larger text and high contrast for the projector. Since 1.1: one switch (menu item, Settings, or Ctrl+Shift+P) enlarges every page to 125, 150, 175 or 200 percent and strengthens text and border colours | Must |
| F-CLS2 | Save and open a session (code, memory, registers, breakpoints) as one file to share with students. Since 1.1: **Save session** in the Debugger's **...** menu writes a `.cpulab` text file with the CPU, source, machine code, registers, breakpoints and changed memory; **Open** reads it back on any PC and refuses a damaged file without changing anything | Must |
| F-CLS3 | Export what is on screen (registers, memory, disassembly) as text for lab reports. Since 1.1: **Export as text** in the Debugger's **...** menu writes the registers, flags, code around the next instruction, the memory rows on screen, the stack and the program's output to a `.txt` file | Must |
| F-CLS4 | User interface in English and Bahasa Indonesia | Should |
| F-CLS5 | Built-in sample programs (hello world, loops, string copy, stack and calls) for each CPU | Should |
| F-CLS6 | Guided lab mode: step-by-step exercises with checks | Could |
| F-CLS7 | Predict, then step: type the expected register or flag value and have it checked. Since 1.1: a **Predict, then step** tab on the Debugger page takes a register (hex, as in DEBUG) or a flag (1/0, set/clear or DEBUG words such as ZR), refuses a mistyped guess without running anything, steps once, says whether the guess matched, and keeps a score that starts again for each new program | Should |

### Input, output and interrupts (added 19 December 2026, see 09-roadmap.md)

| ID | Feature | Priority |
|---|---|---|
| F-IO1 | Virtual devices on simulated ports: LEDs, switches and a 7-segment display, used with IN and OUT | Should |
| F-IO2 | Interrupts: a vector table, student handlers, timer and keyboard interrupts, polling compared with interrupts | Should |

### Inside the CPU: microarchitecture simulator (added 13 December 2026)

A fourth workspace, **Inside the CPU**, animates what happens inside a processor while the
student's program runs. The program runs in the sandbox CPU as usual. Each instruction it runs
(with the registers and memory addresses it uses) feeds a teaching model of a processor core.

This is a **teaching model**, not the exact timing of a real Intel, AMD or ARM chip. Real chips
keep those details secret and change them with every generation. The model shows the ideas
correctly, and every setting can be changed so students can experiment.

| ID | Feature | Priority |
|---|---|---|
| F-UA1 | **Animated pipeline**: the classic 5 stages (Fetch, Decode, Execute, Memory, Write-back), cycle by cycle, with a pipeline diagram (instructions down, clock cycles across) and a CPI counter (cycles per instruction) | Must |
| F-UA2 | **Hazards**: data hazards shown as stall bubbles; a switch to turn forwarding on and off; branch hazards shown as flushed stages | Must |
| F-UA3 | **Out-of-order execution**: instruction queue, register renaming, reservation stations and a reorder buffer, so students see instructions finish out of order but commit in program order | Must |
| F-UA4 | Out-of-order settings: how many instructions issue per cycle (1 to 4), reorder buffer size, number of execution units. Since 1.2: **More settings and presets** on the Out-of-order tab picks 1 to 4 per cycle, a reorder buffer of 4, 8, 16 or 32, and 1 or 2 execution units of each kind (ALU, multiply, memory) or as many as needed; an instruction that finds no free unit waits and says so | Must |
| F-UA5 | **Branch prediction**: choose a predictor (always taken, always not taken, 1-bit, 2-bit counter); see the prediction table change, the hit rate, and the pipeline flush on a wrong guess | Must |
| F-UA6 | Advanced predictors: gshare (uses recent branch history) and a branch target buffer. Since 1.2: the Branch prediction tab adds always taken and gshare, and a 16-entry branch target buffer (or none); a right "taken" guess whose target is not known costs 1 cycle | Should |
| F-UA7 | **Cache behaviour**: L1 instruction and data caches, with optional L2; each memory access shows how the address splits into tag, index and offset, then a hit or a miss, and which line is replaced | Must |
| F-UA8 | Cache settings: size, line size, associativity (direct-mapped to fully associative), replacement rule (LRU, FIFO, random), write-back or write-through; hit-rate and miss counters. Since 1.2: the Cache tab picks 32 to 256 bytes, lines of 8 to 32 bytes, direct-mapped to fully associative, LRU, FIFO or random, and write-back or write-through; memory accesses may be writes (`w1000`), and changed lines and lines written back are shown | Must |
| F-UA9 | Playback controls: play, pause, step one clock cycle, step back one cycle, speed slider | Must |
| F-UA10 | Micro-operations: x86 instructions split into simpler internal steps (micro-ops) before they enter the core, showing why modern CISC chips work like RISC inside | Should |
| F-UA11 | Compare runs: the same program run twice with different settings (for example forwarding off and on, or in-order and out-of-order), with total cycles side by side in a chart. Since 1.2: a **Compare runs** tab shows run A (kept settings) against run B (the settings now) as bars for pipeline cycles, out-of-order cycles, cycles lost to branches and cache hits, with a sentence on which run is better | Should |
| F-UA12 | Ready-made core presets: "Simple 5-stage RISC" and "Modern out-of-order core". Since 1.2: both are buttons under **More settings and presets**, and **Compare the two presets** puts them side by side | Must |
| F-UA13 | Multi-core cache coherence (MESI protocol) | Could |

### Interface (dashboard)

| ID | Feature | Priority |
|---|---|---|
| F-UI1 | Dashboard with movable, resizable panels (registers, code, memory, stack, console, file inspector, CPU info, inside the CPU) | Must |
| F-UI2 | Modern dark theme in a game-style look, plus a light theme | Must |
| F-UI3 | Saved layouts (for example "Lecture", "Lab", "File analysis") | Should |
| F-UI4 | Keyboard shortcuts for all main actions | Must |

### Left out of version 1

| Item | Reason |
|---|---|
| Debugging real running Windows programs | Needs extra permissions, is riskier, and is not needed to teach CPU basics. Could come in a later version. |
| Writing to real disks | Can destroy data. Disk image files cover the teaching need. |
| Running student code directly on the real CPU | Unsafe and x86-only. The sandbox CPU covers it. |

## 6. Quality requirements

| ID | Requirement | Priority |
|---|---|---|
| Q1 | Runs on Windows 10 (version 1809 or newer) and Windows 11, on both x64 and ARM64 PCs | Must |
| Q2 | Built with the Windows App SDK and WinUI 3, following Microsoft's guidelines | Must |
| Q3 | Installs without administrator rights; works fully offline | Must |
| Q4 | Safety: never runs loaded files on the real CPU; opening any file, even a damaged or malicious one, cannot crash or harm the PC | Must |
| Q5 | Speed: one step updates all panels in under 50 milliseconds; a 100 MB file opens in under 2 seconds | Must |
| Q6 | Accessibility: full keyboard use, screen reader labels, high-contrast support | Must |
| Q7 | Automated tests for the core engine and file parsers, run on every change | Must |
| Q8 | Signed MSIX installer | Must |
| Q9 | Open-source licence compatible with the engines used (GPL v2, see section 7) | Must |

## 7. Decisions recorded

| Decision | Choice | Why |
|---|---|---|
| Language and UI | C++ with WinUI 3 (Windows App SDK) | Native, fast, Microsoft's current UI toolkit |
| Disassembler | Capstone (BSD licence) | Covers x86 and ARM, widely used in teaching and security tools |
| Assembler | Keystone (GPL v2) | Same CPU coverage as Capstone |
| Sandbox CPU | Unicorn (GPL v2) | Supports 16-bit real mode, 32/64-bit x86, ARM32 and ARM64 |
| App licence | GPL v2 | Required because Keystone and Unicorn are GPL v2 |
| Build and test | Private GitHub repository with GitHub Actions on Windows | This cloud workspace cannot build Windows apps |

## 8. Acceptance checks (examples)

These checks will become automated tests in Phase 3 and manual test steps in Phase 6.

1. In x86 16-bit mode, typing `A 100` then `MOV AX,1234` stores the bytes `B8 34 12` at offset 100.
   After `T`, AX shows 1234 and IP shows 0103.
2. In x86-64 mode, `ADD RAX,RBX` with RAX = FFFFFFFFFFFFFFFF and RBX = 1 gives RAX = 0, and ZF and CF are set.
3. In ARM64 mode, `ADDS X0, X1, X2` with X1 = 1 and X2 = -1 gives X0 = 0 and sets the Z and C flags.
4. The anatomy panel splits `8B 44 24 08` (MOV EAX,[ESP+8]) into opcode 8B, ModRM 44, SIB 24, displacement 08.
5. Opening a Windows .exe shows "MZ" at offset 0, the PE header offset, and the list of sections.
6. Searching a file for the text "Hello" finds every match and shows its offset.
7. Opening a damaged file (cut short or with nonsense headers) shows a clear message and never crashes.
8. The CPU info panel shows the real processor model and whether AVX2 is supported.
9. Old DEBUG lab commands (R, D, E, A, U, T, G) work unchanged in the console.
10. In the 5-stage pipeline, an instruction that uses a value loaded by the instruction just before it
    shows stall bubbles with forwarding off, and exactly 1 stall cycle with forwarding on.
11. A loop that runs 10 times, with the 2-bit predictor, is predicted wrongly at most 2 times.
12. Reading 64 bytes one after another from an empty cache with 16-byte lines gives 4 misses and 60 hits.
13. A program with a slow memory load followed by unrelated instructions finishes in fewer cycles with
    out-of-order execution on than off, and its instructions still commit in program order.

## 9. Glossary

- **Sandbox CPU (emulator):** a processor simulated in software inside the app.
- **CISC / RISC:** complex instruction set (x86, variable-length instructions) vs reduced instruction set (ARM, fixed-length instructions).
- **CPUID:** an x86 instruction that reports what the real processor supports.
- **MZ / PE:** the headers at the start of DOS and Windows program files.
- **MSIX:** Microsoft's modern installer format.
- **Pipeline:** the processor works on several instructions at once, each at a different stage, like an assembly line.
- **Stall and forwarding:** a stall is a wasted cycle while an instruction waits for a result; forwarding passes the result along early so it does not have to wait.
- **Out-of-order execution:** the processor runs instructions as soon as their inputs are ready, not strictly in program order, then puts the results back in order.
- **Branch prediction:** the processor guesses which way an IF or a loop will go so the pipeline does not have to wait.
- **Cache:** a small, fast memory inside the CPU that keeps recently used data close by.
