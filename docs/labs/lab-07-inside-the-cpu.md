<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Lab 7: Inside the CPU

**Goal:** see how a pipeline, out-of-order execution, branch prediction and a cache make a CPU
faster, using CPU Lab's teaching models.

**Before you start:** open **Inside the CPU**. Every tab uses the same example program: it loads
two numbers from memory, adds and multiplies, and goes round a loop four times. Press
**Example program** if you changed it. These are simplified models, not an exact copy of a real
processor.

## Part A. Pipeline

1. On **Pipeline**, press **Next cycle** (F10) a few times. Name the five stages.
2. Press **Show all**. How many cycles does the whole run take, and how many stall cycles?
3. Turn **Forwarding** off and press **Show all**. How many cycles and stall cycles now?
4. Find the `add r1, r1, r3` right after `lw r1, 0(r2)`. Why must it wait even with forwarding?
5. Turn forwarding on again and pick **Guess branches not taken**. How many cycles are lost to
   wrong guesses? Which instructions are struck through, and why?

| Setting | Total cycles | Stall cycles | Cycles lost to wrong guesses |
| --- | --- | --- | --- |
| Forwarding on, every branch guessed right | | | |
| Forwarding off, every branch guessed right | | | |
| Forwarding on, guess not taken | | | |

## Part B. Out-of-order

6. On **Out-of-order**, press **Show all** with **Out of order**, then with
   **Program order only**. Fill in:

   | Mode | Cycles | Instructions per cycle |
   | --- | --- | --- |
   | Out of order | | |
   | Program order only | | |

7. Instructions finish out of order. In which order are they retired (committed)? Why must it
   be that order?
8. What does the **renamed** column show? Why does renaming help?

## Part C. Branch prediction

9. On **Branch prediction**, step through each predictor to the end:

   | Predictor | Right | Wrong | Cycles lost |
   | --- | --- | --- | --- |
   | Always not taken | | | |
   | 1-bit | | | |
   | 2-bit counter | | | |

10. Change the loop to run 10 times: under **Change the program**, change `addi r5, r0, 4` to
    `addi r5, r0, 10` and press **Use this program**. Fill in the table again. Which predictor
    does worst with a longer loop, and why?
11. In this program the 1-bit and 2-bit predictors give the same result. Describe a program
    where the 2-bit counter is better.

## Part D. Cache

12. On **Cache**, step through the nine example reads with **Direct-mapped**. Write hit or miss
    for each:

    | Read | 1000 | 1004 | 1008 | 100C | 1010 | 1040 | 1000 | 1044 | 1004 |
    | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
    | Direct-mapped | | | | | | | | | |
    | 2-way | | | | | | | | | |

13. What is the hit rate for each? Why does 1000 miss the second time with direct-mapped?
14. For the read of 1040, write down the tag, set and byte-in-line. How are they cut out of the
    address?

## Part E. Settings, presets and compare runs (since CPU Lab 1.2)

Press **Example program** and **Example reads** first. Then open **More settings and presets**
under the step buttons.

15. Press **Compare the two presets**. CPU Lab opens **Compare runs**. Fill in:

    | Measure | Simple 5-stage RISC (run A) | Modern out-of-order core (run B) |
    | --- | --- | --- |
    | Pipeline: total cycles | | |
    | Out of order: total cycles | | |
    | Branch prediction: cycles lost | | |
    | Cache: hits | | |

16. Press **Modern out-of-order core**, then **Keep these settings as run A**. On
    **Out-of-order**, change **Instructions per cycle** to 1. Open **Compare runs**. How many
    more cycles does run B need? Change it back to 4 and set **Execution units** to
    **1 of each kind**. Which instructions now have to wait for a free unit?
17. On **Branch prediction**, pick the **2-bit counter** and set **Branch target buffer** to
    **None**, then to **16 entries**. Write down the cycles lost each time. Why does a right
    guess of "taken" still cost a cycle without a branch target buffer?
18. On **Cache**, set **Ways** to **Fully associative**. How many hits now, and why? Then type
    the reads `w1000 1004 w1040 1000` and press **Use these reads**. Compare **Write-back** and
    **Write-through**: how many lines are written back with each, and what happens on a write
    miss?
