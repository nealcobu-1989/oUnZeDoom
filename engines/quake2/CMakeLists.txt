# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# The Quake II port for Switch 2 (and Switch): Q2PRO, its four game libraries linked in (each isolated), the port's
# platform layer and launcher. Configured by build.sh with libounce's Switch2.cmake (or devkitPro's Switch.cmake).
#
#   Q2PRO_DIR   Q2PRO at its pinned commit, patched by apply_q2.py
#   Q2RR_DIR    q2pro-rerelease-dll (the 2023 re-release's game code, ported to C for Q2PRO)
#   XATRIX_DIR  Yamagi Quake II's xatrix (The Reckoning, original game code)
#   ROGUE_DIR   Yamagi Quake II's rogue (Ground Zero, original game code)
#   STB_DIR     stb (stb_image.h, for the launcher's art)
#   HOST_TEST   ON: only the game libraries and their isolation, built for the host (a check in the cloud)
cmake_minimum_required(VERSION 3.13)
project(ounze_quake2 C CXX)

set(Q2PRO_DIR "" CACHE PATH "Q2PRO source")
set(Q2RR_DIR "" CACHE PATH "q2pro-rerelease-dll source")
set(XATRIX_DIR "" CACHE PATH "Yamagi xatrix source")
set(ROGUE_DIR "" CACHE PATH "Yamagi rogue source")
set(STB_DIR "" CACHE PATH "stb source")
set(Q2PRO_COMMIT "unknown" CACHE STRING "")
set(Q2RR_COMMIT "unknown" CACHE STRING "")
set(USE_AVCODEC ON CACHE BOOL "Music (OGG) and cinematics through FFmpeg")
set(HOST_TEST OFF CACHE BOOL "")
set(NX_EXTRA_LIBS "" CACHE STRING "GL and other libraries for the link (build.sh)")

set(PORT ${CMAKE_CURRENT_SOURCE_DIR})

# devkitPro's portlibs: Switch 2 first (OunceVK's EGL/GL headers), then the Switch ones (zlib, libpng, libjpeg, FreeType,
# FFmpeg: C libraries that link on both).
set(NX_INC)
set(NX_LIBDIRS)
if(DEFINED DEVKITPRO AND NOT HOST_TEST)
	if(NINTENDO_SWITCH2)
		list(APPEND NX_INC ${DEVKITPRO}/portlibs/switch2/include)
		list(APPEND NX_LIBDIRS ${DEVKITPRO}/portlibs/switch2/lib)
	endif()
	list(APPEND NX_INC ${DEVKITPRO}/portlibs/switch/include ${DEVKITPRO}/portlibs/switch/include/freetype2)
	list(APPEND NX_LIBDIRS ${DEVKITPRO}/portlibs/switch/lib)
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()

# Q2PRO's own flags (meson.build: common_args)
set(Q2_CFLAGS -fms-extensions -fno-math-errno -fno-trapping-math -fsigned-char -Wno-microsoft-anon-tag -Wformat-security
	-Wpointer-arith -D_GNU_SOURCE -DHAVE_CONFIG_H)
include(CheckCCompilerFlag)
check_c_compiler_flag(-Wno-microsoft-anon-tag HAVE_WNO_MS_ANON)
if(NOT HAVE_WNO_MS_ANON)
	list(REMOVE_ITEM Q2_CFLAGS -Wno-microsoft-anon-tag)
endif()

# ---------------------------------------------------------------- the four game libraries

