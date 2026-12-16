# SPDX-License-Identifier: GPL-2.0-only
# Finds the three open-source engines CPU Lab is built on.
# Works with vcpkg (CMAKE_TOOLCHAIN_FILE) and with a plain install prefix
# (CMAKE_PREFIX_PATH), for example one made by scripts/build-deps-linux.sh.

# With vcpkg, each engine is built twice: a release copy in <triplet>/lib and bin, and a debug copy
# in <triplet>/debug/lib and bin. A plain find_library() can pick the debug copy, which needs
# Visual Studio's debug runtime (VCRUNTIME140D.dll) that classroom PCs don't have. So look in each
# folder by name, and use the release copy for every configuration except Debug.
function(cpulab_find_engine name header libnames)
  find_path(${name}_INCLUDE_DIR NAMES ${header} REQUIRED)
  if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
    set(root "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
    find_library(${name}_LIBRARY_RELEASE NAMES ${libnames} PATHS "${root}/lib" NO_DEFAULT_PATH)
    find_library(${name}_LIBRARY_DEBUG NAMES ${libnames} PATHS "${root}/debug/lib" NO_DEFAULT_PATH)
  endif()
  if(NOT ${name}_LIBRARY_RELEASE)
    find_library(${name}_LIBRARY_RELEASE NAMES ${libnames} REQUIRED)
  endif()
  if(NOT ${name}_LIBRARY_DEBUG)
    set(${name}_LIBRARY_DEBUG "${${name}_LIBRARY_RELEASE}" CACHE FILEPATH "" FORCE)
  endif()
  add_library(cpulab::${name} UNKNOWN IMPORTED GLOBAL)
  set_target_properties(cpulab::${name} PROPERTIES
    IMPORTED_CONFIGURATIONS "RELEASE;DEBUG"
    IMPORTED_LOCATION "${${name}_LIBRARY_RELEASE}"
    IMPORTED_LOCATION_RELEASE "${${name}_LIBRARY_RELEASE}"
    IMPORTED_LOCATION_DEBUG "${${name}_LIBRARY_DEBUG}"
    MAP_IMPORTED_CONFIG_RELWITHDEBINFO "RELEASE"
    MAP_IMPORTED_CONFIG_MINSIZEREL "RELEASE"
    INTERFACE_INCLUDE_DIRECTORIES "${${name}_INCLUDE_DIR}")
  message(STATUS "CPU Lab engine ${name}: ${${name}_LIBRARY_RELEASE} (debug: ${${name}_LIBRARY_DEBUG})")
endfunction()

cpulab_find_engine(capstone capstone/capstone.h "capstone;capstone_dll")
cpulab_find_engine(keystone keystone/keystone.h "keystone")
cpulab_find_engine(unicorn  unicorn/unicorn.h   "unicorn")

find_package(Threads REQUIRED)
if(NOT WIN32)
  set_property(TARGET cpulab::unicorn APPEND PROPERTY INTERFACE_LINK_LIBRARIES Threads::Threads m)
  set_property(TARGET cpulab::keystone APPEND PROPERTY INTERFACE_LINK_LIBRARIES stdc++)
endif()
