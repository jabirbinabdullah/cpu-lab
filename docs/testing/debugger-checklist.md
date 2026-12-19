<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Debugger page: manual test checklist

Thank you for testing CPU Lab. You need no knowledge of its code. These are tests M1 to M11,
M30 and M34 from [06-manual-tests.md](../06-manual-tests.md), written out step by step.

You can test a few at a time: each test starts fresh.

## Before you start

1. Install CPU Lab ([08-release.md](../08-release.md), parts 3 and 4), or run it from Visual
   Studio (part 2). It runs your programs in a sandbox, so nothing here can harm your PC.
2. Write down the date, your PC, your Windows version and the version on the **About** page.
3. Open **Debugger** from the menu.

## Where things are

| Part of the page | What it is |
| --- | --- |
| **CPU to simulate** (top left) | x86-16, x86-32, x86-64, ARM32, Thumb, ARM64 |
| Toolbar | **Assemble** Ctrl+Enter, **Step** F10, **Back** Shift+F11, **Run** F5, **Reset** Ctrl+Shift+F5, **Breakpoint** F9, **Open** Ctrl+O, **Save** Ctrl+S |
| **Source** (left) | Where you type a program. Numbers are decimal unless written `0x..` |
| **Code** (middle) | The assembled instructions. An arrow marks the next one, a dot marks a breakpoint |
| **Registers** and **Flags** (right) | Changed values are highlighted |
| Tabs (bottom) | **Memory**, **Stack**, **Instruction encoding**, **DEBUG console**, **Program output** |
| **Example** (above **Source**) | Loads a sample program |
| Status line (very bottom) | What just happened |

**Start fresh** before each test: pick the CPU named in the test (choose **Switch** if asked),
**Source** is then empty (its hint, like the one in the **DEBUG console** box, must be readable to the
end); load the program the test gives you, if any. Choosing the CPU that is already
selected changes nothing, so to clear memory and the console, close and reopen CPU Lab.

**To load a program:** click in **Source**, press Ctrl+A, type the program, press Ctrl+Enter.

**Console commands:** open the **DEBUG console** tab, type one line, press Enter. All numbers
there are hexadecimal. "Empty line" means press Enter with nothing typed.

## Tests

Tick **Pass** only if every expected result appears.

### M1. Write and run one instruction (x86-16)

1. Close and reopen CPU Lab. Pick **x86-16**.
2. In the console type `A 100`, then `MOV AX,1234`, then an empty line.
3. Type `D 100 L3`. **Expect:** `B8 34 12`.
4. Type `T`. **Expect:** AX = `1234`, IP = `0103`.

- [ ] Pass  - [ ] Fail

### M2. Flags after an addition (x86-64)

1. Pick **x86-64** and load:

   ```asm
   mov rax, -1
   mov rbx, 1
   add rax, rbx
   ```

2. Press F10 three times. **Expect:** RAX = `0000000000000000`; flags ZF and CF are on.
3. Point the mouse at ZF. **Expect:** a short explanation of the flag.

- [ ] Pass  - [ ] Fail

### M3. Flags after an addition (ARM64)

1. Pick **ARM64** and load:

   ```asm
   mov x1, #1
   mov x2, #-1
   adds x0, x1, x2
   ```

2. Press F10 three times. **Expect:** X0 = 0; flags Z and C are on.

- [ ] Pass  - [ ] Fail

### M4. How an instruction is encoded (x86-32)

1. Pick **x86-32** and load `mov eax, [esp+8]`.
2. Open the **Instruction encoding** tab. Do not step.
3. **Expect:** four named parts: opcode `8B`, ModRM `44`, SIB `24`, displacement `08`.

- [ ] Pass  - [ ] Fail

### M5. Old DEBUG commands (x86-16)

Close and reopen CPU Lab, pick **x86-16**, and type these in the console in order.

| # | Type | Expect | OK |
| --- | --- | --- | --- |
| 1 | `R` | Two lines of registers and one instruction | [ ] |
| 2 | `R AX` | `AX` and its value, and `:` beside the input box | [ ] |
| 3 | `FFFF` | Back to the `-` prompt; AX = `FFFF` in **Registers** | [ ] |
| 4 | `D 100` | Rows of bytes with text on the right | [ ] |
| 5 | `E 200 "Hi" 0` | No error | [ ] |
| 6 | `D 200 L3` | `48 69 00` and `Hi.` | [ ] |
| 7 | `A 100`, `MOV AX,1`, `MOV BX,2`, `NOP`, empty line | Each line accepted | [ ] |
| 8 | `U 100 L7` | `MOV AX,1`, `MOV BX,2`, `NOP` | [ ] |
| 9 | `G =100 106` | Stops at IP = `0106`; AX = `0001`, BX = `0002` | [ ] |
| 10 | `?` | The list of commands | [ ] |
| 11 | `ZZ` | An error message, no crash | [ ] |

