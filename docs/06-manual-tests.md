# CPU Lab: Manual Tests (Phases 6 to 8)

These steps check the Windows app by hand, on a real Windows 10 or 11 PC. The automated tests
(`ctest`) already check the engines, the file reader and every page's data. These manual steps
check what only a person at the screen can see: the pages, the keyboard, the screen reader and
the projector.

How to use this sheet:

- Install CPU Lab with its installer (`docs/08-release.md`, parts 3 and 4) and start it from
  the Start menu. Sections 1 to 5 can also be run from a Visual Studio build (part 2).
- Do each test in order. Write **Pass**, **Fail** or **Not built** in the Result column.
- For a Fail, write down what you saw. A screenshot helps.

Each test names its requirement ID from `docs/01-requirements.md`, and its acceptance check
number (A1 to A13) where it has one.

## 1. Debugger page

Step-by-step version for testers: [testing/debugger-checklist.md](testing/debugger-checklist.md).

| ID | Checks | Steps | Expected result | Result |
|---|---|---|---|---|
| M1 | A1, F-REG1 | 1. Open **Debugger**. 2. In **CPU to simulate**, pick x86 16-bit. 3. In the DEBUG console type `A 100`, Enter, `MOV AX,1234`, Enter, then an empty line. 4. Type `D 100 L3`. 5. Type `T`. | Step 4 shows `B8 34 12`. After step 5 the Registers panel shows AX = 1234 and IP = 0103. | |
| M2 | A2, F-REG4 | 1. Pick x86 64-bit. 2. Assemble `mov rax, -1`, `mov rbx, 1`, `add rax, rbx`. 3. Press **Step** (F10) three times. | RAX = 0000000000000000. In Flags, ZF and CF are on. Pointing at ZF shows a one-line meaning. | |
| M3 | A3, F-REG2 | 1. Pick ARM64. 2. Assemble `mov x1, #1`, `mov x2, #-1`, `adds x0, x1, x2`. 3. Step three times. | X0 = 0. Flags Z and C are on. | |
| M4 | A4, F-ANAT | 1. Pick x86 32-bit. 2. Assemble `mov eax, [esp+8]`. 3. Look at **Instruction encoding**. | Four parts: opcode 8B, ModRM 44, SIB 24, displacement 08, each with its name. | |
| M5 | A9 | In x86 16-bit, type each old DEBUG command from a lab worksheet: `R`, `R AX` then `FFFF` after the `:` prompt, `D 100`, `E 200 "Hi" 0`, `A 100`, `U 100`, `T`, `G =100 103`. Type `?` for help. | Each command answers like DEBUG.COM. The hints in **Source** and in the console box can be read to the end. A wrong command shows an error marker, never a crash. | |
| M6 | F-HIST | Step three times, then press **Back** (Shift+F11) three times. | Registers and memory go back to how they were before each step. | |
| M7 | F-STACK | Assemble `push ax`, `push bx`, `pop cx` in x86 16-bit and step through it. | The Stack panel grows by two words, then shrinks by one; SP moves each time. | |
| M8 | Q4, S3 | Assemble `x: jmp x` and press **Run** (F5). | The run stops by itself after the instruction limit, with a message. The window stays usable. | |
| M9 | Q4 | In the source box type a line that starts with `+`, `[` or `?`, or paste a line with a strange character, then press **Assemble** (Ctrl+Enter). | A clear error that names the problem. The app does not freeze (this froze the assembler before Phase 6). | |
| M10 | F-CLS5, F-CLS2 | 1. Pick each CPU in turn and press **Example**. 2. **Save** it as `test.asm`, **Reset**, then **Open** `test.asm`. | Every sample assembles and runs. The opened file matches what was saved. | |
| M11 | Breakpoints | Double-click a code line, then press **Run**. | Run stops at that line. Double-click again removes the breakpoint. | |

## 2. File Inspector page

| ID | Checks | Steps | Expected result | Result |
|---|---|---|---|---|
| M12 | A5, F-FILE2, F-FILE3 | Open `C:\Windows\System32\notepad.exe` (or drag it onto the page). | Summary shows "MZ" at offset 0, the PE header offset and the section list. **Where each part starts and ends** shows headers, sections and the end of the file. | |
| M13 | A6, F-FILE5 | In Search, type `Hello` and press **Find**, on a file that contains it. Then try `4D 5A ?? 00`. | Every match is listed with its offset. Choosing one shows its bytes. | |
| M14 | A7, Q4 | Open a damaged file: a copy of an .exe cut to 100 bytes, and a text file renamed to `.exe`. | A clear message under Summary. No crash, no freeze. | |
| M15 | F-FILE1, Q5 | Open a file of 1 GB or more (for example a disk image or a video). | It opens in under 2 seconds and scrolls with **Next page** and **Previous page**. | |
| M16 | F-FILE4, F-FILE8 | Open a PNG, a ZIP and a PDF. | The format is named. The entropy strip is mostly red for the ZIP and PNG. | |

