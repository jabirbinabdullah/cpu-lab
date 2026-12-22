<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab 1.1 release notes

*Draft: version 1.1 is still being built. This file grows with each feature.*

CPU Lab 1.1, "Classroom essentials", adds what a lecturer needs in front of a class and what
students need for lab reports (`docs/09-roadmap.md`).

*Ringkasan: CPU Lab 1.1 menambahkan fitur untuk kelas: mode presentasi untuk proyektor, tebak
lalu jalankan satu langkah (Predict, then step), dan fitur lain yang menyusul.*

## What is new in 1.1

- **Presentation mode (F-CLS1):** one switch makes every page larger (125, 150, 175 or 200
  percent), with darker text and borders and a plain background, for a projector. It is at the
  bottom of the menu, in Settings, and on Ctrl+Shift+P. Pop-up menus keep their normal size.
- **Predict, then step (F-CLS7):** a new tab on the Debugger page. The student picks a register
  or flag, types what it will be after the next instruction, and presses **Step and check**.
  CPU Lab steps once, says whether the guess was right, and keeps a score for the program.

## Known limits

- The sandbox runs x86 up to SSE4.2, AES-NI, POPCNT and BMI1. AVX, AVX2 and AVX-512 are shown and
  explained but not run.
