<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Lab 1: Registers and the DEBUG console

**Goal:** use the DEBUG console to write a small program, run it one instruction at a time, and
watch the registers change.

**Before you start:** open CPU Lab, go to **Debugger**, and in **CPU to simulate** pick
**x86 16-bit**. Click in the **DEBUG console** box at the bottom. Every number you type there is
hexadecimal.

## Part A. Look at the registers

Type `R` and press Enter.

1. Write down the starting values:

   | AX | BX | CX | DX | SP | IP | CS |
   | --- | --- | --- | --- | --- | --- | --- |
   | | | | | | | |

2. The last line shows the instruction at CS:IP. What is its address?

## Part B. Write a program

Type these lines. Press Enter after each one, and press Enter on an empty line at the end.

```text
A 100
MOV AX,1234
MOV BX,5
ADD AX,BX
MOV CX,AX
NOP
```

Then type `U 100 L 5` to see the program.

3. Fill in the bytes of each instruction:

   | Address | Instruction | Bytes | How many bytes |
   | --- | --- | --- | --- |
   | 0100 | MOV AX,1234 | | |
   | | MOV BX,5 | | |
   | | ADD AX,BX | | |
   | | MOV CX,AX | | |
   | | NOP | | |

4. Look at the bytes of `MOV AX,1234`. In which order are the two bytes of 1234 stored? What is
   this order called?

## Part C. Run it one step at a time

Type `T` (trace) four times. After each `T`, write down:

| After | AX | BX | CX | IP | Flags line |
| --- | --- | --- | --- | --- | --- |
| 1st T | | | | | |
| 2nd T | | | | | |
| 3rd T | | | | | |
| 4th T | | | | | |

5. By how much does IP grow after each step? Why is it not always the same?
6. Which part of the flags line changed after `ADD AX,BX`?

## Part D. Undo and change

7. Type `BACK`. Which register changed back, and what is IP now?
8. Type `R AX`. At the `:` prompt type `FFFF` and press Enter. Type `R` again. What is AX now?

## Questions

9. Why does `U` show `MOV BX,5` and not `MOV BX,0005`?
10. A program starts at offset 0100. Write down two reasons why DOS `.COM` programs started there.
