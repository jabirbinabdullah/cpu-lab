# SPDX-License-Identifier: GPL-2.0-only
cmake_minimum_required(VERSION 3.25)
project(cpu_lab VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CPULAB_BUILD_TESTS "Build the unit tests" ON)
option(CPULAB_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)
option(CPULAB_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)
option(CPULAB_COVERAGE "Build with code coverage counters (GCC/Clang, for gcovr)" OFF)
option(CPULAB_FUZZ "Build libFuzzer targets in fuzz/ (Clang only; turns on ASan and UBSan)" OFF)

# windows.h (pulled in by Unicorn and others) defines min and max as macros, which breaks
# std::min, std::max and std::numeric_limits<T>::max(). NOMINMAX turns those macros off.
if(WIN32)
  add_compile_definitions(NOMINMAX)
endif()

if(CPULAB_SANITIZE)
  if(MSVC)
    add_compile_options(/fsanitize=address)
  else()
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
    add_link_options(-fsanitize=address,undefined)
  endif()
endif()

if(CPULAB_FUZZ)
  add_compile_options(-fsanitize=fuzzer-no-link,address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

if(CPULAB_COVERAGE AND NOT MSVC)
  add_compile_options(--coverage -O0)
  add_link_options(--coverage)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CpuLabWarnings)
include(CpuLabEngines)

add_subdirectory(core)
add_subdirectory(inspect)
add_subdirectory(platform)
add_subdirectory(viewmodel)
add_subdirectory(tools)

if(CPULAB_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
if(CPULAB_BUILD_TESTS OR CPULAB_FUZZ)
  add_subdirectory(fuzz)
endif()

# Install the libraries and their headers. The Windows app (app/) is a Visual Studio project, not
# a CMake one, so scripts/build-app-deps.ps1 installs everything into one folder that it links
# against. The engine libraries are copied too, so that folder holds every file the app needs.
include(GNUInstallDirs)
install(TARGETS cpulab_core cpulab_inspect cpulab_platform cpulab_viewmodel
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
foreach(dir core/include inspect/include platform/include viewmodel/include)
  install(DIRECTORY ${dir}/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
endforeach()
foreach(engine capstone keystone unicorn)
  if(WIN32)
    # Fixed names, so the Visual Studio project can list them. On Windows the engines are DLLs:
    # copy them too, because CpuLab.exe needs them beside it.
    # The Debug install gets the debug copies and every other configuration the release copies.
    foreach(kind RELEASE DEBUG)
      if(kind STREQUAL "DEBUG")
        set(configs Debug)
      else()
        set(configs Release RelWithDebInfo MinSizeRel)
      endif()
      set(lib "${${engine}_LIBRARY_${kind}}")
      install(FILES "${lib}" DESTINATION ${CMAKE_INSTALL_LIBDIR}/engines RENAME ${engine}.lib
        CONFIGURATIONS ${configs})
      get_filename_component(engine_libdir "${lib}" DIRECTORY)
      file(GLOB engine_dlls "${engine_libdir}/../bin/${engine}*.dll")
      install(FILES ${engine_dlls} DESTINATION ${CMAKE_INSTALL_BINDIR} CONFIGURATIONS ${configs})
    endforeach()
  else()
    install(FILES "${${engine}_LIBRARY_RELEASE}" DESTINATION ${CMAKE_INSTALL_LIBDIR}/engines)
  endif()
endforeach()
install(TARGETS cpulab-debug RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
