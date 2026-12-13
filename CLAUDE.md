# CPU Lab: notes for coding agents

- C++20, CMake 3.25+, Ninja. Warnings are errors (`cmake/CpuLabWarnings.cmake`).
- Engines: Capstone 5.0.9, Keystone 0.9.2 (with `vcpkg-overlay/keystone/0100-fix-default-radix.patch`), Unicorn 2.1.4.
- Linux deps: `scripts/build-deps-linux.sh <src-dir> <prefix>`, then configure with `-DCMAKE_PREFIX_PATH=<prefix>`.
- Windows deps: vcpkg manifest (`vcpkg.json`) with the overlay in `vcpkg-configuration.json`.
- Build: `cmake --build build`. Test: `ctest --test-dir build --output-on-failure`.
- Memory checks: configure a second tree with `-DCMAKE_BUILD_TYPE=Debug -DCPULAB_SANITIZE=ON`.
- Format before committing: `git ls-files '*.cpp' '*.hpp' | xargs clang-format -i`.
- Layers: `core` (no OS calls) <- `inspect` <- `platform` (OS calls only here) <- app (WinUI 3, Phase 4).
- Unicorn cannot run AVX/AVX2/AVX-512; keep those decode-only and say so in the UI.
- Every requirement has an ID in `docs/01-requirements.md`; name it in tests and commit messages.
