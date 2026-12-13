# CPU Lab

CPU Lab is a modern, native Windows successor to MS-DOS `DEBUG.COM`, built for teaching
microprocessor systems. It lets students look inside a processor: registers and flags,
assembling and disassembling, memory, files and their headers, and how a modern CPU pipelines,
predicts branches, caches memory and runs instructions out of order.

It covers 16-, 32- and 64-bit x86 (CISC) and 32- and 64-bit ARM (RISC). Programs run in a safe
sandbox, never directly on the computer.

> Status: Phase 8 of 8 (release, see [docs/08-release.md](docs/08-release.md)), version 0.8.0, a
> release candidate for 1.0. The Windows app (WinUI 3) has its Debugger, File Inspector,
> CPU Info and Settings pages, and the animated "Inside the CPU" page: a 5-stage pipeline with
> stalls, forwarding and flushed wrong-path instructions, out-of-order execution with register
> renaming and a reorder buffer, branch predictors (not taken, 1-bit, 2-bit), and a small cache
> (direct-mapped or 2-way). These are simplified teaching models, not a cycle-exact CPU.
> See [docs/00-project-plan.md](docs/00-project-plan.md).

## What is here now

| Part | What it does |
| --- | --- |
| `core/` | Assembler (Keystone), disassembler (Capstone), sandboxed CPU (Unicorn), registers and flags, a DEBUG-style console with undo, and teaching models of the pipeline, branch predictors, caches and out-of-order execution. |
| `inspect/` | File inspector: format detection (MZ, PE, ELF and more), executable headers and layout (where a file starts and ends), strings, byte search and entropy. |
| `platform/` | Reads the real processor's identity and features (CPUID on x86, Windows on ARM64), and keeps the app's settings. |
| `viewmodel/` | Everything the app's screens show, worked out without any Windows code, so it is tested on every platform. |
| `app/` | The Windows app: C++/WinRT, WinUI 3 and the Windows App SDK, as a Visual Studio solution. |
| `tools/cpulab-debug` | A terminal version of the DEBUG console. |
| `tests/` | GoogleTest suites, including the acceptance checks from the requirements. |
| `fuzz/` | Robustness tests that feed broken files and code to every part, and libFuzzer targets. |
| `docs/06-manual-tests.md` | Step-by-step manual tests for the Windows app, including classroom scenarios and the installer. |
| `docs/08-release.md` | Set up a Windows PC, build the app, make the installer, install it on lab PCs, release checklist. |
| `docs/user-guide.md` | The user guide for students and lecturers. |
| `docs/labs/` | Seven lab sheets for Sistem Mikroprosesor. (The answer key is kept by the lecturer, outside the repository.) |
| `scripts/package-msix.ps1`, `scripts/Install-CpuLab.ps1` | Build the signed MSIX installer; install it on a lab PC. |

## Build the Windows app

You need Windows 10 (version 1809) or newer, Visual Studio 2022 with the "Desktop development with
C++" and "WinUI application development" workloads, CMake 3.25 or newer, and
[vcpkg](https://github.com/microsoft/vcpkg) with the `VCPKG_ROOT` environment variable set.

1. Build the libraries and engines the app links against. In PowerShell, from this folder:

   ```powershell
   .\scripts\build-app-deps.ps1
   ```

   The first run takes a while, because vcpkg builds the engines.
2. Open `app\CpuLab.sln` in Visual Studio.
3. Pick the `x64` platform and press F5.

This development build runs without installing anything: the Windows App SDK and the engine DLLs
are copied beside `CpuLab.exe`. Do not hand it out; for lab PCs, build the installer:

```powershell
.\scripts\package-msix.ps1
```

It makes a signed MSIX package, a classroom certificate, an install script and a source zip in
`out\release`. Windows installs Microsoft's Windows App SDK runtime separately. Step-by-step
instructions, from a new PC to installed lab PCs, are in
[docs/08-release.md](docs/08-release.md).

The app is x64 only for now. It also runs on ARM64 Windows PCs through Windows' x64 emulation; a
native ARM64 build waits on vcpkg's Unicorn package, which does not build for ARM64 Windows yet.

## Build the libraries and tests on Windows

You need Visual Studio 2022 (with "Desktop development with C++"), CMake 3.25 or newer, and
[vcpkg](https://github.com/microsoft/vcpkg).

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake
cmake --build build
ctest --test-dir build --output-on-failure
```

Run these from a "Developer Command Prompt for VS 2022". vcpkg downloads and builds the engines
the first time.

## Build on Linux

```sh
scripts/build-deps-linux.sh ~/cpulab-deps-src ~/cpulab-deps
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=~/cpulab-deps
cmake --build build
ctest --test-dir build --output-on-failure
```

Add `-DCPULAB_SANITIZE=ON` to build with AddressSanitizer and UndefinedBehaviorSanitizer.

## Testing

- `ctest` runs the unit tests, the acceptance checks, an end-to-end run of `cpulab-debug`, and
  robustness tests that feed 300 broken inputs to each part (file reader, disassembler,
  assembler, DEBUG console, debugger, Inside the CPU, number parsers). Set
  `CPULAB_ROBUSTNESS_ITERATIONS=3000` for a longer run.
- Coverage (GCC or Clang): configure with `-DCPULAB_COVERAGE=ON`, run `ctest`, then
  `gcovr -r . build-cov --filter 'core/|inspect/|platform/|viewmodel/|tools/'`.
- Fuzzing (Clang): configure with `-DCMAKE_CXX_COMPILER=clang++ -DCPULAB_FUZZ=ON
  -DCPULAB_BUILD_TESTS=OFF`, then run for example `build-fuzz/fuzz/fuzz_assembler corpus/
  -max_total_time=300`. Targets: `fuzz_inspector`, `fuzz_disassembler`, `fuzz_assembler`,
  `fuzz_console`, `fuzz_debugger`, `fuzz_insidecpu`, `fuzz_parsers`.
- The Windows app is tested by hand with [docs/06-manual-tests.md](docs/06-manual-tests.md).

## Try the DEBUG console

```sh
./build/tools/cpulab-debug x86-16
```

Then type `A`, a few instructions such as `MOV AX,1234`, an empty line, then `R`, `T` and `U`.
`BACK` undoes the last step. `?` lists all commands.

## What the sandbox can run

The disassembler understands every modern x86 extension, including AVX-512. The sandbox can
run up to SSE4.2, AES-NI, POPCNT and BMI1. AVX, AVX2 and AVX-512 instructions are shown and
explained but not run, because the Unicorn engine does not support them yet.

## Licence

GPL-2.0-only, because CPU Lab links Unicorn and Keystone, which are GPL-2.0.
Capstone is BSD-3-Clause. GoogleTest is BSD-3-Clause.
