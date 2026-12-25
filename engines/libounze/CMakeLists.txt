# libounze: static libraries for Switch 2 (libounce toolchain) and Switch (libnx toolchain), and the test NROs.
# Copyright (c) 2026 oUnZe contributors
# SPDX-License-Identifier: Zlib
#
#   Switch 2: cmake -S . -B build2 -G Ninja -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/libounce/cmake/Switch2.cmake
#   Switch:   cmake -S . -B build1 -G Ninja -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake
# Options: OUNZE_VK (Vulkan helper), OUNZE_SDL2_DIR (an SDL2 install prefix: builds libounze_sdl and hellovk-sdl),
#          OUNZE_TESTS (chain_a, chain_b, hellovk, glinfo).
cmake_minimum_required(VERSION 3.16)
project(libounze VERSION 0.1.0 LANGUAGES C CXX)

option(OUNZE_TESTS "Build the test NROs" ON)
set(OUNZE_SDL2_DIR "" CACHE PATH "SDL2 install prefix for libounze_sdl (empty: not built)")
if(NINTENDO_SWITCH2 OR DEFINED ENV{SWITCH2} OR CMAKE_C_FLAGS MATCHES "__SWITCH2__")
	set(OUNZE_S2 ON)
else()
	set(OUNZE_S2 OFF)
endif()
find_path(OUNZE_VK_INCLUDE vulkan/vulkan.h)
if(OUNZE_VK_INCLUDE)
	option(OUNZE_VK "Build libounze_vk" ON)
else()
	option(OUNZE_VK "Build libounze_vk" OFF)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
add_compile_options(-Wall -Wno-unused-function -Wno-missing-field-initializers)

# Link flags every program that uses libounze needs: the thread tracker and the exit trace wrap these functions.
set(OUNZE_LDFLAGS
	-Wl,--wrap=threadCreate -Wl,--wrap=threadClose -Wl,--wrap=threadExit -Wl,--wrap=pthread_create
	-Wl,--wrap=__nx_gpu_exit -Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll)

add_library(ounze STATIC
	src/hal.c src/threads.c src/input.c src/registry.c src/dl.c
	src/i18n.cpp src/ui.cpp src/launcher.cpp)
target_include_directories(ounze PUBLIC include PRIVATE src third_party/stb)
target_link_options(ounze INTERFACE ${OUNZE_LDFLAGS})
set_source_files_properties(src/ui.cpp PROPERTIES COMPILE_OPTIONS "-Wno-unused-but-set-variable")

if(OUNZE_VK)
	add_library(ounze_vk STATIC vk/ounze_vk.c)
	target_include_directories(ounze_vk PUBLIC include)
endif()

# Optional Switch 1 add-on under GPL-3.0-or-later (RDoom NX / UZDoom NX2 code): separate library, never part of
# libounze.a. Only GPL-3 programs may link it (README.md, "Switch 1 GPL add-on").
if(NOT OUNZE_S2)
	option(OUNZE_S1GPL "Build libounze_s1gpl.a (GPL-3.0 add-on for Switch 1)" ON)
	if(OUNZE_S1GPL)
		add_library(ounze_s1gpl STATIC s1gpl/ounze_s1compat.c)
		target_include_directories(ounze_s1gpl PUBLIC include s1gpl)
	endif()
endif()

if(OUNZE_SDL2_DIR)
	add_library(ounze_sdl STATIC sdl/ounze_sdl.c)
	target_include_directories(ounze_sdl PUBLIC include "${OUNZE_SDL2_DIR}/include/SDL2")
endif()

install(TARGETS ounze ARCHIVE DESTINATION lib)
if(TARGET ounze_vk)
	install(TARGETS ounze_vk ARCHIVE DESTINATION lib)
endif()
if(TARGET ounze_sdl)
	install(TARGETS ounze_sdl ARCHIVE DESTINATION lib)
endif()
if(TARGET ounze_s1gpl)
	install(TARGETS ounze_s1gpl ARCHIVE DESTINATION lib)
	install(FILES s1gpl/ounze_s1compat.h DESTINATION include/ounze)
	install(FILES s1gpl/LICENSE-GPL-3.0 DESTINATION share/ounze/s1gpl)
endif()
install(DIRECTORY include/ounze DESTINATION include)
install(FILES cmake/ounze.cmake ounze.mk DESTINATION share/ounze)

