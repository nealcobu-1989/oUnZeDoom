# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Quake II for Switch 2 on Vulkan: Yamagi Quake II Remaster with its Vulkan (ref_vk) and OpenGL ES 3 (ref_gles3)
# renderers and its game library, all linked in and isolated, SDL2 for Switch 2 with Vulkan (libounze's patches, built by ../build.sh), OunceVK, and
# the port's platform layer and launcher (../nx). Configured by ../build.sh with libounce's Switch2.cmake.
#
#   YQ2_DIR    Yamagi Quake II Remaster at its pinned commit, patched by apply_yq2.py
#   SDL2_DIR   SDL2 for Switch 2 installed (include/SDL2, lib/libSDL2.a)
#   STB_DIR    stb (stb_image.h for the launcher)
cmake_minimum_required(VERSION 3.13)
project(ounze_quake2_vk C CXX)

set(YQ2_DIR "" CACHE PATH "Yamagi Quake II Remaster source")
set(SDL2_DIR "" CACHE PATH "SDL2 for Switch 2, installed")
set(STB_DIR "" CACHE PATH "stb source")
set(ZAERO_DIR "" CACHE PATH "Zaero's game code (optional; not GPL: private builds only)")
set(RRGAME_DIR "" CACHE PATH "The re-release's game code, patched by rrgame/apply_rrgame.py (optional)")
set(FMT_DIR "" CACHE PATH "{fmt} source")
set(JSONCPP_DIR "" CACHE PATH "JsonCpp source")
set(YQ2_COMMIT "unknown" CACHE STRING "")
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()

