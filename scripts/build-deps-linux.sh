#!/usr/bin/env bash
# Builds the open-source engines from their git sources into a local folder.
# Use this when vcpkg cannot download source archives (for example behind a strict proxy).
# Usage: scripts/build-deps-linux.sh <work-dir> <install-prefix>
set -euo pipefail
WORK="${1:?work dir}"
PREFIX="${2:?install prefix}"
JOBS="$(nproc)"
mkdir -p "$WORK" "$PREFIX"

fetch() { # name url tag
  if [ ! -d "$WORK/$1" ]; then git clone --depth 1 --branch "$3" "$2" "$WORK/$1"; fi
}

fetch capstone   https://github.com/capstone-engine/capstone 5.0.9
fetch unicorn    https://github.com/unicorn-engine/unicorn   2.1.4
fetch keystone   https://github.com/keystone-engine/keystone 0.9.2
fetch googletest https://github.com/google/googletest        v1.18.0

# CPU Lab carries two Keystone 0.9.2 fixes: decimal numbers were read as hex after any option
# call (0100), and some bad input made the assembler loop forever (0110).
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
for patch in 0100-fix-default-radix.patch 0110-stop-at-first-parse-error.patch; do
  file="$SCRIPT_DIR/../vcpkg-overlay/keystone/$patch"
  if ! git -C "$WORK/keystone" apply --reverse --check "$file" 2>/dev/null; then
    git -C "$WORK/keystone" apply "$file"
  fi
done

cmake -S "$WORK/capstone" -B "$WORK/capstone/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCAPSTONE_BUILD_TESTS=OFF -DCAPSTONE_BUILD_CSTOOL=OFF \
  -DCAPSTONE_ARCHITECTURE_DEFAULT=OFF -DCAPSTONE_X86_SUPPORT=ON -DCAPSTONE_ARM_SUPPORT=ON \
  -DCAPSTONE_ARM64_SUPPORT=ON -DBUILD_SHARED_LIBS=OFF
cmake --build "$WORK/capstone/build" -j"$JOBS" && cmake --install "$WORK/capstone/build"

cmake -S "$WORK/unicorn" -B "$WORK/unicorn/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" -DUNICORN_BUILD_TESTS=OFF -DUNICORN_ARCH="x86;arm;aarch64"
cmake --build "$WORK/unicorn/build" -j"$JOBS" && cmake --install "$WORK/unicorn/build"

cmake -S "$WORK/keystone" -B "$WORK/keystone/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" -DBUILD_LIBS_ONLY=ON -DLLVM_TARGETS_TO_BUILD="X86;ARM;AArch64" \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build "$WORK/keystone/build" -j"$JOBS" && cmake --install "$WORK/keystone/build"

cmake -S "$WORK/googletest" -B "$WORK/googletest/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PREFIX"
cmake --build "$WORK/googletest/build" -j"$JOBS" && cmake --install "$WORK/googletest/build"
echo "Engines installed in $PREFIX"
