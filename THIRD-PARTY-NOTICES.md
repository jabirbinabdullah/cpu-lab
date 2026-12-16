<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Third-party notices

CPU Lab is free software under the GNU General Public License, version 2 only
(see `LICENSE`). It is built on the work of the projects below. Each keeps its
own licence; all of them can be combined with GPL-2.0 code.

The full source code of CPU Lab, including the exact engine versions and the
patches it applies to them, is in the CPU Lab repository. Anyone who gives a
copy of CPU Lab to someone else must also offer them that source, as section 3
of the GPL asks.

## Shipped inside CPU Lab

| Project | Version | What CPU Lab uses it for | Licence |
|---|---|---|---|
| [Unicorn](https://www.unicorn-engine.org) | 2.1.4 | Runs the student's code in a sandbox | GPL-2.0 (includes QEMU code under GPL-2.0 and compatible licences) |
| [Keystone](https://www.keystone-engine.org) | 0.9.2 | Assembler (A command) | GPL-2.0 (includes LLVM code under the University of Illinois/NCSA licence) |
| [Capstone](https://www.capstone-engine.org) | 5.0.9 | Disassembler (U command) | BSD-3-Clause (includes LLVM code under the University of Illinois/NCSA licence) |
| [Windows App SDK](https://github.com/microsoft/WindowsAppSDK) | 2.7.2 | Windows user interface (WinUI 3) | Microsoft licence terms for the redistributable runtime |
| [C++/WinRT](https://github.com/microsoft/cppwinrt) | 2.0.250303.1 | C++ access to Windows APIs (headers only) | MIT |

## Beside CPU Lab in the installer folder

The installer folder's `Dependencies` folder holds Microsoft's own packages, unchanged, which
Windows installs as shared system packages that other apps use too. They are not part of CPU Lab
and are not under the GPL.

| Package | What it is | Licence |
|---|---|---|
| `Microsoft.VCLibs.140.00` (and `.UWPDesktop` where needed) | Microsoft Visual C++ runtime | Microsoft licence terms for the Visual C++ redistributable |
| `Microsoft.WindowsAppRuntime.2` | Windows App SDK runtime | Microsoft licence terms for the Windows App SDK redistributable runtime |

CPU Lab changes Keystone with the patches in `vcpkg-overlay/keystone/`:

- `0001-fix-gcc15.patch` and `0002-fix-cmake4.patch`: build fixes for newer compilers.
- `0100-fix-default-radix.patch`: numbers are read as hexadecimal, as in DEBUG.
- `0110-stop-at-first-parse-error.patch`: a bad line no longer freezes the assembler.

These patches are under GPL-2.0, like Keystone itself.

## Used only to build and test

These tools are not shipped with CPU Lab.

| Project | Licence |
|---|---|
| [GoogleTest](https://github.com/google/googletest) | BSD-3-Clause |
| [vcpkg](https://github.com/microsoft/vcpkg) (the Keystone port in `vcpkg-overlay` is based on it) | MIT |
| [CMake](https://cmake.org) and [Ninja](https://ninja-build.org) | BSD-3-Clause and Apache-2.0 |
| [LLVM libFuzzer](https://llvm.org/docs/LibFuzzer.html) | Apache-2.0 with LLVM exception |
