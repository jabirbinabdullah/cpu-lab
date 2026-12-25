<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab user guide

CPU Lab lets you look inside a processor. You can write small programs in x86 or ARM assembly,
run them one instruction at a time, and watch the registers, flags, memory and stack change.
You can open any file and see how it is built, see what your own PC's processor can do, and
watch how a modern CPU pipelines, predicts and caches.

Programs run in a sandbox: a simulated CPU inside CPU Lab. They cannot change your files or
harm the PC, whatever you type.

Open CPU Lab from the Start menu. The menu on the left has four pages, and About and Settings at the
bottom.

## Debugger

This is the modern version of DEBUG.COM.

1. In **CPU to simulate**, pick the processor: x86 16-bit (like DEBUG), x86 32-bit, x86 64-bit,
   ARM 32-bit, Thumb or ARM64. **Source** starts empty; press **Example** to load a sample program for the chosen CPU.
2. Type your program in **Source**, one instruction per line, and press **Assemble** (Ctrl+Enter).
   **Code** then shows each instruction with its address and its bytes.
   In **Source**, numbers are decimal unless you write them as hex: `0x1F` or `1Fh` (a hex
   number that starts with a letter needs a 0 in front: `0FFh`). In the DEBUG console below,
   every number is hex.
3. Press **Step** (F10) to run one instruction. Values that changed are highlighted in
   **Registers**, **Flags**, **Memory** and **Stack**.
4. Press **Back** (Shift+F11) to undo a step. You can go back as far as you like.
5. Press **Run** (F5) to run to the end, or to a breakpoint. Double-click a line in **Code** to
   set or clear a breakpoint. A program that never ends stops by itself after a limit.
6. **Instruction encoding** splits the next instruction into its parts (prefix, opcode, ModRM,
   SIB, displacement, immediate on x86; fields on ARM), so you can see how it is coded.
7. **Open** and **Save** load and keep your program as a `.asm` text file. **Reset** starts
   the CPU again. The **...** menu has two more buttons. **Save session** keeps everything as a
   `.cpulab` file: the CPU, your program, registers, breakpoints and changed memory. Open it
   with **Open** on any PC to carry on from the same point, for example to share a prepared
   exercise with students. **Export as text** writes what is on screen (registers, flags, code,
   memory and stack) to a `.txt` file that you can paste into a lab report.
8. **Predict, then step** (a tab under the code) turns stepping into a quiz. Pick a register or
   flag, type what it will be after the next instruction, and press **Step and check** (or
   Enter). Register values are hex, as in DEBUG: `1F`, `0x1F` or `1Fh`. For a flag, type `1` or
   `0`, or DEBUG's words such as `ZR` and `NZ`. CPU Lab steps once and says whether you were
   right. A mistyped guess runs nothing. The score starts again when you assemble or open
   another program, or when you press **Reset score**.
9. **Explain** (a tab under the code) says in plain words what the next instruction does. When
   it reads or writes memory, it works out the address for you, for example
   `BX (0200) + SI (0004) + 4 = 0208`, and shows the bytes held there. After each **Step** it
   also says why each flag changed, with the numbers, for example "CF is 1 because the unsigned
   sum 255 + 1 = 256 is more than 255". **Run**, **Back** and DEBUG commands are not one step,
   so after them this part waits for the next **Step**.

Point at a flag to see its full name and what it means.

### DEBUG console

The **DEBUG console** box on the Debugger page takes the old DEBUG commands, so worksheets
written for DEBUG.COM still work. Numbers are hexadecimal, as in DEBUG: `FF` means 255.

| Command | Does | Example |
| --- | --- | --- |
| `A [address]` | Assemble: type instructions, then an empty line to stop | `A 100` |
| `U [range]` | Unassemble (show instructions) | `U 100 L 5` |
| `R [register]` | Show all registers, or change one (type the new value after `:`) | `R AX` |
| `T` | Trace: run one instruction | `T` |
| `P` | Proceed: like T, but runs a whole loop, call or interrupt as one step | `P` |
| `G [=start] [stop]` | Go: run, optionally to an address | `G 10A` |
| `BACK` | Undo the last T, P or G | `BACK` |
| `D [range]` | Dump memory as hex and text | `D 200 L 10` |
| `E address bytes` | Enter bytes (or text in quotes) into memory | `E 200 48 69 'Hi'` |
| `F range bytes` | Fill memory | `F 200 L 10 00` |
| `M range address` | Move (copy) memory | `M 200 L 4 300` |
| `C range address` | Compare two blocks of memory | `C 200 L 4 300` |
| `S range bytes` | Search memory | `S 100 L 100 CD 21` |
| `H a b` | Hex add and subtract | `H 1234 FF` |
| `?` | List all commands | `?` |

A range is a start and an end (`100 10F`) or a start and a length (`100 L 10`).

Differences from DEBUG.COM: `E` needs the bytes on the same line; `A` does not take `DB` or `DW`
(use `E` to put data in memory). Disk and port
commands (`L`, `W`, `N`, `I`, `O`) are not there, because programs run in a sandbox. DOS output
with `INT 21h` (functions 02h and 09h) appears under **Program output**.

## File Inspector

1. Press **Open file**, or drag a file onto the page. Any file works, of any size.
2. **Summary** names the file type from its first bytes (its "magic number"), for example `MZ`
   for a Windows program, `%PDF` for a PDF or `PK` for a ZIP.
