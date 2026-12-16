<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab

**A modern Windows successor to MS-DOS `DEBUG.COM`, made for teaching microprocessor systems.**

CPU Lab lets students write x86 and ARM assembly, run it one instruction at a time in a safe
sandbox, look inside program files, and watch how a modern processor pipelines, predicts branches
and caches memory. It was made for the Sistem Mikroprosesor (Microprocessor Systems) course, for
students, lecturers and lab assistants.

> **Download:** version 1.0 is on the
> [Releases page](https://github.com/jabirbinabdullah/cpu-lab/releases). Get
> `CpuLab-1.0.0-x64.zip`, unzip it and follow `README.txt` inside. You can also build it
> yourself (see below).

## Features

- **Debugger** for six CPUs: x86-16, x86-32, x86-64, ARM32, Thumb and ARM64. Assemble, step,
  step back, run to a breakpoint, and see registers, flags (with plain explanations), memory, the
  stack, instruction encodings and DOS text output.
- **DEBUG console** with the classic commands (`A`, `U`, `R`, `T`, `P`, `G`, `D`, `E`, `F`, `M`,
  `C`, `S`, `H`) plus `BACK` to undo, so old DEBUG worksheets still work.
- **File Inspector:** recognises files by their magic numbers, shows MZ, PE and ELF headers and
  sections, where each part starts and ends, strings, byte search and an entropy strip.
- **Inside the CPU:** step-by-step teaching models of a 5-stage pipeline with forwarding and
  flushes, out-of-order execution with register renaming and a reorder buffer, three branch
  predictors (not taken, 1-bit, 2-bit), and a direct-mapped or 2-way cache. These are simplified
  models for learning, not a cycle-exact CPU.
- **CPU Info:** the real processor in your PC, and which of its features the sandbox can run.
- **Classroom-friendly:** keyboard and Narrator support, a text size for projectors, and light and
  dark colours.

Programs always run inside the sandbox (the Unicorn engine), never directly on the computer.

## System requirements

- 64-bit Windows 10 version 1809 or newer, or Windows 11.
- The app is x64. ARM64 Windows PCs run it through Windows' built-in x64 emulation.
- Microsoft's Windows App SDK runtime (the install script asks for it if it is missing).

## Build the Windows app

Everything you need, from setting up a new Windows PC to installing CPU Lab on every lab PC, is
in [docs/08-release.md](docs/08-release.md). In short:

1. Install Visual Studio 2022 (with "Desktop development with C++" and "WinUI application
   development"), CMake 3.25 or newer, and [vcpkg](https://github.com/microsoft/vcpkg), and set
   `VCPKG_ROOT`.
2. In PowerShell, from the repository folder, build the engines and libraries:

   ```powershell
   .\scripts\build-app-deps.ps1
   ```

3. Open `app\CpuLab.sln` in Visual Studio, pick the `x64` platform and press F5 to try it.
4. To install it on lab PCs, make the installer:

   ```powershell
   .\scripts\package-msix.ps1
   ```

   This puts a signed MSIX package, a classroom certificate and an install script in
   `out\release`. Then follow part 4 of [docs/08-release.md](docs/08-release.md).

The core libraries, the tests and a terminal version of the DEBUG console also build on Linux:

```sh
scripts/build-deps-linux.sh ~/cpulab-deps-src ~/cpulab-deps
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=~/cpulab-deps
cmake --build build
ctest --test-dir build --output-on-failure
./build/tools/cpulab-debug x86-16
```

## Documentation and lab sheets

| Document | For |
| --- | --- |
| [User guide](docs/user-guide.md) | Students and lecturers: how to use every page |
| [Lab sheets](docs/labs/README.md) | Seven lab sheets for Sistem Mikroprosesor, from registers to the Inside the CPU page |
| [Panduan pengguna](docs/id/user-guide.md), [lembar praktikum](docs/id/labs/README.md) | The user guide and lab sheets in Bahasa Indonesia |
| [Building and releasing](docs/08-release.md) | Lab technicians and anyone building CPU Lab |
| [Manual tests](docs/06-manual-tests.md) | Checking the Windows app by hand, including classroom scenarios |
| [Architecture](docs/02-architecture.md) | Developers: how the code is organised |

## Known limits

- The sandbox runs x86 up to SSE4.2, AES-NI, POPCNT and BMI1. AVX, AVX2 and AVX-512
  instructions are shown and explained, but not run.
- In the DEBUG console, `A` does not accept `DB` or `DW`, and `E` needs its bytes on the same
  line.
- The app is in English only for now. The user guide and lab sheets are also in Bahasa Indonesia.

## For developers

The code is in layers, each depending only on the ones before it:

| Folder | What it does |
| --- | --- |
| `core/` | Assembler, disassembler, sandboxed CPU, DEBUG console and the Inside the CPU teaching models (no operating system calls) |
| `inspect/` | The File Inspector: formats, headers, strings, search and entropy |
| `platform/` | Reads the real processor and keeps the settings |
| `viewmodel/` | Everything the screens show, without any Windows code, so it is tested on every platform |
| `app/` | The Windows app (C++/WinRT, WinUI 3) |
| `tools/cpulab-debug` | The terminal version of the DEBUG console |
| `tests/`, `fuzz/` | GoogleTest suites, acceptance checks, robustness tests and libFuzzer targets |

`ctest` runs the unit tests, the acceptance checks and the robustness tests. Add
`-DCPULAB_SANITIZE=ON` when configuring to build with AddressSanitizer and
UndefinedBehaviorSanitizer. The Windows app is tested by hand with
[docs/06-manual-tests.md](docs/06-manual-tests.md). The requirements are in
[docs/01-requirements.md](docs/01-requirements.md).

## How it is built

CPU Lab is written in C++. The Windows app uses WinUI 3 and the Windows App SDK. It uses three
open-source engines: [Keystone](https://www.keystone-engine.org/) to assemble,
[Capstone](https://www.capstone-engine.org/) to disassemble and
[Unicorn](https://www.unicorn-engine.org/) to run code in the sandbox. Tests use GoogleTest.

## Licence

CPU Lab is free software under the GNU General Public License, version 2 only (GPL-2.0-only),
because it links Unicorn and Keystone, which are GPL-2.0. See [LICENSE](LICENSE) and
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
