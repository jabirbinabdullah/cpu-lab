# SPDX-License-Identifier: GPL-2.0-only
add_library(cpulab_core
  src/Assembler.cpp
  src/DebugConsole.cpp
  src/Disassembler.cpp
  src/Machine.cpp
  src/NumberTools.cpp
  src/RegisterSet.cpp
  src/microarch/BranchPredictor.cpp
  src/microarch/Cache.cpp
  src/microarch/MicroOp.cpp
  src/microarch/OutOfOrder.cpp
  src/microarch/Pipeline.cpp
)
add_library(cpulab::core ALIAS cpulab_core)
target_include_directories(cpulab_core PUBLIC include)
target_link_libraries(cpulab_core PRIVATE cpulab::capstone cpulab::keystone cpulab::unicorn)
cpulab_set_warnings(cpulab_core)
