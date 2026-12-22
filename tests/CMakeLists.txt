# SPDX-License-Identifier: GPL-2.0-only
find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

add_executable(cpulab_tests
  core/AcceptanceTests.cpp
  core/MachineTests.cpp
  core/AssemblerTests.cpp
  core/DebugConsoleTests.cpp
  core/NumberToolsTests.cpp
  microarch/MicroarchTests.cpp
)
target_link_libraries(cpulab_tests PRIVATE cpulab::core GTest::gtest_main)
cpulab_set_warnings(cpulab_tests)
gtest_discover_tests(cpulab_tests)

add_executable(cpulab_inspect_tests inspect/InspectTests.cpp)
target_link_libraries(cpulab_inspect_tests PRIVATE cpulab::inspect GTest::gtest_main)
cpulab_set_warnings(cpulab_inspect_tests)
gtest_discover_tests(cpulab_inspect_tests)

add_executable(cpulab_platform_tests platform/CpuInfoTests.cpp)
target_link_libraries(cpulab_platform_tests PRIVATE cpulab::platform GTest::gtest_main)
cpulab_set_warnings(cpulab_platform_tests)
gtest_discover_tests(cpulab_platform_tests)

add_executable(cpulab_viewmodel_tests viewmodel/ViewModelTests.cpp viewmodel/InsideCpuViewModelTests.cpp
  viewmodel/PresentationTests.cpp viewmodel/PredictTests.cpp
  viewmodel/SessionTests.cpp viewmodel/ExplainTests.cpp)
target_link_libraries(cpulab_viewmodel_tests PRIVATE cpulab::viewmodel GTest::gtest_main)
cpulab_set_warnings(cpulab_viewmodel_tests)
gtest_discover_tests(cpulab_viewmodel_tests)

# The cpulab-debug command-line tool, run end to end.
add_test(NAME cpulab_debug_tool
         COMMAND ${CMAKE_COMMAND} -DTOOL=$<TARGET_FILE:cpulab-debug>
                 -DWORK=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/RunDebugTool.cmake)
