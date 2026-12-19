<!-- SPDX-License-Identifier: GPL-2.0-only -->
# CPU Lab: Audit (Phase 7)

This audit checks version 0.7.0 of CPU Lab for safety, Windows guidelines, accessibility and
licences. Each finding names its requirement ID from `docs/01-requirements.md`.

**Summary:** 13 findings, all fixed in this phase, and 6 known limits listed in section 5. After the fixes,
139 of 139 automated tests pass, also under AddressSanitizer with 3000 random inputs per
part. Line coverage is 94% (it was 93%). A one-minute fuzz run of the File Inspector,
Debugger and console found nothing.

The Windows app itself cannot be built on the Linux machine used for this work. The app
changes below follow the Windows App SDK documentation but have not been compiled yet; the
first Windows build (Phase 8) and manual tests M31 to M35 check them.

## 1. Security: opening files, the sandbox, untrusted input (Q4, S3)

CPU Lab runs code that students type and reads files they pick. Both are treated as
untrusted. The check was: can a short program or a crafted file crash the app, fill memory,
or damage a file?

| # | Finding | Before | Fix | Check |
|---|---|---|---|---|
| S-1 | A program that prints forever (6 lines of ARM64) crashed the app with an out-of-memory error. | Console text had no limit. | Console output stops at 1 MB (`MachineOptions::consoleLimit`); the run stops with "the program printed more than 1024 KB of text". | Tests `MachineLimits.ProgramThatPrintsForeverIsStopped` and `DosPrintLoopIsStoppedToo`; probe: 13 MB memory instead of a crash. |
| S-2 | One instruction (`rep stosb` over a large block) made the Back history use 356 MB. | Each step's undo record had no size limit. | A step that changes more than 32 MB of memory is not kept for Back, and the student is told so (`recordByteLimit`). | Test `RunThatChangesTooMuchMemoryCannotBeUndone`; probe: 56 MB peak. |
| S-3 | The Back history could grow without limit by size (only the step count was capped). | 10,000 steps of any size. | History also stops at 64 MB and drops the oldest steps first (`historyByteLimit`). | Test `HistoryDropsOldestStepsWhenItGrowsTooBig`. |
| S-4 | A file with one huge text run (for example 100 MB of letters) could fill memory and freeze the Strings list. | Each string was copied in full. | Shown text is cut at 1024 characters with "..."; the true length is kept (`kMaxStringText`). | Test `Strings.VeryLongRunsAreShortenedButKeepTheirLength`. |
| S-5 | Saving a program while the disk is full, or during a power cut, could leave a half-written file. | Saved straight over the old file. | Saves to a temporary file, then renames it over the old one (`ui::writeFile`). | Manual (Windows only). |
| S-6 | UTF-16 text at the very end of a file was not found. Not a safety problem, found while fixing S-4. | Off-by-one loop bound. | Fixed. | Test `Strings.Utf16TextAtTheVeryEndOfTheFileIsFound`. |

Already in place and confirmed: every file read in the File Inspector is bounds-checked;
search and string results are capped; runs stop after 1 million instructions; the sandbox has
no access to the computer's files, network or devices; settings are saved atomically.

## 2. Windows App SDK and WinUI guidelines (Q2, Q5)

| # | Finding | Fix |
|---|---|---|
| W-1 | Opening a 100 MB file blocked the window for about 2 seconds (1.4 s to read and parse, 0.6 s for the entropy chart, measured in a Release build). Windows guidance is to keep the UI thread free. | The File Inspector now reads and examines the file on a background thread and shows "Opening...". A second open while one runs is ignored. The entropy chart is computed once, at open. |
| W-2 | The Release build did not turn on Control Flow Guard, which Microsoft recommends for C++ apps. | Turned on in Phase 7, then turned off again in Phase 8 together with CET shadow stack: with either one on, Windows rejects the longjmp that Unicorn uses to leave the code it generates, and pressing Step closed the app. SDL checks stay on, and the student's program still runs only inside Unicorn's sandbox. CI's Debugger check keeps this from coming back. |
| W-3 | Version numbers disagreed (0.1.0 in CMake, 0.5.0 in the app). | All five places now say 0.7.0; `CLAUDE.md` lists them. |

Already in line with the guidelines: per-monitor DPI awareness (PerMonitorV2), long path
support, Windows 10 and 11 declared in the manifest, Mica backdrop, theme colours from
resources, and no administrator rights needed.

## 3. Accessibility (Q6)