## 3. CPU Info page

| ID | Checks | Steps | Expected result | Result |
|---|---|---|---|---|
| M17 | A8, F-CPU1, F-CPU2 | Open **CPU Info**. | The real processor name, cores and caches. AVX2 shows Yes or No, matching the PC's specifications. The last column says whether the simulator can run each feature. | |

## 4. Inside the CPU page

| ID | Checks | Steps | Expected result | Result |
|---|---|---|---|---|
| M18 | A10, F-UA1, F-UA2 | 1. Open **Inside the CPU**, tab **Pipeline**. 2. Turn **Forwarding on** off, press **Show all**. 3. Turn it on again. | Without forwarding, the `add` after `lw` waits more than one cycle (yellow cells). With forwarding, it waits exactly 1 cycle, and "What is happening" says it gets r1 by forwarding. | |
| M19 | F-UA2, F-UA5 | On **Pipeline**, pick **Guess branches not taken**. | Wrong-path instructions appear struck through and flushed after each taken branch. "Cycles lost to wrong guesses" goes up. | |
| M20 | A11, F-UA5 | Tab **Branch prediction**, pick **2-bit counter**, step to the end. | For the 4-time loop, at most 2 wrong guesses. The state boxes move one step per branch. | |
| M21 | A12, F-UA7 | Tab **Cache**. Under "Change the program or the memory reads", type these 16 reads, 4 bytes apart: `1000 1004 1008 100C 1010 1014 1018 101C 1020 1024 1028 102C 1030 1034 1038 103C`, press **Use these reads**, then **Show all**. | 4 misses and 12 hits (each 16-byte line misses once). Each read shows its tag, set and offset. | |
| M22 | A13, F-UA3 | Tab **Out-of-order**, compare **Out of order** with **Program order only**. | Out of order finishes in fewer cycles. The Retire column still counts up in program order. | |
| M23 | F-UA9 | Press **Play** (F5), then **Play** again to pause, then Shift+F10 and F10. | Plays one cycle at a time, pauses, steps back and forward. | |
| M24 | Robustness | Type a broken program (for example `beq r1`) and press **Use this program**. | A clear message in the yellow bar; the old program stays. | |

Note on M21: acceptance check A12 reads 64 bytes one byte at a time (64 reads: 4 misses and 60
hits). The page takes at most 64 reads, so either way works; the automated tests check both.

## 5. Classroom scenarios

| ID | Checks | Scenario | Expected result | Result |
|---|---|---|---|---|
| M25 | F-CLS1, F-UI2 | **Lecture on a projector.** Connect a projector (or set Windows scaling to 150%). In **Settings**, set Editor text size to 24 and try each Colours choice. Then turn on Windows high contrast (Left Alt + Left Shift + Print Screen). | Code and registers are readable from the back of the room. Every page stays readable in high contrast, with no hidden text. | |
| M26 | F-UI4, Q6 | **Keyboard only.** Unplug the mouse. Move through every page with Tab, Shift+Tab, arrows, Enter, Space, F5, Ctrl+Enter, F10, Shift+F11. | Every button and box can be reached and used. Focus is always visible. | |
| M27 | Q6 | **Screen reader.** Turn on Narrator (Ctrl + Windows + Enter). Visit each page and step once in the Debugger and in Inside the CPU. | Narrator reads each control's name, the new register values and the "What is happening" text. | |
| M28 | Q3 | **Lab PC without admin rights or internet.** Install CPU Lab once as an administrator (M36), then sign in to a student account that has no admin rights, unplug the network, and start CPU Lab from the Start menu. | It starts and every page works. | |
| M29 | Q1 | **Older lab PC.** Start CPU Lab on Windows 10 version 1809 or newer. | It starts and every page works. | |
| M30 | Q5 | **Speed.** In the Debugger, hold F10 for a few seconds. | Every panel keeps up (each step under 50 ms; no visible lag). | |
| M31 | Q5, Q2 | **Large file.** In the File Inspector, open a file of about 100 MB (for example a game or installer). While it opens, move the window and click Debugger. | The window keeps responding and shows "Opening...". The file appears after a few seconds. | |
| M32 | Q6 | **Find shortcut.** Open a file in the File Inspector and press Ctrl+F. | The Search tab opens and the search box has focus. | |
| M33 | Q6 | **Title bar in high contrast.** Turn on a Windows contrast theme while CPU Lab is open, then turn it off again. | The minimise, maximise and close buttons stay visible in both. | |
| M34 | Q4, S3 | **Runaway program.** In the Debugger, assemble a loop that prints with INT 21h AH=02 forever. Press F5, again each time it stops at the instruction limit. | It stops with "the program printed more than 1024 KB of text". The app keeps working. | |
| M35 | Q9 | **Licence files and About page.** Look in the release folder. Then open **About** at the bottom of the menu, click both contact links, and open both "Read" sections. | LICENSE, THIRD-PARTY-NOTICES.md and the source zip are in the release folder. About shows the version, the author credit (Adkhan Sholeh, Dosen Teknologi Informasi Universitas Jenderal Achmad Yani Yogyakarta), credits and licence; the links open CPU Lab's GitHub pages in the browser; the two sections show the full GPL and the notices. | |