if(OUNZE_TESTS)
	function(ounze_test_nro name title)
		nx_generate_nacp(OUTPUT ${name}.nacp NAME "${title}" AUTHOR "oUnZe" VERSION "${PROJECT_VERSION}")
		nx_create_nro(${name} NACP ${name}.nacp)
		set_target_properties(${name} PROPERTIES LINKER_LANGUAGE CXX)
	endfunction()

	foreach(role A B)
		string(TOLOWER ${role} r)
		add_executable(chain_${r} tests/chain/chain.c)
		target_compile_definitions(chain_${r} PRIVATE CHAIN_ROLE='${role}')
		target_link_libraries(chain_${r} PRIVATE ounze)
		ounze_test_nro(chain_${r} "ounze chain test ${role}")
	endforeach()


	add_executable(demo tests/demo/demo.c)
	target_link_libraries(demo PRIVATE ounze)
	ounze_test_nro(demo "ounze launcher demo")

	# The static-module tool on the console: tools/isolate-test built as an NRO (isotest.nro).
	find_package(Python3 COMPONENTS Interpreter)
	if(Python3_FOUND)
		set(ISO ${CMAKE_CURRENT_BINARY_DIR}/iso)
		file(MAKE_DIRECTORY ${ISO})
		set(ISO_TOOL ${CMAKE_CURRENT_SOURCE_DIR}/tools/ounze-isolate.py)
		set(ISO_ARGS --cc ${CMAKE_C_COMPILER} --objcopy ${CMAKE_OBJCOPY} --nm ${CMAKE_NM})
		set(ISO_OBJS)
		set(ISO_TABLES)
		foreach(v 1 2)
			add_library(isomod_c${v} STATIC tools/isolate-test/mod_c.c)
			target_compile_definitions(isomod_c${v} PRIVATE VARIANT=${v})
			target_compile_options(isomod_c${v} PRIVATE -fno-common)
			add_library(isomod_p${v} STATIC tools/isolate-test/mod_cpp.cpp)
			target_compile_definitions(isomod_p${v} PRIVATE VARIANT=${v})
			target_compile_options(isomod_p${v} PRIVATE -O0)
		endforeach()
		function(ounze_iso out name lib)
			add_custom_command(OUTPUT ${ISO}/${out}.o ${ISO}/${out}_t.c
				COMMAND ${Python3_EXECUTABLE} -I ${ISO_TOOL} --name ${name} --out ${ISO}/${out}.o --table ${ISO}/${out}_t.c
					${ISO_ARGS} ${ARGN} $<TARGET_FILE:${lib}>
				DEPENDS ${lib} ${ISO_TOOL} VERBATIM)
			set(ISO_OBJS ${ISO_OBJS} ${ISO}/${out}.o PARENT_SCOPE)
			set(ISO_TABLES ${ISO_TABLES} ${ISO}/${out}_t.c PARENT_SCOPE)
		endfunction()
		ounze_iso(game baseq2/game isomod_c1 --export GetValue --export GetName --resettable)
		ounze_iso(xatrix xatrix/game isomod_c2 --export GetValue --export GetName --resettable)
		ounze_iso(hl hl isomod_p1 --export-unmangled)
		ounze_iso(opfor opfor isomod_p2 --export-unmangled)
		set_source_files_properties(${ISO_OBJS} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
		set_source_files_properties(tools/isolate-test/main.c PROPERTIES COMPILE_DEFINITIONS "main=isolate_main")
		add_executable(isotest tests/isotest/isotest.c tools/isolate-test/main.c ${ISO_TABLES} ${ISO_OBJS})
		target_link_libraries(isotest PRIVATE ounze)
		ounze_test_nro(isotest "ounze isolate test")
	endif()

	if(OUNZE_S2 AND TARGET ounze_vk)
		add_executable(hellovk tests/hellovk/hellovk.c)
		target_link_libraries(hellovk PRIVATE ounze_vk ounze vulkan)
		ounze_test_nro(hellovk "ounze hello Vulkan")

		add_executable(glinfo tests/glinfo/glinfo.c)
		target_link_libraries(glinfo PRIVATE ounze EGL)
		ounze_test_nro(glinfo "ounze GL info")

		if(TARGET ounze_sdl)
			add_executable(hellovk-sdl tests/hellovk/hellovk.c)
			target_compile_definitions(hellovk-sdl PRIVATE HELLOVK_SDL)
			target_link_libraries(hellovk-sdl PRIVATE ounze_sdl ounze_vk ounze "${OUNZE_SDL2_DIR}/lib/libSDL2.a" EGL)
			target_link_options(hellovk-sdl PRIVATE -Wl,-u,vkGetInstanceProcAddr)
			ounze_test_nro(hellovk-sdl "ounze hello Vulkan (SDL)")
		endif()
	endif()
endif()
