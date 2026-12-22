<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Lab 2: Flags

**Goal:** see when the carry, zero, sign, overflow, auxiliary-carry and parity flags change, and
understand the difference between carry (unsigned) and overflow (signed).

**Before you start:** Debugger, CPU **x86 16-bit**, DEBUG console.

The flags line in DEBUG uses two letters for each flag:

| Flag | Off | On |
| --- | --- | --- |
| Overflow | NV | OV |
| Sign | PL | NG |
| Zero | NZ | ZR |
| Auxiliary carry | NA | AC |
| Parity | PO | PE |
| Carry | NC | CY |

## Part A. Program

```text
A 100
MOV AL,FF
ADD AL,1
MOV AL,7F
ADD AL,1
SUB AL,81
NOP
```

(End with an empty line.) Type `T` five times. After each `T`, write down AL (the low two
digits of AX) and the flags:

| After | Instruction | AL | OV/NV | NG/PL | ZR/NZ | AC/NA | PE/PO | CY/NC |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | MOV AL,FF | | | | | | | |
| 2 | ADD AL,1 | | | | | | | |
| 3 | MOV AL,7F | | | | | | | |
| 4 | ADD AL,1 | | | | | | | |
| 5 | SUB AL,81 | | | | | | | |

## Part B. Predict before you step

Do Part A again, but guess first. Press **Assemble** with the program from **Extra** below, then
open the **Predict, then step** tab under the code. Before each step, pick CF (carry), type
what you expect (`CY` or `NC`, or `1` or `0`) and press **Step and check**. Then do it again
with ZF (`ZR` or `NZ`) and OF (`OV` or `NV`), pressing **Reset** before each round. Write your
score for each flag:

| Flag | Score |
| --- | --- |
| CF | |
| ZF | |
| OF | |

## Questions

1. After step 2, AL is 00. Why is the carry flag on? Why is the zero flag on?
2. After step 3, did `MOV` change any flag? What does that tell you about MOV?
3. After step 4, 7F + 1 = 80. As unsigned numbers this is 127 + 1 = 128. As signed numbers
   it is +127 + 1 = -128. Which flag shows that the signed answer is wrong?
4. After step 5, 80 - 81 = FF. Explain the carry flag (borrow) and the sign flag.
5. Parity counts the 1 bits in the low byte of the result. Count the 1 bits in 80 and in FF.
   Do they match PO and PE?
6. Type `BACK` until IP is 0104. Change the instruction there so that the next `ADD AL,1` sets
   the carry flag but not the overflow flag. (Hint: type `A 104`, one new instruction of the
   same size, then an empty line. Then type `T` twice.)

## Extra: the Debugger panels

Do the same program in the **Source** box at the top (write `0FFh`, `7Fh` and `81h`, because the
Source box reads numbers as decimal), press **Assemble** and **Step**. Point at each flag in the
**Flags** panel to read its full name.

When you have answered the questions, press **Reset**, open the **Explain** tab under the code
and step through the program once more. After each step it says why each flag changed, with
the numbers. Compare its reasons with your answers to questions 1 to 4.