## 6. Requirements not built yet

These "Must" or "Should" requirements from `docs/01-requirements.md` are not in the app yet, so
their manual tests are marked **Not built** for now. They are listed so nothing is forgotten.

| ID | Requirement | Priority | What exists now |
|---|---|---|---|
| F-UI1 | Dashboard with movable, resizable panels | Must | Fixed page layouts |
| F-UA4 | Out-of-order settings: issue width 1 to 4, reorder buffer size, execution units | Must | Fixed: 2 per cycle, 8 entries |
| F-UA8 | Cache settings: size, line size, any associativity, replacement rule, write policy | Must | Direct-mapped or 2-way, LRU, fixed size |
| F-UA12 | Core presets "Simple 5-stage RISC" and "Modern out-of-order core" | Must | Not yet |
| Q1 | Runs on ARM64 PCs | Must | x64 only (the Unicorn engine has no ARM64 Windows build); ARM64 PCs can run the x64 app through Windows emulation |
| F-CLS4 | Bahasa Indonesia user interface | Should | English only |
| F-REG5 | XMM/YMM and NEON registers | Should | Not shown yet |
| F-UA6, F-UA10, F-UA11 | gshare and branch target buffer, micro-ops view, compare two runs | Should | gshare exists in the engine only |
| F-UI3 | Saved layouts | Should | Not yet |
| F-CLS6, F-REG6, F-UA13 | Guided labs in the app, x87 stack, MESI | Could | Lab sheets as documents in `docs/labs/`; not inside the app |

## 7. Installer (Phase 8)

Use a lab PC (or a virtual machine) where CPU Lab and Microsoft's Windows App SDK runtime have
never been installed. GitHub runs M37, M38 (first part) and M41 on every build; the rest need a
real PC. Follow `docs/08-release.md`, part 4.

| ID | Checks | Steps | Expected result | Result |
|---|---|---|---|---|
| M36 | Q8 | Copy the installer folder **without** its `Dependencies` folder and run `Install-CpuLab.ps1` as an administrator. | It installs the certificate, then stops with a clear message that the Dependencies folder is missing. CPU Lab is not installed. | |
| M37 | Q8 | Copy the whole folder, with `Dependencies`, and run the script again. Unplug the network first. | It installs Microsoft's packages and CPU Lab without the internet, and prints that it finished. | |
| M38 | Q8, Q3 | Open the Start menu and type `CPU Lab`. Start it. Then sign in as a second, standard user and do the same. | CPU Lab is in both accounts' Start menus with its icon, and starts without asking for anything. The About page shows the version from the release folder's name. | |
| M39 | Q8 | Run the script without admin rights (a normal PowerShell window). | It stops at once with a message that it needs "Run as administrator". | |
| M40 | Q8 | Build a newer version (change the version, Part 3), and run its script on the same PC. | The new version replaces the old one. Settings made in the old version are kept. | |
| M41 | Q8 | Run the script with `-Uninstall`. | CPU Lab is gone from every account's Start menu. Microsoft's runtime stays (other apps may use it). | |
| M42 | Q8 | Double-click the `.msix` on a PC that does **not** trust the classroom certificate. | Windows refuses it and names the publisher as not trusted. This shows the package is signed. | |

