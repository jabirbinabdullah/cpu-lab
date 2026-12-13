# SPDX-License-Identifier: GPL-2.0-only
add_library(cpulab_inspect
  src/Executable.cpp
  src/FileView.cpp
  src/Formats.cpp
  src/Strings.cpp
)
add_library(cpulab::inspect ALIAS cpulab_inspect)
target_include_directories(cpulab_inspect PUBLIC include)
target_link_libraries(cpulab_inspect PUBLIC cpulab::core)
cpulab_set_warnings(cpulab_inspect)
