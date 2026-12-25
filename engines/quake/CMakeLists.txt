# SPDX-License-Identifier: GPL-2.0-or-later
# Builds vkQuake (patched by patches/apply.py) for Switch 2 (libounce + OunceVK) or Switch (libnx + Mesa's NVK).
# Configured by scripts/build.sh; the sources and libraries come in as cache variables:
#   VKQ_SRC    vkQuake's source tree        GEN_C      the shader and pak C files (scripts/bin2c.py)
#   SDL2_DIR   SDL2's install prefix        VORBIS_DIR libogg + libvorbis install prefix
#   GFX_LIBS   the Vulkan driver's archives (full paths)   FT_LIBS FreeType and what it needs
cmake_minimum_required(VERSION 3.13)
project(ounze_quake C CXX)

set(VKQ_SRC "" CACHE PATH "vkQuake source tree")
set(GEN_C "" CACHE PATH "generated C files")
set(SDL2_DIR "" CACHE PATH "SDL2 prefix")
set(VORBIS_DIR "" CACHE PATH "ogg/vorbis prefix")
set(GFX_LIBS "" CACHE STRING "Vulkan driver archives")
set(OUNZE_DIR "" CACHE PATH "libounze install prefix (out/switch2 of its build)")
set(FT_LIBS "-lfreetype -lpng16 -lbz2 -lz" CACHE STRING "FreeType link flags")
set(FT_INCLUDE "" CACHE PATH "FreeType headers (the folder with ft2build.h)")

set(Q ${VKQ_SRC}/Quake)
set(SOURCES
	client/chase.c client/client.c client/demo.c client/input.c client/parse.c client/statusbar.c
	client/temp_entities.c client/view.c
	content/addons.c content/lists.c content/image.c content/wad.c
	core/cfgfile.c core/cmd.c core/common.c core/console.c core/crc.c core/cvar.c core/hash_map.c core/json.c
	core/mathlib.c core/mdfour.c core/mem.c core/strlcat.c core/strlcpy.c core/tasks.c
	host/commands.c host/host.c
	input/keys.c input/sdl.c input/sdl2.c input/sdl3.c
	menu/maps.c menu/menu.c menu/mods.c
	model/bsp.c model/md3.c model/md5.c model/mdl.c model/model.c model/skin.c model/sprite.c
	net/datagram.c net/loopback.c net/msg.c net/net.c
	platform/steam.c platform/sys_sdl.c
	quakec/builtins.c quakec/edict.c quakec/exec.c quakec/extensions.c
	renderer/alias.c renderer/brush.c renderer/draw.c renderer/draw_sprite.c renderer/draw_world.c renderer/efrag.c
	renderer/fog.c renderer/heap.c renderer/light.c renderer/mesh.c renderer/misc.c renderer/palette.c
	renderer/particles.c renderer/particles_fte.c renderer/passes.c renderer/pipeline.c renderer/render.c
	renderer/screen.c renderer/screenshot.c renderer/sky.c renderer/ssao.c renderer/staging.c renderer/swapchain.c
	renderer/targets.c renderer/texmgr.c renderer/video_sdl.c renderer/warp.c
	server/move.c server/physics.c server/server.c server/user.c server/world.c
	sound/audio_sdl2.c sound/audio_sdl3.c sound/bgmusic.c sound/cd_null.c sound/codec.c sound/dma.c sound/memory.c
	sound/mix.c sound/umx.c sound/wave.c sound/vorbis.c
	# the port (overlay/): replaces platform/main.c, sys_sdl_unix.c, linux.c and net/bsd.c
	platform/nx/main_nx.c platform/nx/sys_nx.c platform/nx/net_nx.c
	platform/nx/nx_hal_ounze.c platform/nx/nx_net.c net/udp.c
	platform/nx/nx_i18n.cpp platform/nx/nx_ui.cpp platform/nx/nxq_launcher.cpp
)
list(TRANSFORM SOURCES PREPEND "${Q}/")
file(GLOB SHADER_C "${GEN_C}/shaders/*.c")
list(APPEND SOURCES ${SHADER_C} "${GEN_C}/embedded_pak.c")

add_executable(quake ${SOURCES})   # quake.elf (the toolchain adds .elf)
target_include_directories(quake PRIVATE "${Q}" "${Q}/third_party/mimalloc" "${SDL2_DIR}/include/SDL2" "${VORBIS_DIR}/include" "${FT_INCLUDE}" "${OUNZE_DIR}/include")
target_compile_definitions(quake PRIVATE NDEBUG _FILE_OFFSET_BITS=64 USE_CODEC_WAVE USE_CODEC_VORBIS USE_CODEC_UMX)
set_source_files_properties(${SHADER_C} "${GEN_C}/embedded_pak.c" PROPERTIES COMPILE_OPTIONS "-w")
set(Q_CFLAGS -std=gnu11 -O3 -g -fno-omit-frame-pointer -Wall -Wno-trigraphs -Wno-unused-function -fno-common)
set(Q_CXXFLAGS -std=gnu++17 -O2 -g -Wall -fno-rtti -fno-exceptions)
target_compile_options(quake PRIVATE "$<$<COMPILE_LANGUAGE:C>:${Q_CFLAGS}>" "$<$<COMPILE_LANGUAGE:CXX>:${Q_CXXFLAGS}>")
# libounze's required link flags: every thread is counted, and the three last steps of the system's exit are logged.
target_link_options(quake PRIVATE
	-Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create
	-Wl,--wrap=__nx_gpu_exit -Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll)
separate_arguments(FT_LIST UNIX_COMMAND "${FT_LIBS}")
separate_arguments(GFX_LIST UNIX_COMMAND "${GFX_LIBS}")
target_link_libraries(quake
	"${SDL2_DIR}/lib/libSDL2.a"
	"${VORBIS_DIR}/lib/libvorbisfile.a" "${VORBIS_DIR}/lib/libvorbis.a" "${VORBIS_DIR}/lib/libogg.a"
	"${OUNZE_DIR}/lib/libounze.a" ${FT_LIST} ${GFX_LIST} -lnx -lm -lstdc++)
