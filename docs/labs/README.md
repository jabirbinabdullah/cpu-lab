<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab lab sheets for Sistem Mikroprosesor

Seven lab sheets, each for one session of about 90 minutes. Students work in pairs on a lab PC
with CPU Lab installed. Each sheet says what to type, has tables to fill in, and ends with
questions. Every expected value was checked in CPU Lab's DEBUG console or Inside the CPU models
(version 1.0.0).

| Lab | Topic | CPU Lab page |
| --- | --- | --- |
| [1](lab-01-registers.md) | Registers and the DEBUG console | Debugger |
| [2](lab-02-flags.md) | Flags: carry, zero, sign, overflow, parity | Debugger |
| [3](lab-03-memory-stack.md) | Memory and the stack | Debugger |
| [4](lab-04-loops.md) | Jumps and loops | Debugger |
| [5](lab-05-cisc-risc.md) | CISC and RISC: x86-64 and ARM64 side by side | Debugger |
| [6](lab-06-file-inspector.md) | What is inside a program file (MZ and PE) | File Inspector, CPU Info |
| [7](lab-07-inside-the-cpu.md) | Pipeline, out-of-order, branch prediction, cache | Inside the CPU |

The answer key is kept by the lecturer, outside this repository, so students cannot read it
here.

Tips for the lecturer:

- Labs 1 to 4 use DEBUG commands, so older DEBUG.COM worksheets can be used beside them.
- `BACK` undoes a step. Encourage students to step back and look again instead of starting over.
- In the DEBUG console every number is hexadecimal. In the Source box, numbers are decimal unless
  written as `0x1F` or `1Fh`.
- To print a sheet, open it on GitHub and use the browser's Print, or convert it with pandoc.
