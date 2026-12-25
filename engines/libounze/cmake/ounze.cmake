# ounze.cmake - include() this in an engine's CMake build to link libounze from an install prefix.
#   set(OUNZE_PREFIX <repository>/work/libounze/out/switch2)   # or switch1
#   include(${OUNZE_PREFIX}/share/ounze/ounze.cmake)
#   target_link_libraries(myengine PRIVATE ounze::ounze)          # + ounze::vk, ounze::sdl as needed
# Copyright (c) 2026 oUnZe contributors. SPDX-License-Identifier: Zlib
get_filename_component(_ounze_prefix "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(OUNZE_LDFLAGS
	-Wl,--wrap=threadCreate -Wl,--wrap=threadClose -Wl,--wrap=threadExit -Wl,--wrap=pthread_create
	-Wl,--wrap=__nx_gpu_exit -Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll)
foreach(_l ounze vk sdl s1gpl)
	if(_l STREQUAL ounze)
		set(_file "${_ounze_prefix}/lib/libounze.a")
		set(_t ounze::ounze)
	else()
		set(_file "${_ounze_prefix}/lib/libounze_${_l}.a")
		set(_t ounze::${_l})
	endif()
	if(EXISTS "${_file}" AND NOT TARGET ${_t})
		add_library(${_t} STATIC IMPORTED)
		set_target_properties(${_t} PROPERTIES IMPORTED_LOCATION "${_file}" INTERFACE_INCLUDE_DIRECTORIES "${_ounze_prefix}/include")
	endif()
endforeach()
if(TARGET ounze::ounze)
	set_property(TARGET ounze::ounze APPEND PROPERTY INTERFACE_LINK_OPTIONS ${OUNZE_LDFLAGS})
	# libounze is C++ inside: the program links the C++ runtime.
	set_property(TARGET ounze::ounze APPEND PROPERTY INTERFACE_LINK_LIBRARIES stdc++)
endif()
