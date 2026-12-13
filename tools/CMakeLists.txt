# SPDX-License-Identifier: GPL-2.0-only
# cpulab-debug: the classic DEBUG command line in a terminal, handy for testing the core
# without the Windows app.
add_executable(cpulab-debug cpulab_debug.cpp)
target_link_libraries(cpulab-debug PRIVATE cpulab::core)
cpulab_set_warnings(cpulab-debug)
