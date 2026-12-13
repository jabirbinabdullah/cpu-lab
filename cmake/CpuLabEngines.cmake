# SPDX-License-Identifier: GPL-2.0-only
# Finds the three open-source engines CPU Lab is built on.
# Works with vcpkg (CMAKE_TOOLCHAIN_FILE) and with a plain install prefix
# (CMAKE_PREFIX_PATH), for example one made by scripts/build-deps-linux.sh.

function(cpulab_find_engine name header libnames)
  find_path(${name}_INCLUDE_DIR NAMES ${header} REQUIRED)
  find_library(${name}_LIBRARY NAMES ${libnames} REQUIRED)
  add_library(cpulab::${name} UNKNOWN IMPORTED GLOBAL)
  set_target_properties(cpulab::${name} PROPERTIES
    IMPORTED_LOCATION "${${name}_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${${name}_INCLUDE_DIR}")
  message(STATUS "CPU Lab engine ${name}: ${${name}_LIBRARY}")
endfunction()

cpulab_find_engine(capstone capstone/capstone.h "capstone;capstone_dll")
cpulab_find_engine(keystone keystone/keystone.h "keystone")
cpulab_find_engine(unicorn  unicorn/unicorn.h   "unicorn")

find_package(Threads REQUIRED)
if(NOT WIN32)
  set_property(TARGET cpulab::unicorn APPEND PROPERTY INTERFACE_LINK_LIBRARIES Threads::Threads m)
  set_property(TARGET cpulab::keystone APPEND PROPERTY INTERFACE_LINK_LIBRARIES stdc++)
endif()
