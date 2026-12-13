find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

add_executable(cpulab_tests
  core/AcceptanceTests.cpp
  core/MachineTests.cpp
  core/AssemblerTests.cpp
  core/DebugConsoleTests.cpp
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
