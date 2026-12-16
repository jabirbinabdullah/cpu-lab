# CPU Lab: Architecture and Design (Phase 2)

Version 1.1, 13 December 2026. Builds on `01-requirements.md` (version 1.1).
Change in 1.1: added the `Microarch` module and the Inside the CPU workspace.

## 1. The big picture

CPU Lab is built in four layers. Each layer only talks to the layer below it. This keeps the hard
logic separate from the screen, so it can be tested automatically, including in the cloud
workspace that cannot run Windows apps.

```
+-------------------------------------------------------------+
|  4. App (Windows only)            CpuLab.App                 |
|     WinUI 3 screens: dashboard, panels, menus, themes        |
+-------------------------------------------------------------+
|  3. Platform (Windows only)       cpulab_platform            |
|     Real CPU info, file access, settings                     |
+------------------------------+------------------------------+
|  1. Core engine (portable)   |  2. Inspector (portable)      |
|     cpulab_core              |     cpulab_inspect            |
|     sandbox CPU, assembler,  |     file view, MZ/PE/ELF,     |
|     disassembler, console    |     strings, search, compare  |
+------------------------------+------------------------------+
|  Open-source engines: Unicorn (CPU), Keystone (assembler),   |
|  Capstone (disassembler)                                     |
+-------------------------------------------------------------+
```

"Portable" means plain C++ that builds on Windows and Linux. Layers 1 and 2 hold about 70% of the
logic and are fully tested on every change.

## 2. The modules

### Layer 1: Core engine (`cpulab_core`)

| Module | Job |
|---|---|
| `Machine` | The sandbox CPU. Wraps Unicorn. One `Machine` per CPU mode (x86-16, x86-32, x86-64, ARM32, ARM64). Step, run, stop, breakpoints. |
| `RegisterSet` | Describes every register of each CPU: name, size, parts (RAX, EAX, AX, AH, AL), and each flag bit with its explanation. The register panel draws itself from this, so adding a register needs no screen changes. |
| `Memory` | The sandbox memory: map, read, write, fill, copy, compare, search. Segment:offset addresses in 16-bit mode. |
| `Assembler` | Wraps Keystone. Text in, bytes out, with clear error messages. |
| `Disassembler` | Wraps Capstone. Bytes in, instructions out. |
| `Anatomy` | Splits one instruction into its parts (x86: prefixes, REX/VEX/EVEX, opcode, ModRM, SIB, displacement, immediate; ARM: labelled bit fields). |
| `History` | Saves a small snapshot before each step, so "step back" works. |
| `DosServices` | Answers INT 21h calls in 16-bit mode, so simple .COM programs run. |
| `PortBus` | Simulated I/O ports with virtual devices (LEDs, switches, 7-segment display). |
| `Console` | Reads DEBUG-style commands (`R`, `D 100`, `A 100`, `T`...) and turns them into calls on the modules above. |
| `NumberTools` | Hex, decimal, binary, two's complement, add, subtract (the old `H` command and more). |
| `Session` | Saves and opens a whole session (code, memory, registers, breakpoints) as one file. |
| `Microarch` | The teaching model of a processor core: pipeline, hazards and forwarding, out-of-order execution (renaming, reservation stations, reorder buffer), branch predictors and caches. It is our own code, not an outside engine. It reads the list of instructions the sandbox CPU ran, with the registers and memory addresses each one used, and replays them cycle by cycle. Every cycle is saved, so playback can go forwards and backwards. |

### Layer 2: Inspector (`cpulab_inspect`)

| Module | Job |
|---|---|
| `FileView` | Opens any file read-only and reads it in pieces, so a 1 GB file opens instantly. |
| `FormatDetector` | Recognises a file by its first bytes (MZ, PE, ELF, PNG, ZIP, PDF and others). |
| `MzParser`, `PeParser`, `ElfParser` | Read program-file headers, sections, imports and exports, and explain each field. Every read is range-checked, so damaged files cannot crash the app. |
| `StringScanner` | Finds readable ASCII and UTF-16 text with offsets. |
| `Search` | Finds bytes or text, with wildcards, in memory or files. |
| `Compare`, `Entropy` | Byte-by-byte comparison and the entropy graph. |

### Layer 3: Platform (`cpulab_platform`)

| Module | Job |
|---|---|
| `CpuInfo` | Reads the real CPU. On x86 PCs it uses the CPUID instruction. On ARM PCs it uses Windows' feature checks and the system registry. |
| `Settings` | Saves theme, language, layouts and recent files. |

### Layer 4: App (`CpuLab.App`)

Built with WinUI 3 and the MVVM pattern. In plain words: each panel has a **View** (what you see,
written in XAML) and a **ViewModel** (the data behind it). The ViewModel talks to the core engine.
The View only shows what the ViewModel holds.

Panels: Registers, Flags, Code, Anatomy, Memory, Stack, Console, Breakpoints, File Inspector,
Pipeline diagram, Out-of-order view, Branch predictor, Cache view,
CPU Info, Number Tools, Virtual Devices.

## 3. How one step works

When a student presses **F11 (Step Into)**:

1. The Code panel's ViewModel asks `Session` to step.
2. `History` saves a snapshot, then `Machine` runs one instruction in the sandbox.
3. `Machine` returns a **change list**: which registers, flags and memory bytes changed.
4. Each panel updates only what changed, and the changed values light up.

