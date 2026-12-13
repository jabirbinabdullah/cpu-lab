# CPU Lab: a modern Windows successor to DEBUG.COM (project plan)

Working name: **CPU Lab** (can be renamed later).
Purpose: a native Windows app for teaching Sistem Mikroprosesor. It shows CPU registers and flags,
assembles and disassembles instructions, steps through code, and inspects files, for x86 (CISC)
and ARM (RISC).

## Default choices (proposed, waiting for the lecturer's go-ahead)
- Language and UI: C++ with WinUI 3 (Windows App SDK), the current native Windows UI kit from Microsoft.
- A built-in "sandbox CPU" (emulator) for x86-16, x86-32, x86-64, ARM32 and ARM64, so students can
  run and step code safely on any PC, like DEBUG's T and P commands.
- Read-only info about the real CPU in the PC (CPUID: model, features such as SSE/AVX).
- Proven open-source engines for the hard parts (disassembler, assembler, emulator), for example
  Capstone, Keystone and Unicorn. Some of these are GPL, so the app itself would be open source.
- Code kept in a private GitHub repository; GitHub Actions builds and tests it on real Windows machines.

## What this cloud workspace can and cannot do
- Can: write all code, build and unit-test the core engine (which is plain C++), write docs and UI mockups.
- Cannot: compile or run the WinUI Windows app here (it runs Linux).
- Handled by: GitHub Actions on Windows runners (needs a GitHub repo connected), plus a final check by
  the lecturer on their own Windows PC.

## Phases (each starts with its plan and ends with a results and progress report)
1. Requirements: map every DEBUG.COM command to a modern feature, add new features, set acceptance criteria.
2. Design: architecture (layers and modules) and the dashboard UI mockup (dark, game-style panels).
3. Core engine: sandbox CPU, assembler, disassembler, memory, file search, and the Inside the CPU
   teaching model (pipeline, out-of-order execution, branch prediction, caches). No UI yet. Unit tests.
4. Windows app shell: WinUI 3 window, dashboard layout, theme, navigation. Builds on GitHub Actions.
5. Feature modules: registers and flags, memory hex view, code view, assembler, step/run, file
   inspector (MZ/PE/ELF headers, strings, file start and end), DEBUG-style command console, and the
   animated Inside the CPU workspace.
6. Testing: full test pass, including classroom scenarios.
7. Audit: code review, security review, accessibility, performance.
8. Release: signed MSIX installer, user guide, sample lab exercises.
   Status: installer, user guide and seven lab sheets done (version 0.8.0). Waiting for the first
   build on a Windows PC and the manual tests before version 1.0 (`docs/08-release.md`, part 5).
