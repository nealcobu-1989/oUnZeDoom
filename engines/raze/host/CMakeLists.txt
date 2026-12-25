# SPDX-License-Identifier: GPL-3.0-or-later
# Builds Raze's host tools (lemon, zipdir) with the PC's own compiler, for the cross build.
# Usage: cmake -S engines/raze/host -B build/host -DRAZE_SRC=<raze source tree>
cmake_minimum_required(VERSION 3.16)
project(raze_host_tools C CXX)
if(NOT RAZE_SRC)
	message(FATAL_ERROR "Set RAZE_SRC to the Raze source tree")
endif()
macro(make_release_only)
endmacro()
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
add_subdirectory(${RAZE_SRC}/libraries/miniz miniz)
add_subdirectory(${RAZE_SRC}/libraries/bzip2 bzip2)
add_subdirectory(${RAZE_SRC}/libraries/lzma lzma)
set(BZIP2_INCLUDE_DIR ${RAZE_SRC}/libraries/bzip2)
set(BZIP2_LIBRARIES bz2)
set(LZMA_INCLUDE_DIR ${RAZE_SRC}/libraries/lzma/C)
add_subdirectory(${RAZE_SRC}/tools/lemon t_lemon)
add_subdirectory(${RAZE_SRC}/tools/zipdir t_zipdir)
