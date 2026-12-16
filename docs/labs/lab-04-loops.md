<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Lab 4: Jumps and loops

**Goal:** build a loop with `LOOP`, step through it, and compare `T` (trace) with `P` (proceed)
and `G` (go).

**Before you start:** Debugger, CPU **x86 16-bit**, DEBUG console.

## Part A. A counting loop

This program adds 5 + 4 + 3 + 2 + 1 into AX:

```text
A 100
MOV CX,5
MOV AX,0
ADD AX,CX
LOOP 106
NOP
```

Type `U 100 L 5`.

1. At which address does `ADD AX,CX` start? Why does `LOOP` jump to that address?
2. Write down the bytes of `LOOP 106`. The second byte is how far the jump goes, counted from
   the next instruction. Is it forward or backward, and by how many bytes?

## Part B. Trace through the loop

Type `T` and fill in the table until the `NOP` is next.

| Step | Next instruction | AX | CX |
| --- | --- | --- | --- |
| 1 | | | |
| 2 | | | |
| 3 | | | |
| ... | | | |

3. How many `T` steps did the whole program take before the `NOP`?
4. What does `LOOP` do to CX each time? When does it stop jumping?
5. What is AX at the end, in hex and in decimal?

## Part C. Proceed and go

Type `BACK` until IP is 0100 again (or press **Reset** and assemble again).

6. Type `P` four times. Which `P` ran the whole loop in one step? What are AX and CX after it?
7. Reset again. Type `G 10A`. What does `G 10A` do?

## Part D. Change the program

8. Change the program to add 10 + 9 + ... + 1 (decimal). Which instruction do you change, and
   to what? What is AX at the end?
9. Replace `LOOP 106` with two instructions that do the same job, using `DEC CX` and `JNZ`.
   Is your version longer or shorter in bytes?
