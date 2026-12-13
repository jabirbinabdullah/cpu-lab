add_library(cpulab_platform src/CpuInfo.cpp)
add_library(cpulab::platform ALIAS cpulab_platform)
target_include_directories(cpulab_platform PUBLIC include)
cpulab_set_warnings(cpulab_platform)