set(PORT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(HERE ${CMAKE_CURRENT_SOURCE_DIR})
set(SOURCE_DIR ${YQ2_DIR}/src)
set(BACKENDS_SRC_DIR ${SOURCE_DIR}/backends)
set(COMMON_SRC_DIR ${SOURCE_DIR}/common)
set(GAME_SRC_DIR ${SOURCE_DIR}/game)
set(SERVER_SRC_DIR ${SOURCE_DIR}/server)
set(CLIENT_SRC_DIR ${SOURCE_DIR}/client)
set(REF_SRC_DIR ${SOURCE_DIR}/client/refresh)

# Upstream's source lists, copied out of its CMakeLists.txt.
find_package(Python3 COMPONENTS Interpreter REQUIRED)
execute_process(COMMAND ${Python3_EXECUTABLE} ${HERE}/yq2_sources.py ${YQ2_DIR} ${CMAKE_BINARY_DIR}/yq2_sources.cmake
	RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
	message(FATAL_ERROR "yq2_sources.py failed")
endif()
include(${CMAKE_BINARY_DIR}/yq2_sources.cmake)
# Configure again when the source lists change (our patches add files to upstream's CMakeLists.txt).
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${YQ2_DIR}/CMakeLists.txt ${HERE}/yq2_sources.py)

set(NX_INC ${DEVKITPRO}/portlibs/switch2/include ${DEVKITPRO}/portlibs/switch/include
	${DEVKITPRO}/portlibs/switch/include/freetype2)
set(NX_LIBDIRS ${DEVKITPRO}/portlibs/switch2/lib ${DEVKITPRO}/portlibs/switch/lib)

# Upstream's flags (CMakeLists.txt) and definitions.
set(YQ2_FLAGS -Wall -fno-strict-aliasing -fwrapv -Wno-format-truncation -Wno-format-overflow
	-DYQ2OSTYPE="Switch2" -DYQ2ARCH="arm64" -DNOUNCRYPT -DIOAPI_NO_64)
set(YQ2_INC ${SDL2_DIR}/include ${NX_INC} ${SOURCE_DIR})

# ---------------------------------------------------------------- the game library and the renderer, isolated

add_library(yq2game STATIC ${Game-Source})
target_compile_options(yq2game PRIVATE ${YQ2_FLAGS})
target_include_directories(yq2game PRIVATE ${YQ2_INC})

list(FILTER VK-Source INCLUDE REGEX "\\.c$")
add_library(refvk STATIC ${VK-Source} ${HERE}/yq2_hunk.c)
target_compile_options(refvk PRIVATE ${YQ2_FLAGS})
target_include_directories(refvk PRIVATE ${YQ2_INC})

# Yamagi's OpenGL 3 renderer in its OpenGL ES 3 variant, on OunceVK's Zink.
list(FILTER GL3-Source INCLUDE REGEX "\\.c$")
add_library(refgles3 STATIC ${GL3-Source} ${REF_SRC_DIR}/gl3/glad-gles3/src/glad.c ${HERE}/yq2_hunk.c)
target_compile_options(refgles3 PRIVATE ${YQ2_FLAGS})
target_compile_definitions(refgles3 PRIVATE YQ2_GL3_GLES3=1 YQ2_GL3_GLES=1)
target_include_directories(refgles3 PRIVATE ${REF_SRC_DIR}/gl3/glad-gles3/include ${YQ2_INC})

set(MODULES yq2game:GetGameAPI refvk:GetRefAPI refgles3:GetRefAPI)
if(ZAERO_DIR)
	file(GLOB_RECURSE ZAERO_SRC CONFIGURE_DEPENDS ${ZAERO_DIR}/src/*.c)
	add_library(zaerogame STATIC ${ZAERO_SRC})
	target_compile_options(zaerogame PRIVATE -fno-strict-aliasing -fwrapv -DYQ2OSTYPE="Switch2" -DYQ2ARCH="arm64")
	target_include_directories(zaerogame PRIVATE ${NX_INC})
	list(APPEND MODULES zaerogame:GetGameAPI)
endif()

# The re-release's own game code, in C++, on Yamagi's interface (rrgame/rr_bridge.cpp).
function(add_rrgame NAME DIR)
	file(GLOB_RECURSE SRC CONFIGURE_DEPENDS ${DIR}/*.cpp)
	list(FILTER SRC EXCLUDE REGEX "/cg_[a-z]*\\.cpp$") # its client half
	add_library(${NAME} STATIC ${SRC} ${HERE}/rrgame/rr_bridge.cpp ${JSONCPP_DIR}/src/lib_json/json_reader.cpp
		${JSONCPP_DIR}/src/lib_json/json_value.cpp ${JSONCPP_DIR}/src/lib_json/json_writer.cpp)
	set_target_properties(${NAME} PROPERTIES CXX_STANDARD 20)
	target_compile_options(${NAME} PRIVATE -w -fno-strict-aliasing -fwrapv -fno-gnu-unique)
	target_compile_definitions(${NAME} PRIVATE KEX_Q2GAME_DYNAMIC=1 FMT_HEADER_ONLY=1)
	target_include_directories(${NAME} PRIVATE ${DIR} ${HERE}/rrgame ${FMT_DIR}/include ${JSONCPP_DIR}/include)
endfunction()

if(RRGAME_DIR)
	add_rrgame(idgame ${RRGAME_DIR})
	list(APPEND MODULES idgame:GetGameAPI,RRClientAPI)
endif()

set(MOD_OBJS)
foreach(M ${MODULES})
	string(REPLACE ":" ";" MP ${M})
	list(GET MP 0 NAME)
	list(GET MP 1 EXPORT)
	set(OBJ ${CMAKE_BINARY_DIR}/q2g_${NAME}.o)
	add_custom_command(OUTPUT ${OBJ}
		COMMAND bash ${PORT}/isolate_game.sh ${NAME} $<TARGET_FILE:${NAME}> ${OBJ} ${CMAKE_C_COMPILER} ${CMAKE_OBJCOPY}
			${CMAKE_NM} ${EXPORT}
		DEPENDS ${NAME} ${PORT}/isolate_game.sh)
	list(APPEND MOD_OBJS ${OBJ})
endforeach()
add_custom_target(modules ALL DEPENDS ${MOD_OBJS})
set_source_files_properties(${MOD_OBJS} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)

# ---------------------------------------------------------------- the engine

list(FILTER Client-Source INCLUDE REGEX "\\.c$")
list(FILTER Client-SDL-Source INCLUDE REGEX "\\.c$")
set(ENGINE_SRC ${Client-Source} ${Client-SDL-Source} ${Backends-Generic-Source} ${BACKENDS_SRC_DIR}/unix/network.c
	${HERE}/yq2_sys.c ${HERE}/yq2_hunk.c)
# No nx/stb_impl.c here: the engine already has stb_image (src/common/models/image.c), which the launcher uses.
set(PORT_SRC ${PORT}/nx/nx_hal.c ${PORT}/nx/nx_net.c ${PORT}/nx/nx_threads.c ${PORT}/nx/nx_ui.cpp ${PORT}/nx/nx_i18n.cpp
	${PORT}/nx/q2_launcher.cpp ${HERE}/yq2_main.cpp)

add_executable(ounze-quake2 ${ENGINE_SRC} ${PORT_SRC} ${MOD_OBJS})
add_dependencies(ounze-quake2 modules)
set_target_properties(ounze-quake2 PROPERTIES SUFFIX ".elf")
set_source_files_properties(${ENGINE_SRC} PROPERTIES COMPILE_OPTIONS "${YQ2_FLAGS}")
# network.c: headers the Switch's C library lacks (compat/), and IPv6 multicast names (forced in).
set_source_files_properties(${BACKENDS_SRC_DIR}/unix/network.c PROPERTIES COMPILE_OPTIONS
	"${YQ2_FLAGS};-I${HERE}/compat;-include;${HERE}/compat/nx_net_compat.h")
target_include_directories(ounze-quake2 PRIVATE ${YQ2_INC} ${PORT}/nx ${STB_DIR})
# AVMEDIADECODE: cinematics through FFmpeg (devkitPro's Switch build: Theora/Vorbis in Ogg, so the re-release's
# .ogv videos play; id's .cin files still go through the engine's own decoder when FFmpeg cannot open them).
target_compile_definitions(ounze-quake2 PRIVATE NXQ2_YQ2=1 AVMEDIADECODE)
if(RRGAME_DIR)
	target_compile_definitions(ounze-quake2 PRIVATE NXQ2_IDGAME=1)
endif()
if(ZAERO_DIR)
	target_compile_definitions(ounze-quake2 PRIVATE NXQ2_ZAERO=1)
endif()
target_link_directories(ounze-quake2 PRIVATE ${SDL2_DIR}/lib ${NX_LIBDIRS})
target_link_options(ounze-quake2 PRIVATE
	-Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create
	-Wl,--wrap=__nx_gpu_exit -Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll
	# SDL finds the Vulkan driver through a weak reference, which does not pull it out of its archive.
	-Wl,-u,vkGetInstanceProcAddr
	-Wl,-Map=${CMAKE_BINARY_DIR}/ounze-quake2.map)
# libEGL.a (OunceVK's EGL/GL, which SDL's Switch video driver needs) also holds the Vulkan driver: no -lvulkan beside it.
# Our SDL2 by its full path: the toolchain puts devkitPro's Switch portlibs (with their own libSDL2.a, without
# Vulkan or gyro) on the library path before ours.
target_link_libraries(ounze-quake2 PRIVATE -Wl,--start-group ${SDL2_DIR}/lib/libSDL2.a -lEGL
	-lavformat -lavcodec -ldav1d -lswscale -lswresample -lavutil -lpng -ljpeg -lfreetype -lharfbuzz -lbz2 -lz
	-lstdc++ -lm -lnx -Wl,--end-group)
