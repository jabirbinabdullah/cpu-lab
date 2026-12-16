<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Lab 3: Memory and the stack

**Goal:** write bytes and text into memory, read them back, and watch PUSH and POP move the
stack pointer.

**Before you start:** Debugger, CPU **x86 16-bit**, DEBUG console.

## Part A. Memory

Type these lines:

```text
F 200 L 10 00
E 200 48 65 6C 6C 6F
D 200 L 10
```

1. What does `F 200 L 10 00` do?
2. What text does `D` show on the right? Look up 48, 65, 6C and 6F in an ASCII table.
3. Type `E 205 '!'` and `D 200 L 10` again. What changed?
4. Type `M 200 L 6 300`, then `C 200 L 6 300`. What does `C` print when the two blocks are the
   same? Type `E 301 00` and `C 200 L 6 300` again. What does it print now?

## Part B. The stack

```text
A 100
MOV AX,1234
MOV BX,ABCD
PUSH AX
PUSH BX
POP AX
POP BX
NOP
```

Type `T` six times. After each `T`, write down:

| After | Instruction | AX | BX | SP |
| --- | --- | --- | --- | --- |
| 1 | MOV AX,1234 | | | |
| 2 | MOV BX,ABCD | | | |
| 3 | PUSH AX | | | |
| 4 | PUSH BX | | | |
| 5 | POP AX | | | |
| 6 | POP BX | | | |

5. After step 3, type `D FFF0 L 10`. At which address is 1234, and in which byte order?
6. By how much does SP change for each PUSH and each POP? Why that number?
7. At the end, AX and BX have swapped. Explain why, using the words "last in, first out".
8. Look at the **Stack** panel on the Debugger page while you step. How does it show the top of
   the stack?
