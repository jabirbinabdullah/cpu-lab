<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab 1.0 release notes (draft)

This is a draft for the GitHub release. It becomes final after the manual tests pass on a
Windows PC (`docs/08-release.md`, part 5).

CPU Lab is a modern Windows successor to MS-DOS `DEBUG.COM`, made for teaching Sistem
Mikroprosesor. Students write x86 and ARM assembly, step through it in a safe sandbox, look
inside program files, and watch a modern CPU pipeline, predict, cache and run out of order.

## What is in 1.0

- **Debugger** for x86 16-, 32- and 64-bit and ARM 32-bit, Thumb and ARM64: assemble, step,
  step back, run with breakpoints; registers, flags with plain explanations, memory, stack,
  instruction encoding, and DOS text output.
- **DEBUG console** with the classic commands (A, U, R, T, P, G, D, E, F, M, C, S, H) and
  `BACK` to undo, so old DEBUG worksheets still work.
- **File Inspector:** file types by their magic numbers, MZ, PE and ELF headers and sections,
  where each part starts and ends, strings, byte search and an entropy strip; files of any size.
- **Inside the CPU:** a 5-stage pipeline with forwarding and flushes, out-of-order execution
  with renaming and a reorder buffer, three branch predictors, and a direct-mapped or 2-way
  cache, step by step.
- **CPU Info:** the real processor and its features, and which ones the sandbox can run.
- Keyboard and Narrator support, text size for projectors, light and dark colours.
- A user guide and seven lab sheets (`docs/user-guide.md`, `docs/labs/`).

## Install

Download `CpuLab-1.0.0-x64.zip`, unzip it, and follow `README.txt` inside (or
`docs/08-release.md`, part 4). You need administrator rights once per PC. Microsoft's runtime
packages that CPU Lab needs come in the zip's `Dependencies` folder, so no other download is
needed.

Requirements: 64-bit Windows 10 version 1809 or newer, or Windows 11. ARM64 PCs run the x64
version through Windows' emulation.

## Known limits

- The sandbox runs x86 up to SSE4.2, AES-NI, POPCNT and BMI1. AVX, AVX2 and AVX-512 are shown
  and explained but not run.
- In the DEBUG console, `A` does not take `DB` or `DW`, and `E` needs its bytes on the same line.
- English only for now.
- Not built yet: presentation mode, saving a whole session, export for lab reports, movable
  panels, more cache and out-of-order settings (see `docs/06-manual-tests.md`, section 6).

## Licence

GPL-2.0-only. The source code is in `CpuLab-1.0.0-source.zip` in the release. CPU Lab uses
Unicorn, Keystone and Capstone; see `THIRD-PARTY-NOTICES.md`.
