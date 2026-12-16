# SPDX-License-Identifier: GPL-2.0-only
add_library(cpulab_platform src/CpuInfo.cpp src/Settings.cpp)
add_library(cpulab::platform ALIAS cpulab_platform)
target_include_directories(cpulab_platform PUBLIC include)
target_link_libraries(cpulab_platform PUBLIC cpulab::core)
cpulab_set_warnings(cpulab_platform)