## 8. Version 1.1: Classroom essentials

New tests for the features added in version 1.1 (see `docs/09-roadmap.md`). GitHub's UI
Automation test turns presentation mode on and off, makes one prediction and reads the Explain
tab on every build; it cannot judge how the screen looks, use file dialogs or check that the
words are right, so a person still does these.

| ID | Checks | Scenario | Expected result | Result |
|---|---|---|---|---|
| M43 | F-CLS1 | **Presentation mode.** Open the Debugger with a program. Press **Presentation mode: off** at the bottom of the menu. Visit every page. Then press Ctrl+Shift+P. In **Settings**, pick each **Presentation text size** and turn the switch on and off. Try light and dark colours. Close and reopen CPU Lab. | The menu item reads "on" and every page, the menu included, becomes larger; secondary text and borders become darker (light) or brighter (dark), and the background is plain. Nothing is cut off; the page scrolls where needed. Ctrl+Shift+P turns it off from any page. Each size changes the page at once. After reopening, the last choice is kept. Pop-up menus keep their normal size. | |
| M44 | F-CLS7 | **Predict, then step.** In x86 16-bit, assemble `mov al, 0FFh`, `add al, 1`, `int 20h`. Open the **Predict, then step** tab. Pick AX, type `00FF`, press **Step and check**. Pick CF, type `CY`, press Enter. Then type `hello` for AX, and `9` for CF. Press **Reset score**, then **Assemble** a changed program. Repeat once in ARM64 with a flag such as Z. | The first two guesses say "Right" and the program steps each time (Code, Registers and Flags update). The score reads "Score: 2 right out of 2." A mistyped guess shows a yellow message that says nothing was run, and IP does not move. Reset score and a new program both start the score again. A wrong guess shows a red message with both values. ARM flags take 1 or 0. | |
| M45 | F-CLS2, F-CLS3 | **Save and open a session, export as text.** In x86 16-bit, assemble `mov ax, 1234h`, `mov [0x200], ax`, `int 20h`. Set a breakpoint on the `int 20h` line and press **Step** twice. In the **...** menu press **Save session** and save `test.cpulab`. Press **Export as text** and save `test.txt`. Close CPU Lab, open it again, switch to ARM64, and **Open** `test.cpulab`. Then open `test.cpulab` in Notepad, change the value on the `register AX` line to `xyz`, save, and open it in CPU Lab again. Repeat the save and open once in ARM64 and once in ARM Thumb. | The session opens in x86 16-bit with the same source, AX = 1234, `d 200` in the DEBUG console showing 34 12, the breakpoint dot, and the same next instruction; **Step** goes on from there. The status line says the session was opened and that Back cannot go further back. `test.txt` opens in Notepad with registers, flags, the code with `>` on the next line and `*` on the breakpoint, memory, and the stack. The damaged file shows a red message naming its line number, and the program on screen stays as it was. ARM64 and Thumb sessions reopen in the same CPU and state. | |
| M46 | F-EXPL | **Explain the current instruction.** In x86 16-bit, assemble `mov al, 0FFh`, `add al, 1`, `mov bx, 200h`, `mov si, 4`, `mov [bx+si+4], al`, `int 20h`. Open the **Explain** tab and press **Step** after each line. Change the first line to `mov al, 7Fh` and step again. Then in ARM64, assemble `mov x1, #5`, `subs x0, x1, #7`, `str x1, [sp, #-16]!` and step. Press **Run** once. | Before each step the tab says in plain words what the next instruction does. After `add al, 1` it says CF is 1 because 255 + 1 = 256 is more than 255 and ZF is 1 because the result is 0; with `7Fh` it says OF is 1 because 127 + 1 = 128 is outside -128 to 127. For `mov [bx+si+4], al` it shows BX (0200) + SI (0004) + 4 = 0208, the segment sum and the byte held there. In ARM64 it says C is 0 because 5 - 7 needs a borrow, and that SP is set to the new address. After `mov` it says no flag changed. After Run it says to press Step to see why the flags changed. No line shows a word such as `explain.` | |

## 8b. Version 1.2 (part one): Inside the CPU settings, presets and compare runs

New tests for the first 1.2 feature (`docs/09-roadmap.md`, 1.2 feature 2). The numbers below are
for the example program and example reads; the view model tests check the same numbers on every
build. A person still checks the screen.

