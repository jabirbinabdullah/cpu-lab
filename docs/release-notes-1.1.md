<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab 1.1 release notes

*Draft: version 1.1 is still being built. This file grows with each feature.*

CPU Lab 1.1, "Classroom essentials", adds what a lecturer needs in front of a class and what
students need for lab reports (`docs/09-roadmap.md`).

*Ringkasan: CPU Lab 1.1 menambahkan fitur untuk kelas: mode presentasi untuk proyektor, tebak
lalu jalankan satu langkah (Predict, then step), simpan dan buka sesi, ekspor layar sebagai
teks, dan fitur lain yang menyusul.*

## What is new in 1.1

- **Presentation mode (F-CLS1):** one switch makes every page larger (125, 150, 175 or 200
  percent), with darker text and borders and a plain background, for a projector. It is at the
  bottom of the menu, in Settings, and on Ctrl+Shift+P. Pop-up menus keep their normal size.
- **Predict, then step (F-CLS7):** a new tab on the Debugger page. The student picks a register
  or flag, types what it will be after the next instruction, and presses **Step and check**.
  CPU Lab steps once, says whether the guess was right, and keeps a score for the program.
- **Save and open a session (F-CLS2):** **Save session** in the Debugger's **...** menu keeps
  the CPU, source, machine code, registers, breakpoints and changed memory in one `.cpulab`
  file. **Open** reads it on any PC, so a lecturer can hand out a prepared exercise. A damaged
  file is refused and nothing on screen changes. The file is plain text.
- **Export as text (F-CLS3):** **Export as text** in the same menu writes the registers, flags,
  code, memory, stack and program output to a `.txt` file for a lab report.

## Known limits

- A session does not keep the Back history, the program's output or the DEBUG console's
  history. After opening a session, Back starts from that point.
- The sandbox runs x86 up to SSE4.2, AES-NI, POPCNT and BMI1. AVX, AVX2 and AVX-512 are shown and
  explained but not run.
