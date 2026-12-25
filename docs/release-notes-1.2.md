<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab 1.2 release notes

*Draft: version 1.2 is still being built. This file grows with each feature.*

CPU Lab 1.2, "Inside the CPU", makes the Inside the CPU page something students can experiment
with (`docs/09-roadmap.md`).

*Ringkasan: CPU Lab 1.2 menambahkan pengaturan lengkap di halaman Inside the CPU (lebar issue,
reorder buffer, unit eksekusi, predictor gshare dan branch target buffer, ukuran dan jenis
cache, serta penulisan write-back atau write-through), dua preset inti (Simple 5-stage RISC dan
Modern out-of-order core), dan tab Compare runs yang membandingkan dua jalannya program dengan
diagram batang.*

## What is new in 1.2

- **More settings (F-UA4, F-UA6, F-UA8):** **More settings and presets**, under the step
  buttons, lists every setting of the current tab:
  - Out-of-order: 1 to 4 instructions per cycle, a reorder buffer of 4 to 32, and 1 or 2
    execution units of each kind (ALU, multiply, memory) or as many as needed.
  - Branch prediction: always taken and gshare join the three predictors, plus a branch target
    buffer. Without it, a right guess of "taken" still costs a cycle.
  - Cache: 32 to 256 bytes, lines of 8 to 32 bytes, direct-mapped to fully associative, LRU,
    FIFO or random replacement, and write-back or write-through. A memory access can be a
    write: type `w1000`.
  - Pipeline: branches can be guessed by the predictor chosen on the Branch prediction tab.
- **Two ready-made cores (F-UA12):** **Simple 5-stage RISC** and **Modern out-of-order core**
  set everything at once.
- **Compare runs (F-UA11):** a new tab shows run A (settings you kept) against run B (the
  settings now) as bars: pipeline cycles, out-of-order cycles, cycles lost to branches, and
  cache hits. **Compare the two presets** puts the two cores side by side in one press.

The buttons the page had before still work, and the first settings are the same as in 1.1, so
lab sheet 7 Parts A to D give the same answers. Part E is new.

## Known limits

- The new screen text is in English only for now; Bahasa Indonesia comes in 1.4.
- The models are for teaching. They are not cycle-exact copies of a real processor.
