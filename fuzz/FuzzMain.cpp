// SPDX-License-Identifier: GPL-2.0-only
// libFuzzer entry point. CMake builds one executable per target with CPULAB_FUZZ_TARGET set to the
// target's function, for example: build-fuzz/fuzz/fuzz_inspector -max_total_time=60
#include "Targets.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    cpulab::fuzz::CPULAB_FUZZ_TARGET(cpulab::fuzz::Input(data, size));
    return 0;
}