| ID | Checks | Scenario | Expected result | Result |
|---|---|---|---|---|
| M47 | F-UA4 | **Out-of-order settings.** Open **Inside the CPU**, press **Example program**, open **Out-of-order** and **More settings and presets**. Change **Instructions per cycle** to 1, 2, 3 and 4, and **Reorder buffer** to 4 and 32, pressing **Show all** each time. Then set **Execution units** to **1 of each kind** and step through. | The lists show the current values (2, 8 entries, As many as needed at first). Fewer instructions per cycle or a smaller buffer give more cycles; the reorder buffer row shows 4 or 32 slots. With 1 unit, an instruction that finds the unit busy waits a cycle and its row says it "needs a free ... unit". The text above the table changes with the settings. Moving the old **Out of order / Program order only** buttons changes the **Order** list too. | |
| M48 | F-UA6 | **gshare and the branch target buffer.** On **Branch prediction**, pick each of the five predictors and press **Show all**. Then pick **Always taken**, and set **Branch target buffer** to **None**, then **16 entries**, stepping through. | Always taken is wrong only at the loop exit (Cycles lost 2). With None, cycles lost go up to 5 and each right "taken" guess says "right, but 1 cycle lost finding the target". With 16 entries only the first jump back loses that cycle (3), and the note under the predictor explains the buffer. gshare shows four counter boxes. | |
| M49 | F-UA8 | **Cache settings and writes.** On **Cache**, press **Example reads**. Try each **Cache size**, **Line size**, **Ways** and **Replacement**, pressing **Show all**. Then type `w1000 1004 w1040 1000`, press **Use these reads**, and step through with **Write-back**, then **Write-through**. | Fully associative or 256 bytes gives 6 hits of 9; the table of lines grows or shrinks with the size. Writes show "write" in front of the address; with write-back the line shows "(changed)" and **Lines written back** reads 2 at the end; with write-through a write miss loads no line and 0 lines are written back. **What is happening** explains each write. | |
| M50 | F-UA11, F-UA12 | **Presets and compare runs.** Press **Compare the two presets**. Then press **Clear run A**, open **Compare runs**, and read it. Turn **Forwarding** off on **Pipeline**, press **Keep these settings as run A**, turn it on again, and open **Compare runs**. Try it in presentation mode and in dark colours. | The page moves to **Compare runs** and shows run A (Simple 5-stage RISC) and run B (Modern out-of-order core) with their settings, and four pairs of bars with numbers: run B has fewer pipeline cycles (40 against 44), far fewer out-of-order cycles, fewer cycles lost to branches (4 against 6) and more cache hits; each pair has a sentence such as "Run B needs 4 fewer cycles." With no run A the tab explains what to do and offers both buttons. Forwarding off against on shows run B with fewer pipeline cycles and "Both runs are the same here." for the others. The text under the preset buttons names the preset when the settings match one. Bars and text stay readable in every mode. No line shows a word such as `inside.` | |

## 9. Results

| Date | Tester | PC and Windows version | Passed | Failed | Not built | Notes |
|---|---|---|---|---|---|---|
| 2026-12-19 | Driven by UI Automation, not by a person | IBNU-ZAIDAN, Windows build 26300 | M1 to M11, M5b, M34 (build `8fab7fb`) | None on `8fab7fb`; on `2bdc49c`: M6, M34, M11 at the default window size (all fixed later) | | Debugger only. Details in the files `cpu-lab-test-results-2bdc49c.md` and `cpu-lab-test-results-8fab7fb.md` outside the repository. M30 (step speed) is judged by eye. F7 was replaced by Ctrl+Enter after the Caret Browsing prompt. |
| Recorded 2026-12-21 (tests done before this date, exact day and build not given) | The lecturer, by verbal report | Not given | Not counted per ID | None reported | | **Verbal report, not a per-test record.** The lecturer says they checked File Inspector, Inside the CPU, CPU Info, About, Settings, and window behaviour (maximise, minimise, restore, drag, resize), and all worked well. Their notes were lost in a power outage, so no ID-by-ID results exist. Sections 2 to 5 are therefore counted as done by report only. |

**Not yet tested (as of 2026-12-21):**

- M47 to M50 (version 1.2, part one), added on 2026-12-25.
- The Debugger on build `86412b9` (after Ctrl+Enter, the empty start page, console prompt, Copy to Source and the hint fixes).
- Section 7 (installer, M36 to M42) and M28 and M29: not mentioned in the lecturer's report.
