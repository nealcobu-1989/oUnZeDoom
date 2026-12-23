# SPDX-License-Identifier: GPL-2.0-or-later
# ounze-hexen2: uHexen2 (Hammer of Thyrion) software renderer for Switch 2 (libounce) and Switch (libnx).
# Configure with libounce's Switch2.cmake or devkitPro's Switch.cmake; see scripts/build.sh, which also fetches the
# pinned sources: -DUHEXEN2=<uhexen2 tree, patched by patches/apply.py> -DSTB=<nothings/stb tree>.
cmake_minimum_required(VERSION 3.13)
project(ounze_hexen2 C CXX)

if(NOT UHEXEN2 OR NOT STB)
	message(FATAL_ERROR "Pass -DUHEXEN2=<uhexen2 source> and -DSTB=<stb source> (scripts/build.sh does)")
endif()

set(H2 ${UHEXEN2}/engine/hexen2)
set(SHARED ${UHEXEN2}/engine/h2shared)
set(COMMON ${UHEXEN2}/common)
set(PORT ${CMAKE_CURRENT_SOURCE_DIR}/src)

# uHexen2's COMMONOBJS (sound, music, network, client, server, QuakeC) for a build without SDL.
set(ENGINE_SOURCES
	${SHARED}/bgmusic.c ${SHARED}/snd_codec.c ${SHARED}/snd_wave.c
	${SHARED}/snd_sys.c ${SHARED}/snd_dma.c ${SHARED}/snd_mix.c ${SHARED}/snd_mem.c
	${SHARED}/midi_nul.c
	${H2}/net_bsd.c ${H2}/net_udp.c ${H2}/net_dgrm.c ${H2}/net_loop.c ${H2}/net_main.c
	${H2}/chase.c ${H2}/cl_demo.c ${H2}/cl_effect.c ${H2}/cl_inlude.c ${H2}/cl_input.c ${H2}/cl_main.c
	${H2}/cl_parse.c ${H2}/cl_string.c ${H2}/cl_tent.c ${H2}/cl_cmd.c ${H2}/console.c ${H2}/keys.c ${H2}/menu.c
	${H2}/sbar.c ${H2}/view.c
	${SHARED}/wad.c ${SHARED}/cmd.c ${COMMON}/q_endian.c ${SHARED}/link_ops.c ${SHARED}/sizebuf.c
	${COMMON}/strlcat.c ${COMMON}/strlcpy.c ${COMMON}/qsnprint.c ${SHARED}/msg_io.c ${SHARED}/common.c
	${SHARED}/debuglog.c ${SHARED}/quakefs.c ${COMMON}/crc.c ${SHARED}/cvar.c ${SHARED}/cfgfile.c
	${H2}/host.c ${H2}/host_cmd.c ${SHARED}/host_string.c ${SHARED}/mathlib.c
	${SHARED}/pr_cmds.c ${SHARED}/pr_edict.c ${SHARED}/pr_exec.c
	${H2}/sv_effect.c ${H2}/sv_main.c ${H2}/sv_move.c ${H2}/sv_phys.c ${H2}/sv_user.c ${H2}/world.c
	${SHARED}/zone.c ${SHARED}/hashindex.c
)

# uHexen2's SOFTOBJS: the software renderer in C (no x86 assembly).
set(SOFTWARE_SOURCES
	${SHARED}/d_edge.c ${SHARED}/d_fill.c ${SHARED}/d_init.c ${SHARED}/d_modech.c ${SHARED}/d_part.c
	${SHARED}/d_polyse.c ${SHARED}/d_scan.c ${SHARED}/d_sky.c ${SHARED}/d_sprite.c ${SHARED}/d_surf.c
	${SHARED}/d_vars.c ${SHARED}/d_zpoint.c ${SHARED}/r_aclip.c ${H2}/r_alias.c ${SHARED}/r_bsp.c
	${SHARED}/r_draw.c ${SHARED}/r_edge.c ${SHARED}/r_efrag.c ${SHARED}/r_light.c ${H2}/r_main.c
	${H2}/r_misc.c ${H2}/r_part.c ${SHARED}/r_sky.c ${SHARED}/r_sprite.c ${SHARED}/r_surf.c ${SHARED}/r_vars.c
	${SHARED}/screen.c ${SHARED}/draw.c ${SHARED}/model.c
)

# h2patch (1.03 -> 1.11 paks) built in, with its main renamed: src/nx_h2patch.c calls it.
set(H2PATCH_SOURCES ${UHEXEN2}/h2patch/h2patch3.c ${UHEXEN2}/libs/xdelta3/xdelta3.c)

set(PLATFORM_SOURCES
	${PORT}/sys_nx.c ${PORT}/vid_nx.c ${PORT}/in_nx.c ${PORT}/snd_nx.c ${PORT}/cd_nx.c ${PORT}/snd_vorbis_nx.c
	${PORT}/nx_data.c ${PORT}/nx_defaults.c ${PORT}/nx_h2patch.c ${PORT}/nx_stb.c ${PORT}/nx_stbi.c
	${PORT}/nx_hal.c ${PORT}/nx_net.c ${PORT}/nx_threads.c
	${PORT}/nx_launcher.cpp ${PORT}/nx_ui.cpp ${PORT}/nx_i18n.cpp
)

add_executable(hexen2 ${ENGINE_SOURCES} ${SOFTWARE_SOURCES} ${H2PATCH_SOURCES} ${PLATFORM_SOURCES})
set_target_properties(hexen2 PROPERTIES SUFFIX ".elf" C_STANDARD 99 CXX_STANDARD 17)

target_include_directories(hexen2 PRIVATE ${PORT} ${H2} ${SHARED} ${COMMON} ${STB} ${UHEXEN2}/libs/xdelta3)
target_compile_definitions(hexen2 PRIVATE
	USE_CODEC_WAVE USE_CODEC_VORBIS DRAW_PROGRESSBARS NDEBUG=1)
# -fno-omit-frame-pointer: crash.txt walks the frame-pointer chain.
target_compile_options(hexen2 PRIVATE -O2 -ffast-math -fno-omit-frame-pointer
	$<$<COMPILE_LANGUAGE:C>:-Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers>)
# Third-party pieces as they come: no warnings from them.
set_source_files_properties(${PORT}/nx_stb.c ${PORT}/nx_stbi.c PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(${UHEXEN2}/libs/xdelta3/xdelta3.c PROPERTIES
	COMPILE_DEFINITIONS "XD3_DEBUG=0;XD3_STDIO=1" COMPILE_OPTIONS "-w")
set_source_files_properties(${UHEXEN2}/h2patch/h2patch3.c PROPERTIES
	COMPILE_DEFINITIONS "main=h2patch_main;access=nxh2_access" COMPILE_OPTIONS "-w")

find_package(PkgConfig REQUIRED)
pkg_check_modules(FT REQUIRED freetype2)
target_include_directories(hexen2 PRIVATE ${FT_INCLUDE_DIRS})

# The thread tracker and the exit trace wrap libnx/libounce functions at link time (nx_threads.c, nx_hal.c).
target_link_options(hexen2 PRIVATE
	-Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create
	-Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll -Wl,-Map=hexen2.map)   # relative: the link runs in the build directory
if(NINTENDO_SWITCH2)
	target_link_options(hexen2 PRIVATE -Wl,--wrap=__nx_gpu_exit)
endif()
target_link_directories(hexen2 PRIVATE ${FT_STATIC_LIBRARY_DIRS})
target_link_libraries(hexen2 PRIVATE ${FT_STATIC_LIBRARIES} m)
