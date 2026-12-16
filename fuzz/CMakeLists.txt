# SPDX-License-Identifier: GPL-2.0-only
# Robustness targets (see Targets.hpp). The ctest version always builds with the tests; the
# libFuzzer executables need Clang and -DCPULAB_FUZZ=ON.
add_library(cpulab_fuzz_targets STATIC Targets.cpp)
target_link_libraries(cpulab_fuzz_targets PUBLIC cpulab::viewmodel)
cpulab_set_warnings(cpulab_fuzz_targets)

if(CPULAB_BUILD_TESTS)
  find_package(GTest CONFIG REQUIRED)
  include(GoogleTest)
  add_executable(cpulab_robustness_tests RobustnessTests.cpp)
  target_link_libraries(cpulab_robustness_tests PRIVATE cpulab_fuzz_targets GTest::gtest_main)
  cpulab_set_warnings(cpulab_robustness_tests)
  gtest_discover_tests(cpulab_robustness_tests DISCOVERY_TIMEOUT 60 PROPERTIES TIMEOUT 600)
endif()

if(CPULAB_FUZZ)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "CPULAB_FUZZ needs Clang (libFuzzer)")
  endif()
  foreach(target IN ITEMS Inspector Disassembler Assembler Console Debugger InsideCpu Parsers)
    string(TOLOWER ${target} name)
    add_executable(fuzz_${name} FuzzMain.cpp)
    target_compile_definitions(fuzz_${name} PRIVATE CPULAB_FUZZ_TARGET=fuzz${target})
    target_link_libraries(fuzz_${name} PRIVATE cpulab_fuzz_targets)
    target_compile_options(fuzz_${name} PRIVATE -fsanitize=fuzzer)
    target_link_options(fuzz_${name} PRIVATE -fsanitize=fuzzer)
  endforeach()
endif()