# baseq2: Q2PRO's original game code
file(GLOB G_BASEQ2 ${Q2PRO_DIR}/src/game/*.c)
add_library(g_baseq2 STATIC ${G_BASEQ2} ${Q2PRO_DIR}/src/shared/m_flash.c ${Q2PRO_DIR}/src/shared/shared.c)
target_include_directories(g_baseq2 PRIVATE ${PORT}/config/engine ${Q2PRO_DIR}/inc ${NX_INC})
target_compile_options(g_baseq2 PRIVATE ${Q2_CFLAGS} -DQ2PRO_COMMIT="${Q2PRO_COMMIT}")

# xatrix and rogue: Yamagi Quake II's (they build as their own Makefile does)
foreach(G xatrix rogue)
	string(TOUPPER ${G} GU)
	file(GLOB_RECURSE G_SRC ${${GU}_DIR}/src/*.c)
	add_library(g_${G} STATIC ${G_SRC})
	target_include_directories(g_${G} PRIVATE ${NX_INC})
	target_compile_options(g_${G} PRIVATE -fno-strict-aliasing -fwrapv -DYQ2OSTYPE="Switch" -DYQ2ARCH="aarch64")
endforeach()

# the re-release's game code: g_ptrs.c is made by its genptr.py from all its sources
file(GLOB G_RR ${Q2RR_DIR}/src/*.c ${Q2RR_DIR}/src/rogue/*.c ${Q2RR_DIR}/src/xatrix/*.c ${Q2RR_DIR}/src/ctf/*.c)
list(FILTER G_RR EXCLUDE REGEX "g_ptrs\\.c$")
find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/rr/g_ptrs.c
	COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/rr
	COMMAND ${Python3_EXECUTABLE} ${Q2RR_DIR}/genptr.py ${G_RR} ${CMAKE_BINARY_DIR}/rr/g_ptrs.c
	DEPENDS ${G_RR} ${Q2RR_DIR}/genptr.py)
add_library(g_rr STATIC ${G_RR} ${CMAKE_BINARY_DIR}/rr/g_ptrs.c)
target_include_directories(g_rr PRIVATE ${PORT}/config/rr ${Q2RR_DIR}/src ${NX_INC})
target_compile_options(g_rr PRIVATE -fsigned-char -fno-math-errno -D_GNU_SOURCE -DHAVE_CONFIG_H -DUSE_PROTOCOL_EXTENSIONS=1
	-DQ2RR_COMMIT="${Q2RR_COMMIT}")

# Each one becomes a single object with only q2g_<name>_GetGameAPI(Ex) global (isolate_game.sh).
set(GAME_OBJS)
foreach(G baseq2 xatrix rogue rr)
	set(OBJ ${CMAKE_BINARY_DIR}/q2g_${G}.o)
	add_custom_command(OUTPUT ${OBJ}
		COMMAND bash ${PORT}/isolate_game.sh ${G} $<TARGET_FILE:g_${G}> ${OBJ} ${CMAKE_C_COMPILER} ${CMAKE_OBJCOPY} ${CMAKE_NM}
		DEPENDS g_${G} ${PORT}/isolate_game.sh)
	list(APPEND GAME_OBJS ${OBJ})
endforeach()
add_custom_target(games ALL DEPENDS ${GAME_OBJS})

if(HOST_TEST)
	# The four isolated objects link into one program, and each entry point is its own.
	add_executable(games_link_test ${PORT}/test/games_link_test.c ${GAME_OBJS})
	set_source_files_properties(${GAME_OBJS} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
	target_link_libraries(games_link_test m z)
	return()
endif()

# ---------------------------------------------------------------- the engine

set(Q2 ${Q2PRO_DIR}/src)
set(ENGINE_SRC
	# common_src
	${Q2}/common/bsp.c ${Q2}/common/cmd.c ${Q2}/common/cmodel.c ${Q2}/common/common.c ${Q2}/common/crc.c
	${Q2}/common/cvar.c ${Q2}/common/error.c ${Q2}/common/field.c ${Q2}/common/fifo.c ${Q2}/common/files.c
	${Q2}/common/hash_map.c ${Q2}/common/math.c ${Q2}/common/mdfour.c ${Q2}/common/msg.c ${Q2}/common/net/chan.c
	${Q2}/common/net/net.c ${Q2}/common/pmove/common.c ${Q2}/common/pmove/new.c ${Q2}/common/pmove/old.c
	${Q2}/common/prompt.c ${Q2}/common/sizebuf.c ${Q2}/common/utils.c ${Q2}/common/zone.c ${Q2}/shared/shared.c
	${Q2}/server/save.c ${Q2}/server/mvd.c ${Q2}/server/mvd/client.c ${Q2}/server/mvd/game.c ${Q2}/server/mvd/parse.c
	# client_src
	${Q2}/client/ascii.c ${Q2}/client/console.c ${Q2}/client/demo.c ${Q2}/client/download.c ${Q2}/client/effects.c
	${Q2}/client/entities.c ${Q2}/client/input.c ${Q2}/client/keys.c ${Q2}/client/locs.c ${Q2}/client/main.c
	${Q2}/client/newfx.c ${Q2}/client/parse.c ${Q2}/client/precache.c ${Q2}/client/predict.c ${Q2}/client/refresh.c
	${Q2}/client/screen.c ${Q2}/client/sound/main.c ${Q2}/client/sound/mem.c ${Q2}/client/sound/dma.c
	${Q2}/client/tent.c ${Q2}/client/view.c ${Q2}/common/async.c ${Q2}/server/commands.c ${Q2}/server/entities.c
	${Q2}/server/game.c ${Q2}/server/init.c ${Q2}/server/main.c ${Q2}/server/send.c ${Q2}/server/user.c
	${Q2}/server/world.c ${Q2}/shared/m_flash.c
	# ui_src
	${Q2}/client/ui/demos.c ${Q2}/client/ui/menu.c ${Q2}/client/ui/playerconfig.c ${Q2}/client/ui/playermodels.c
	${Q2}/client/ui/script.c ${Q2}/client/ui/servers.c ${Q2}/client/ui/ui.c
	# refresh_src
	${Q2}/refresh/draw.c ${Q2}/refresh/hq2x.c ${Q2}/refresh/images.c ${Q2}/refresh/legacy.c ${Q2}/refresh/main.c
	${Q2}/refresh/mesh.c ${Q2}/refresh/models.c ${Q2}/refresh/qgl.c ${Q2}/refresh/shader.c ${Q2}/refresh/sky.c
	${Q2}/refresh/state.c ${Q2}/refresh/surf.c ${Q2}/refresh/tess.c ${Q2}/refresh/texture.c ${Q2}/refresh/world.c
	# the port's system layer, video, sound and input
	${PORT}/nx/q2_sys.c ${PORT}/nx/q2_hunk.c ${PORT}/nx/q2_vid.c ${PORT}/nx/q2_snd.c ${PORT}/nx/q2_input.c)
if(USE_AVCODEC)
	list(APPEND ENGINE_SRC ${Q2}/client/cin.c ${Q2}/client/sound/ogg.c)
endif()

set(PORT_SRC ${PORT}/nx/nx_hal.c ${PORT}/nx/nx_net.c ${PORT}/nx/q2_http.c ${PORT}/nx/nx_threads.c ${PORT}/nx/nx_ui.cpp ${PORT}/nx/nx_i18n.cpp ${PORT}/nx/stb_impl.c
	${PORT}/nx/q2_launcher.cpp ${PORT}/nx/q2_main.cpp)

add_executable(ounze-quake2-gl ${ENGINE_SRC} ${PORT_SRC} ${GAME_OBJS})
set_source_files_properties(${GAME_OBJS} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
add_dependencies(ounze-quake2-gl games)
set_target_properties(ounze-quake2-gl PROPERTIES SUFFIX ".elf")
# The OpenGL build shares sdmc:/switch/quake2 with the Vulkan one (yq2/): its own log and NRO names.
target_compile_definitions(ounze-quake2-gl PRIVATE NX_LOGNAME="quake2-gl" NX_NRO="quake2-gl.nro" NX_SELF="sdmc:/switch/quake2-gl/quake2-gl.nro")
target_include_directories(ounze-quake2-gl PRIVATE ${PORT}/config/engine ${Q2PRO_DIR}/inc ${Q2}/client ${PORT}/nx ${STB_DIR} ${NX_INC})
target_link_directories(ounze-quake2-gl PRIVATE ${NX_LIBDIRS})
if(USE_AVCODEC)
	set(AVC "-DUSE_AVCODEC=1")
else()
	set(AVC "-DQ2_NO_AVCODEC")
endif()
set_source_files_properties(${ENGINE_SRC} PROPERTIES COMPILE_OPTIONS
	"${Q2_CFLAGS};-DUSE_CLIENT=1;-DUSE_REF=1;-DQ2PRO_COMMIT=\"${Q2PRO_COMMIT}\";${AVC};-fvisibility=hidden")
# libounce's names (Event, Mutex...) stay out of the engine: only the port's own files include switch.h.

set(WRAPS -Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create
	-Wl,--wrap=__nx_gpu_exit -Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll)
target_link_options(ounze-quake2-gl PRIVATE ${WRAPS} -Wl,-Map=${CMAKE_BINARY_DIR}/ounze-quake2-gl.map)
set(MEDIA_LIBS -lpng -ljpeg -lfreetype -lharfbuzz -lbz2 -lz)
if(USE_AVCODEC)
	set(MEDIA_LIBS -lavformat -lavcodec -ldav1d -lswscale -lswresample -lavutil ${MEDIA_LIBS})
endif()
# One group: the media libraries, the GL driver (NX_EXTRA_LIBS) and libounce need each other in no fixed order.
target_link_libraries(ounze-quake2-gl PRIVATE -Wl,--start-group ${MEDIA_LIBS} ${NX_EXTRA_LIBS} -lstdc++ -lm -lnx -Wl,--end-group)