| # | Finding | Fix |
|---|---|---|
| A-1 | The File Inspector had no keyboard shortcut to search. | Ctrl+F opens the Search tab and puts focus in the search box. |
| A-2 | The title bar's minimise, maximise and close buttons were coloured by hand in black or white, which can be wrong in a Windows contrast theme. | In a contrast theme the app now leaves these colours to Windows, and updates when the theme changes. |

Already in place and confirmed by a scan of every page: every input, button and list has a
name for screen readers (controls without a name are only containers such as tabs and scroll
areas). Pipeline cells, flags and branch predictor states show text, not only colour.
Keyboard shortcuts exist for every Debugger command (F5, Ctrl+Enter, F10, Shift+F11 and others),
Inside the CPU stepping, and opening files (Ctrl+O). Manual tests M25 to M27 and M32 to M33
check the rest with Narrator and high contrast.

## 4. Licences (Q9)

CPU Lab is GPL-2.0-only. Every engine it ships can be combined with that:

| Part | Licence | Compatible |
|---|---|---|
| Unicorn 2.1.4 (with QEMU code) | GPL-2.0 | Yes |
| Keystone 0.9.2 (with LLVM code) and CPU Lab's patches | GPL-2.0 (LLVM parts NCSA) | Yes |
| Capstone 5.0.9 | BSD-3-Clause | Yes |
| C++/WinRT | MIT | Yes |
| GoogleTest, vcpkg, libFuzzer | BSD-3, MIT, Apache-2.0 | Build and test only, not shipped |

| # | Finding | Fix |
|---|---|---|
| L-1 | The app did not carry the GPL text or the engines' notices, which the GPL (section 1) and the BSD licence ask for. | Added `THIRD-PARTY-NOTICES.md`; the build copies it and `LICENSE` next to `CpuLab.exe`; the About page shows both in full (Phase 8). |
| L-2 | 13 build and project files had no licence line. | All files now start with an SPDX line. The vcpkg Keystone port file is marked MIT, as it is based on vcpkg's. |

## 5. Known limits and open questions

These are not fixed in Phase 7. Each has a reason.

1. **Windows App SDK runtime licence (needs a decision).** The app is self-contained: it
   ships Microsoft's Windows App SDK runtime files beside `CpuLab.exe`. Those files come
   under Microsoft's licence terms, not the GPL. The GPL allows linking to parts of the
   operating system, but whether a runtime shipped inside the app folder counts is not
   clear-cut. The safest choice is framework-dependent deployment: the signed MSIX installer
   (Phase 8) installs Microsoft's runtime as a separate system package. This is an
   engineering judgement, not legal advice.
   *Phase 8: done. The MSIX package depends on Microsoft's runtime and does not contain it;
   see `docs/08-release.md`, part 6.*
2. **Source must be offered with copies.** Under GPL section 3, anyone who hands out the app
   must also offer its source. While the repository is private, give students the source
   with the app, or make the repository public before the first release.
   *Phase 8: every release folder now includes `CpuLab-<version>-source.zip`. Making the
   repository public is still the lecturer's choice.*
3. **Spectre mitigation is off.** Turning it on needs the Spectre-mitigated libraries in
   Visual Studio. The app runs only the student's own code in a sandbox, so the risk is low.
   It can be turned on in Phase 8 if the lab PCs have those libraries.
4. **Long runs in the Debugger still use the window's thread.** A full 1-million-instruction
   run takes 0.2 to 0.9 seconds, so the window can pause briefly. Moving it to a background
   thread changes how breakpoints and Stop work, so it is left for a later version.
5. **The Windows build is not verified on a Windows PC yet.** CI on GitHub cannot run while
   the account's Actions budget is used up. The Phase 8 build and the manual tests cover this.
   *Phase 8: still open. `scripts/package-msix.ps1` builds and checks the installer in one
   command on the lecturer's PC; CI runs the same script once its budget allows.*
6. **Requirements not built yet** are listed in `docs/06-manual-tests.md`, section 6.

## 6. How the checks were run

- Build and tests: `cmake --build build && ctest --test-dir build` (139 tests).
- Memory checks: the same tests built with `-DCPULAB_SANITIZE=ON` and
  `CPULAB_ROBUSTNESS_ITERATIONS=3000`.
- Coverage: `-DCPULAB_COVERAGE=ON`, then gcovr: 94.0% of lines, 96.9% of functions, 60.6% of
  branches in `core`, `inspect`, `platform` and `viewmodel`.
- Fuzzing: `fuzz_inspector`, `fuzz_debugger` and `fuzz_console`, 60 seconds each, no crash.
- Memory probes: small programs that print, store and fill memory in a loop, measured for peak
  memory before and after the fixes.
- Accessibility: a scan of every XAML page for controls without a screen-reader name, plus a
  read of the code that draws the Inside the CPU page.
