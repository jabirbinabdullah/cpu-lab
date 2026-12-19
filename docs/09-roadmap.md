<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab: Roadmap after 1.0

19 December 2026. Features 1 to 8 and 12 of the proposal are approved; the rest are still in
consideration. Background: [research notes](research-learning-microprocessors.md).

Version numbers show the order, not dates. Sizes: S small, M medium, L large.
Version 1.0.0 comes first: it still needs the manual tests in [06-manual-tests.md](06-manual-tests.md).

## 1.1: Classroom essentials

| # | Feature | ID | Size | Done when |
|---|---|---|---|---|
| 6 | Presentation mode | F-CLS1 | S | One switch gives large text and high contrast on every page. |
| 3 | Predict, then step | F-CLS7 (new) | S | The student types the expected register or flag value, steps, and sees whether it matched. |
| 5 | Save and open a session; export text | F-CLS2, F-CLS3 | M | Code, memory, registers and breakpoints reopen unchanged; registers, memory and disassembly export as text. |
| 4 | Explain the current instruction | F-EXPL (extended) | M | Plain words for what it does, the effective address it uses, and why carry or overflow was set. |

## 1.2: Inside the CPU

| # | Feature | ID | Size | Done when |
|---|---|---|---|---|
| 2 | Model settings, presets, compare runs | F-UA4, F-UA6, F-UA8, F-UA11, F-UA12 | M | Cache, predictor and out-of-order settings are on screen, two presets load, and two runs show side by side. |
| 1 | Run the Debugger program in Inside the CPU | F-UA1 | L | A program stepped in the Debugger appears in the pipeline, branch and cache views with its own addresses. |

Feature 2 comes first because most of its settings already exist in the engine. Feature 1 starts
with a short design: which x86 and ARM instructions map onto the teaching model, and what the
screen says about the rest.

## 1.3: Input, output and interrupts

| # | Feature | ID | Size | Done when |
|---|---|---|---|---|
| 7 | Virtual LEDs, switches and 7-segment display | F-IO1 (new) | M | `IN` and `OUT` in the sandbox change and read the devices. |
| 8 | Interrupts | F-IO2 (new) | L | A student's handler, set in the vector table, runs on a timer or key press; a lab compares polling with interrupts. |

Feature 8 needs feature 7. The sandbox engine's header shows no call to raise an interrupt, so
CPU Lab would have to do that itself. Try that out before designing the rest.

## 1.4: Bahasa Indonesia

| # | Feature | ID | Size | Done when |
|---|---|---|---|---|
| 12 | Bahasa Indonesia interface | F-CLS4 | M | Every page can be used in English or Bahasa Indonesia. |

From 1.1 on, new screen text is kept apart from the code, so that this step is mostly translation.

## For every feature

Update the requirement, the manual tests, the user guide (both languages) and the lab sheets it
touches.

## Still in consideration

Not approved for development. Numbers are from the proposal.

| # | Item | Size | Note |
|---|---|---|---|
| 9 | Memory-mapped I/O for ARM | M | Builds on feature 7. |
| 10 | DMA demonstration | M | In the polytechnic course plans found. |
| 11 | Lab sheets inside the app with automatic checks (F-CLS6) | L | Builds on feature 3. |
| 13 | x86 and ARM side by side (F-CMP), vector registers (F-REG5) | M | Lab sheet 5 covers part of the comparison today. |
| 14 | Change Q1: ARM64 PCs run the x64 app through emulation | S | Q1 stays as written until decided. |
| 15 | Change Q3: only students need no administrator rights | S | Q3 stays as written until decided. |