- [ ] Pass  - [ ] Fail

### M5b. Change code that has already run (x86-16)

Builds made before the fix of 19 December 2026 fail this test: the old instruction runs again.

1. Close and reopen CPU Lab, pick **x86-16**.
2. `A 100`, `MOV AX,1234`, empty line, `T`. **Expect:** AX = `1234`.
3. `A 100`, `MOV AX,1`, empty line. `U 100 L3` shows `MOV AX,1`.
4. `R IP`, then `100`. Then `T`. **Expect:** AX = `0001`.

- [ ] Pass  - [ ] Fail

### M6. Step back (x86-16)

1. Load:

   ```asm
   mov ax, 1
   mov bx, 2
   mov word ptr [0x200], ax
   ```

2. In the **Memory** tab type `200` in the address box and press Enter.
3. Press F10 three times. **Expect:** AX = `0001`, BX = `0002`, the row starts `01 00`.
4. Press Shift+F11 three times. **Expect:** AX, BX and the two bytes are zero again.

- [ ] Pass  - [ ] Fail

### M7. The stack (x86-16)

1. Load:

   ```asm
   mov ax, 0x1111
   mov bx, 0x2222
   push ax
   push bx
   pop cx
   ```

2. Open the **Stack** tab. Press F10 twice and note SP (`FFFE`).
3. Press F10. **Expect:** SP = `FFFC`, top of stack `1111`.
4. Press F10. **Expect:** SP = `FFFA`, top of stack `2222`.
5. Press F10. **Expect:** SP = `FFFC`, CX = `2222`.

- [ ] Pass  - [ ] Fail

### M8. A program that never ends (x86-16)

1. Load `x: jmp x` and press F5.
2. **Expect:** it stops by itself; the status line says it stopped after 1000000 instructions.
3. Click another tab. **Expect:** the app still responds.

- [ ] Pass  - [ ] Fail

### M9. Mistakes in the source (x86-16)

Load each line below on its own. For each, **expect** a red message saying the source could not
be assembled, and no freeze.

- [ ] `+5`
- [ ] `[bx]`
- [ ] `?`
- [ ] A sentence copied from a web page, with curly quotes “like this”

- [ ] Pass  - [ ] Fail

### M10. Samples, save and open

For each CPU:

| CPU | F5 prints in **Program output** | Save, Reset, Open gives the same source |
| --- | --- | --- |
| x86-16 | [ ] `Hello, world!` | [ ] |
| x86-32 | [ ] | [ ] |
| x86-64 | [ ] | [ ] |
| ARM32 | [ ] | [ ] |
| Thumb | [ ] | [ ] |
| ARM64 | [ ] | [ ] |

For each row: pick the CPU, press **Example**, press F5, then Ctrl+S (save as `test.asm`), Ctrl+Shift+F5,
Ctrl+O (open `test.asm`).

- [ ] Pass  - [ ] Fail

### M11. Breakpoints (x86-16)

1. Load the program from M7.
2. Double-click the third line in **Code**. **Expect:** a dot beside it.
3. Press F5. **Expect:** the status line says it stopped at a breakpoint; the arrow is on that line.
4. Double-click the line again. **Expect:** the dot goes away.
5. Select another line and press F9 twice. **Expect:** the dot appears, then goes away.

- [ ] Pass  - [ ] Fail

### M30. Speed

1. Pick **x86-64** and load `x: inc rax` and, on the next line, `jmp x`.
2. Hold F10 for five seconds. **Expect:** all panels keep up, with no lag after you let go.

- [ ] Pass  - [ ] Fail

### M34. A program that prints forever (x86-16)

1. Load:

   ```asm
   mov dl, 65
   mov ah, 2
   x:
   int 0x21
   jmp x
   ```

2. Press F5. If the status line says it stopped after 1000000 instructions, press F5 again,
   until it says the program printed more than 1024 KB of text (about three presses).
3. **Expect:** **Program output** is full of `A`, and the app keeps working.

- [ ] Pass  - [ ] Fail

## Report your results

Open an issue at <https://github.com/jabirbinabdullah/cpu-lab/issues> titled
`Debugger test: <your Windows version>`, and include:

- date, PC, Windows version and CPU Lab version;
- the tests you did, each Pass or Fail;
- for each Fail: the step number, what you expected, what you saw, and a screenshot
  (Windows+Shift+S).

A partial report is welcome.
