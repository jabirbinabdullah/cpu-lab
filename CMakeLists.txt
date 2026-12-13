cmake_minimum_required(VERSION 3.25)
project(cpu_lab VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CPULAB_BUILD_TESTS "Build the unit tests" ON)
option(CPULAB_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)
option(CPULAB_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)

if(CPULAB_SANITIZE)
  if(MSVC)
    add_compile_options(/fsanitize=address)
  else()
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
    add_link_options(-fsanitize=address,undefined)
  endif()
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CpuLabWarnings)
include(CpuLabEngines)

add_subdirectory(core)
add_subdirectory(inspect)
add_subdirectory(platform)
add_subdirectory(tools)

if(CPULAB_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
