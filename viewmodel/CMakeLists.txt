# SPDX-License-Identifier: GPL-2.0-only
# The data behind each screen. Portable C++ with no Windows code, so it is tested everywhere;
# the WinUI 3 app only draws what these classes hold.
add_library(cpulab_viewmodel
  src/Format.cpp
  src/DebuggerViewModel.cpp
  src/InspectorViewModel.cpp
  src/CpuInfoViewModel.cpp
  src/InsideCpuViewModel.cpp
  src/Predict.cpp
  src/Presentation.cpp
  src/Session.cpp
  src/Explain.cpp
  src/Text.cpp
)
add_library(cpulab::viewmodel ALIAS cpulab_viewmodel)
target_include_directories(cpulab_viewmodel PUBLIC include)
target_link_libraries(cpulab_viewmodel PUBLIC cpulab::core cpulab::inspect cpulab::platform)
cpulab_set_warnings(cpulab_viewmodel)