When a student presses **F5 (Run)**, the sandbox runs on a background thread so the window never
freezes. It stops at a breakpoint, after a set number of instructions (default 1,000,000, so an
endless loop cannot hang the app), or when the student presses Stop.

## 4. Safety by design

- Student code only ever runs in the sandbox CPU, never on the real processor.
- The sandbox has a memory limit and an instruction limit.
- Files are opened read-only. Writing to a file always asks first.
- Every file parser checks every offset before reading, and is tested with thousands of random,
  broken files (fuzz testing).
- The app needs no internet and no administrator rights.

## 5. Interface design

The mockup page (published separately) shows the dashboard. Main ideas:

- **Four workspaces** on a left rail: Debugger, File Inspector, CPU Info, Inside the CPU.
- **Inside the CPU workspace:** an animated pipeline diagram across the top, with the out-of-order
  view, the branch predictor table and the cache view below it, and playback controls (play, pause,
  one cycle forward or back, speed). Not yet in the mockup; it will be drawn before Phase 5.
- **Top bar:** CPU mode switch (x86-16, x86-32, x86-64, ARM32, ARM64), Run, Step Into, Step Over,
  Step Out, Step Back, Stop, Reset.
- **Debugger workspace:** Registers and Flags on the left, Code and Anatomy in the middle, Memory
  and Stack on the right, Console along the bottom.
- **Look:** dark background, glowing accent colours for changed values, monospace font for all
  numbers, flag "chips" that light up when set. Light theme and high-contrast are also offered.
- **Presentation mode:** one switch makes all text larger for the projector.
- WinUI 3 has no ready-made dockable panels, so version 1 uses a fixed grid with resizable
  dividers and saved layouts (Lecture, Lab, File analysis). Free drag-and-drop docking could come later.

## 6. Folders and build tools

```
cpu-lab/
  core/           Layer 1 (include/, src/, tests/)
  inspect/        Layer 2 (include/, src/, tests/, fuzz/)
  platform/       Layer 3
  app/            Layer 4, the WinUI 3 app (Visual Studio project)
  samples/        Sample programs for each CPU
  docs/           These design documents and the user guide
  .github/workflows/
                  core-tests.yml   (Linux and Windows: build and test layers 1 and 2)
                  windows-app.yml  (Windows: build the app and the MSIX installer)
  CMakeLists.txt, vcpkg.json
```

| Tool | Used for |
|---|---|
| C++20 | All code |
| CMake | Building layers 1 to 3 on any system |
| vcpkg | Downloading Capstone, Keystone, Unicorn and the test library |
| Visual Studio 2022 or newer, Windows App SDK | Building the app |
| GoogleTest | Unit tests |
| libFuzzer | Fuzz tests for the file parsers |
| clang-format, clang-tidy, MSVC code analysis | Consistent style and automatic bug checks |
| GitHub Actions | Builds and tests on every change, on Linux and Windows |

## 7. How we work (best practices)

- Every change goes on its own branch and becomes a pull request. Tests must pass before merging.
- Tests are written together with the code. Each acceptance check from the requirements becomes a test.
- Compiler warnings are treated as errors.
- Each phase ends with a short report: what was built, test results, open issues.

## 8. Decision records

| No. | Decision | Reason | Other options considered |
|---|---|---|---|
| D1 | Four layers, with portable core | Testable without Windows; clean separation | One big app project (hard to test) |
| D2 | C++20 with WinUI 3 | Native, fast, current Microsoft toolkit | C# with WinUI 3 (easier, but less "native"); Win32 (dated look) |
| D3 | Unicorn as sandbox CPU | Covers all 5 modes in one engine | Writing our own emulator (years of work) |
| D4 | Keystone and Capstone | Same CPU coverage, widely used | Zydis (x86 only) |
| D5 | MVVM in the app | Standard WinUI pattern; screens stay simple | Logic inside screens (hard to test) |
| D6 | Fixed grid with resizable dividers for v1 | WinUI 3 has no built-in docking | A third-party docking library |
| D7 | GPL v2 licence | Required by Keystone and Unicorn | None while using those engines |
| D8 | GitHub Actions for Windows builds | The cloud workspace cannot build Windows apps | Building only on the lecturer's PC |

## 9. Risks and how we handle them

| Risk | What we do |
|---|---|
| The sandbox engine may not run the newest instructions (AVX and later) | Test early in Phase 3; still decode and explain them; list what runs in the user guide |
| Keystone is no longer actively updated | Wrap it behind our own `Assembler` module so it can be replaced later |
| The Inside the CPU simulator makes version 1 much bigger | Build it as its own module with its own tests; the 5-stage pipeline, 2-bit predictor and L1 cache come first, then out-of-order execution |
| Students may take the model's cycle counts as exact for real chips | Label the workspace clearly as a teaching model in the app and the user guide |
| Building Unicorn for Windows on ARM PCs may need extra work | Ship x64 first; ARM64 build follows once it passes tests (x64 builds also run on Windows 11 ARM PCs through Windows' built-in emulation) |
| WinUI 3 is less mature than older toolkits | Keep screens simple; keep logic in tested layers |