3. **Where each part starts and ends** shows the file as a bar: headers, sections, extra data
   at the end. Choose a part to see its bytes.
4. **Header** lists the fields of an MZ, PE or ELF header with their offsets and values.
   **Sections** lists the parts of a program (`.text` for code, `.data`, `.rdata` and so on).
5. **Strings** lists readable text inside the file. **Search** (Ctrl+F) finds text, or bytes
   such as `4D 5A ?? 00` (`??` matches any byte).
6. **Entropy** colours each part of the file by how random its bytes look. Compressed or
   encrypted data is red; text and code are cooler colours.

The Inspector only reads files. It never changes them.

## Inside the CPU

This page shows simplified teaching models of what a modern CPU does. They are not an exact copy
of any real processor. Each tab has buttons to step: **Start**, **Previous cycle**
(Shift+F10), **Next cycle** (F10), **Play** (F5) and **Show all**. **What is happening**
explains each step in words.

- **Pipeline:** five stages (IF fetch, ID decode, EX execute, MEM memory, WB write-back). Turn
  **Forwarding** off to see how many more cycles the program waits. Pick **Guess branches not
  taken** to see wrong-path instructions fetched and then thrown away (flushed).
- **Out-of-order:** the same program run out of order, with register renaming and a reorder
  buffer, against **Program order only**. Instructions finish out of order but always retire
  (commit) in program order.
- **Branch prediction:** three predictors (always not taken, 1-bit, 2-bit counter). See each
  guess, whether it was right, and how the predictor learns.
- **Cache:** a small cache of four 16-byte lines, direct-mapped or 2-way. Each memory read shows
  its tag, set and byte-in-line, and whether it hits or misses.
- **Compare runs:** the same program and memory reads run with two sets of settings, as bars
  side by side: total pipeline cycles, total out-of-order cycles, cycles lost to branches, and
  cache hits. See "More settings and presets" below.

Under **Change the program or the memory reads** you can type your own program (a small
MIPS-like teaching language, see the example) or your own list of addresses for the cache. Put
`w` in front of an address to make it a write, for example `w1000`.

### More settings and presets

Open **More settings and presets** under the step buttons for every setting of the current tab:

- **Pipeline:** forwarding, and how branches are guessed (always right, always not taken, or
  with the predictor chosen on the Branch prediction tab).
- **Out-of-order:** out of order or program order, instructions per cycle (1 to 4), reorder
  buffer size (4 to 32), execution units (1 or 2 of each kind, or as many as needed) and
  register renaming.
- **Branch prediction:** five predictors (always not taken, always taken, 1-bit, 2-bit counter,
  gshare) and a branch target buffer. Without one, every right guess of "taken" still costs 1
  cycle while fetch learns where the branch goes.
- **Cache:** size (32 to 256 bytes), line size (8 to 32 bytes), ways (direct-mapped, 2-way, 4-way
  or fully associative), replacement (LRU, FIFO or random) and writes (write-back or
  write-through).

Two ready-made cores set everything at once: **Simple 5-stage RISC** (one instruction at a time,
in program order, branches guessed not taken, a small direct-mapped write-through cache) and
**Modern out-of-order core** (4 per cycle, out of order, a 2-bit predictor with a branch target
buffer, a 4-way write-back cache).

To compare two runs, press **Keep these settings as run A**, change some settings, and open
**Compare runs**. Run B is always the settings you have now. **Compare the two presets** sets
run A to the simple core and run B to the modern one.

## CPU Info

Shows the processor in this PC: its name, cores, caches and features such as SSE4.2, AVX2 or
AVX-512. The last column says whether the CPU Lab sandbox can run each feature. (The sandbox runs
up to SSE4.2, AES-NI, POPCNT and BMI1. AVX instructions are shown and explained but not run.)

## Settings

- **CPU to start with:** the CPU the Debugger picks when CPU Lab opens.
- **Editor text size:** make the code bigger for a projector.
- **Presentation mode:** one switch that makes every page larger (125 to 200 percent) and its text
  and borders darker, with a plain background, for a projector. Turn it on here, with
  **Presentation mode** at the bottom of the menu, or with Ctrl+Shift+P on any page. Menus that
  pop up keep their normal size. The choice is kept for the next time.
- **Colours:** use the Windows setting, light, or dark. Windows contrast themes work too.

Settings are kept for each Windows account.

## About

The About page shows CPU Lab's version, who it is built on, its licence and how to get in touch.
To report a problem or suggest an idea, use **Report a problem or suggest an idea**: it opens CPU
Lab's GitHub page in your browser.

## Keyboard

| Key | Debugger | Inside the CPU |
| --- | --- | --- |
| F5 | Run | Play or pause |
| Ctrl+Enter | Assemble | |
| F10 | Step | Next |
| Shift+F10 | | Previous |
| Shift+F11 | Back | |
| Ctrl+F | | (File Inspector: search) |
| Ctrl+Shift+P | Presentation mode on or off (any page) | |

Every button can be reached with Tab and pressed with Enter or Space. Narrator reads every
control.

## Licence and source code

CPU Lab is free software under the GNU General Public License, version 2. You may use, study,
share and change it. Its source code comes with it, in `CpuLab-<version>-source.zip` beside the
installer. It is built on Unicorn, Keystone and Capstone; see `THIRD-PARTY-NOTICES.md`. The About page
shows the full licence and these notices too.
