<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab 1.0 release notes

CPU Lab is a modern Windows successor to MS-DOS `DEBUG.COM`, made for teaching *Sistem Mikroprosesor*. Students write x86 and ARM assembly, step through it in a safe sandbox, look inside program files, and watch a modern CPU pipeline, predict, cache and run out of order.

*Ringkasan: CPU Lab adalah pengganti modern `DEBUG.COM` untuk Windows, dibuat untuk mengajar mata kuliah Sistem Mikroprosesor. Panduan pengguna dan lembar praktikum tersedia dalam Bahasa Indonesia.*

## What is in 1.0

- **Debugger** for x86 16-, 32- and 64-bit and ARM 32-bit, Thumb and ARM64: assemble (Ctrl+Enter), step, step back, run with breakpoints. Shows registers, flags with plain explanations, memory, stack, instruction encoding and DOS text output. An Example button gives a first program, and the program in memory can be copied back to Source.
- **DEBUG console** with the classic commands (A, U, R, T, P, G, D, E, F, M, C, S, H) and `BACK` to undo, so old DEBUG worksheets still work.
- **File Inspector:** file types by their magic numbers, MZ, PE and ELF headers and sections, where each part starts and ends, strings, byte search and an entropy strip. Files of any size.
- **Inside the CPU:** a 5-stage pipeline with forwarding and flushes, out-of-order execution with renaming and a reorder buffer, three branch predictors, and a direct-mapped or 2-way cache, step by step.
- **CPU Info:** the real processor and its features, and which ones the sandbox can run.
- **Accessibility and comfort:** keyboard use, Narrator, text size for projectors, light and dark colours.
- **Learning material:** a user guide and seven lab sheets, in English (`docs/user-guide.md`, `docs/labs/`) and in Bahasa Indonesia (`docs/id/`).

## Install

1. Download **`CpuLab-1.0.0-x64.zip`** below and unzip it.
2. Open PowerShell **as administrator** and run `Install-CpuLab.ps1` from the folder, as `README.txt` inside explains (details: `docs/08-release.md`, part 4).

Administrator rights are needed once per PC. After that every account on the PC has CPU Lab in its Start menu. Microsoft's runtime packages that CPU Lab needs are in the zip's `Dependencies` folder, so no internet and no other download is needed.

**Requirements:** 64-bit Windows 10 version 1809 or newer, or Windows 11. ARM64 PCs run the x64 version through Windows' emulation.

## Known limits

- The sandbox runs x86 up to SSE4.2, AES-NI, POPCNT and BMI1. AVX, AVX2 and AVX-512 are shown and explained but not run.
- In the DEBUG console, `A` does not take `DB` or `DW`, and `E` needs its bytes on the same line.
- The app itself is in English. The user guide and lab sheets are also in Bahasa Indonesia.
- Not built yet: presentation mode, saving a whole session, export for lab reports, movable panels, more cache and out-of-order settings.

## Credit and licence

Created by **Adkhan Sholeh**, Dosen Teknologi Informasi, Universitas Jenderal Achmad Yani Yogyakarta.

CPU Lab is free software under **GPL-2.0-only**. The source code is in `CpuLab-1.0.0-source.zip` in this release, and in the public repository. It is built on Unicorn, Keystone and Capstone; see `THIRD-PARTY-NOTICES.md`.

## Files in this release

| File | What it is |
|---|---|
| `CpuLab-1.0.0-x64.zip` | The installer folder (signed package, install script, Microsoft's runtime packages, licences). |
| `CpuLab-1.0.0-source.zip` | The source code of this version. |
