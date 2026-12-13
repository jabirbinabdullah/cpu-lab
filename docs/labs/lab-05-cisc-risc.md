<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Lab 5: CISC and RISC side by side

**Goal:** write the same small program for x86-64 (CISC) and ARM64 (RISC), and compare how the
instructions are encoded and how the flags work.

**Before you start:** Debugger page.

## Part A. x86-64

In **CPU to simulate** pick **x86 64-bit**. In the DEBUG console type (end with an empty line):

```text
A
mov rax, 5
mov rbx, 3
add rax, rbx
mov rcx, [rsp+8]
nop
```

Then type `U 100000 L 5`.

| Instruction | Bytes | Size |
| --- | --- | --- |
| mov rax, 5 | | |
| mov rbx, 3 | | |
| add rax, rbx | | |
| mov rcx, [rsp+8] | | |
| nop | | |
| **Total** | | |

## Part B. ARM64

Pick **ARM64**. Type:

```text
A
mov x0, #5
mov x1, #3
add x0, x0, x1
ldr x2, [sp, #8]
nop
```

Then type `U 100000 L 5`.

| Instruction | Bytes | Size |
| --- | --- | --- |
| mov x0, #5 | | |
| mov x1, #3 | | |
| add x0, x0, x1 | | |
| ldr x2, [sp, #8] | | |
| nop | | |
| **Total** | | |

1. Which CPU uses the same size for every instruction? Which uses different sizes?
2. ARM64 `add` names three registers; x86 `add` names two. Where does x86 put the answer?
3. x86 `mov rcx, [rsp+8]` reads memory. ARM64 needs a special instruction for that. Which one?
   Why do RISC CPUs keep memory access in separate load and store instructions?

## Part C. Instruction encoding

Go back to **x86 64-bit**, press **Reset**, and type in the **Source** box:
`mov rcx, [rsp+8]`. Press **Assemble** and look at **Instruction encoding**.

4. Name each part (REX prefix, opcode, ModRM, SIB, displacement) and its byte.
5. Do the same for `ldr x2, [sp, #8]` on ARM64. How does CPU Lab show it? Why does a RISC
   instruction need no prefix or ModRM byte?

## Part D. Flags

6. On x86 64-bit, assemble `mov rax, -1` and `add rax, 1` in the Source box and step twice.
   Which flags are on?
7. On ARM64, assemble `mov x0, #-1` and `adds x0, x0, #1` and step twice. Which flags (N, Z, C,
   V) are on? Now change `adds` to `add`. Do the flags change? What does the `s` mean?
