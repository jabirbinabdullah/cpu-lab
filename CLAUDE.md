# CPU Lab: notes for coding agents

- C++20, CMake 3.25+, Ninja. Warnings are errors (`cmake/CpuLabWarnings.cmake`).
- Engines: Capstone 5.0.9, Keystone 0.9.2 (with `vcpkg-overlay/keystone/0100-fix-default-radix.patch` and `0110-stop-at-first-parse-error.patch`; without 0110 Keystone loops forever on some bad input). When you add a Keystone patch, list it in the overlay `portfile.cmake`, bump `port-version` in its `vcpkg.json`, and add it to `scripts/build-deps-linux.sh`, Unicorn 2.1.4.
- Linux deps: `scripts/build-deps-linux.sh <src-dir> <prefix>`, then configure with `-DCMAKE_PREFIX_PATH=<prefix>`.
- Windows deps: vcpkg manifest (`vcpkg.json`) with the overlay in `vcpkg-configuration.json`.
- Build: `cmake --build build`. Test: `ctest --test-dir build --output-on-failure`.
- Memory checks: configure a second tree with `-DCMAKE_BUILD_TYPE=Debug -DCPULAB_SANITIZE=ON`.
- Robustness: `fuzz/RobustnessTests.cpp` runs every target in `fuzz/Targets.cpp` under ctest; `CPULAB_ROBUSTNESS_ITERATIONS` sets the count (default 300), `CPULAB_ROBUSTNESS_TRACE=1` prints each input. A new screen or parser gets a target there.
- Coverage: `-DCPULAB_COVERAGE=ON`, then gcovr. Fuzzing: Clang with `-DCPULAB_FUZZ=ON -DCPULAB_BUILD_TESTS=OFF` builds `fuzz_*` libFuzzer binaries.
- Manual tests for the app: `docs/06-manual-tests.md` (M1 to M30); update it when a page changes.
- Teaching models (`core/microarch`) keep 64-bit register arithmetic wrapping (`wrapAdd` and friends); signed overflow is undefined behaviour.
- Format before committing: `git ls-files '*.cpp' '*.hpp' '*.h' | xargs clang-format -i`. In `app/CpuLab` includes are not sorted: `pch.h` stays first in every .cpp.
- Layers: `core` (no OS calls) <- `inspect` <- `platform` (OS calls only here) <- `viewmodel` (screen data, no UI code, tested) <- `app/CpuLab` (WinUI 3).
- App: C++/WinRT, WinUI 3, Windows App SDK 2.7.2 component packages (packages.config), unpackaged and self-contained, x64 only. It links the libraries that `scripts/build-app-deps.ps1` installs into `out/deps/x64/<Config>`. It cannot be built on Linux; keep logic in `viewmodel` so it is tested.
- WinUI code: colours come from styles in `App.xaml` (theme resources), never hard-coded; write `Microsoft::UI::Xaml::Visibility` in full inside pages; fire_and_forget handlers start with `get_strong()`. Inside the CPU (`InsideCpuViewModel`) uses the teaching RISC syntax r0..r31 from `core/microarch`; the page only draws what the view model gives it.
- Unicorn cannot run AVX/AVX2/AVX-512; keep those decode-only and say so in the UI.
- Every requirement has an ID in `docs/01-requirements.md`; name it in tests and commit messages.
