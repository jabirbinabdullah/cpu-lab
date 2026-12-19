<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Studying microprocessor architecture with a tool like CPU Lab

Research notes, 19 December 2026. Input for the roadmap; nothing here is adopted until approved.
Paper claims come from search-result abstracts, not full texts.

## 1. What can be studied, and how

| Topic | Student activity in this kind of app | CPU Lab 1.0 |
|---|---|---|
| Registers, flags, number representation | Predict a result, step, compare | Debugger (no prediction check) |
| Memory, addressing modes, stack | Trace data between registers and memory | Debugger |
| Instruction encoding, CISC vs RISC | Compare bytes across instruction sets | Anatomy panel, lab 5 |
| Program files | Read headers and sections | File Inspector |
| Pipeline, hazards, prediction, cache, out-of-order | Change one setting, measure the effect | Inside the CPU (few settings on screen) |
| Input/output, interrupts, DMA | Drive virtual devices; polling vs interrupts | Not available |

## 2. What the evidence says

- Difficulties: data movement between registers and memory, addressing modes, tracing execution
  [Zainal 2026](https://consensus.app/papers/details/w:8d35a26d-9226-4db9-b790-770a6b0758e5/);
  two's complement and overflow, even after passing the course
  [Herman 2011](https://consensus.app/papers/details/w:1c1c8829-5949-43a8-a331-f02a148ebe9e/);
  caches [Mahmood 2021](https://consensus.app/papers/details/w:733e7e54-e1f7-4ace-a2b8-575f786a14db/).
- Simulators are mostly reported as helpful, often from student opinion only
  [Radivojević 2018](https://consensus.app/papers/details/w:d36dbb87-1891-4aa1-85dd-84796635ddcf/).
  One study found no significant difference in learning from a hardware trainer
  [Topaloğlu 2018](https://consensus.app/papers/details/w:34fac111-685f-4e64-b71e-550a67fdf83e/),
  and architecture students can still score poorly at course end
  [Porter 2013](https://consensus.app/papers/details/w:ddecc79a-ba13-4f16-a46a-3522a708ff8d/).
- Active engagement with a visualisation beats watching it (Naps et al. 2002 engagement taxonomy
  and later work; seen only through [secondary sources](https://www.scitepress.org/Papers/2009/18251/pdf/index.html)).
- I/O and interrupts: simulators with virtual devices are used to teach them
  [Topaloglu 2010](https://consensus.app/papers/details/w:73473942-ba3e-4af6-b02f-a09619a0acde/),
  [Soe Than 2007](https://consensus.app/papers/details/w:da79ada8-1f66-43a8-909d-9355e4602017/).

## 3. Other tools

- [Ripes](https://github.com/mortbopet/ripes): RISC-V, visual datapath, configurable caches, memory-mapped I/O.
- [CPUlator](https://ecse324.ece.mcgill.ca/simulator/doc/): browser; Nios II, ARMv7, MIPS with I/O devices.
- emu8086: 8086 with interrupts and I/O ports.
- CPU Lab's difference: real x86 and ARM, offline, DEBUG-style console, file inspector.

## 4. Indonesian course plans

Polytechnic course plans found online (for example
[Polmed](https://ce.polmed.ac.id/wp-content/uploads/sites/19/2023/03/CEMKK21402-Mikroprosesor.pdf))
cover memory and I/O interfacing, interrupts and DMA with 8085/8086. None found covering ARM.
The lecturer's own course plan has not been checked.

## 5. What the code already has (checked 19 December 2026)

- Cache: size, line size, ways, LRU/FIFO/random, write policy are engine settings; the screen offers little of it.
- Out-of-order: width, reorder buffer size, latencies, renaming are engine settings.
- Branch prediction: gshare and table size exist in the engine.
- Inside the CPU runs its own teaching RISC programs, not the program from the Debugger (F-UA1 text says otherwise).
- DOS services: INT 20h, INT 21h AH=02/09/30/4C, INT 3. No keyboard input, ports, devices or hardware interrupts.
- Unicorn can hook IN/OUT and map MMIO; its header shows no call to inject an interrupt, so CPU Lab would have to do that itself.
