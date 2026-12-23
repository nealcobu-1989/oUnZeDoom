# SPDX-License-Identifier: GPL-2.0-or-later
# Switch 1: QuakeSpasm (patched by s1/apply_qs.py) with OpenGL through devkitPro's switch-mesa and its SDL2.
# Configured by scripts/build-s1.sh: QS_SRC (QuakeSpasm tree), VORBIS_DIR (libogg/libvorbis prefix),
# STB_DIR (a folder with third_party/stb_image.h, for the launcher), FT_INCLUDE / FT_LIBS (FreeType).
cmake_minimum_required(VERSION 3.13)
project(ounze_quake_s1 C CXX)

set(QS_SRC "" CACHE PATH "QuakeSpasm source tree")
set(VORBIS_DIR "" CACHE PATH "ogg/vorbis prefix")
set(STB_DIR "" CACHE PATH "folder with third_party/stb_image.h")
set(FT_INCLUDE "" CACHE PATH "FreeType headers")
set(FT_LIBS "-lfreetype -lpng16 -lbz2 -lz" CACHE STRING "FreeType link flags")
set(OUNZE_DIR "" CACHE PATH "libounze install prefix (out/switch1 of its build)")
set(PORTLIBS "" CACHE PATH "devkitPro's Switch portlibs (SDL2, EGL, FreeType)")

set(Q ${QS_SRC}/Quake)
set(SOURCES
	strlcat.c strlcpy.c
	gl_refrag.c gl_rlight.c gl_rmain.c gl_fog.c gl_rmisc.c r_part.c r_world.c gl_screen.c gl_sky.c gl_warp.c gl_vidsdl.c
	gl_draw.c image.c gl_texmgr.c gl_mesh.c r_sprite.c r_alias.c r_brush.c gl_model.c
	in_sdl.c
	snd_dma.c snd_mix.c snd_mem.c bgmusic.c snd_codec.c snd_flac.c snd_wave.c snd_vorbis.c snd_opus.c snd_mpg123.c
	snd_mp3tag.c snd_mikmod.c snd_modplug.c snd_xmp.c snd_umx.c snd_sdl.c cd_sdl.c
	net_dgrm.c net_loop.c net_main.c
	chase.c cl_demo.c cl_input.c cl_main.c cl_parse.c cl_tent.c console.c keys.c menu.c sbar.c view.c wad.c cmd.c
	common.c miniz.c crc.c cvar.c cfgfile.c host.c host_cmd.c mathlib.c pr_cmds.c pr_edict.c pr_exec.c sv_main.c
	sv_move.c sv_phys.c sv_user.c world.c zone.c
	pl_linux.c sys_sdl_unix.c
	glad/glad.c
	# the port: main_qs_nx.c replaces main_sdl.c, net_qs_nx.c replaces net_bsd.c and net_udp.c (no network play)
	nx/main_qs_nx.c nx/net_qs_nx.c
	nx/nx_hal_ounze.c nx/nx_net.c nx/nx_s1_window.c nx/nx_i18n.cpp nx/nx_ui.cpp nx/nxq_launcher.cpp
)
list(TRANSFORM SOURCES PREPEND "${Q}/")

add_executable(quake ${SOURCES})   # quake.elf
target_include_directories(quake PRIVATE "${Q}" "${VORBIS_DIR}/include" "${FT_INCLUDE}" "${OUNZE_DIR}/include" "${PORTLIBS}/include")
set_source_files_properties("${Q}/nx/nx_ui.cpp" PROPERTIES INCLUDE_DIRECTORIES "${STB_DIR}")
target_compile_definitions(quake PRIVATE NDEBUG NXQ_QS USE_SDL2 SDL_FRAMEWORK USE_CODEC_WAVE USE_CODEC_VORBIS USE_CODEC_UMX)
set(Q_CFLAGS -std=gnu11 -O3 -g -Wall -fno-strict-aliasing -Wno-unused-function)
set(Q_CXXFLAGS -std=gnu++17 -O2 -g -Wall -fno-rtti -fno-exceptions)
target_compile_options(quake PRIVATE "$<$<COMPILE_LANGUAGE:C>:${Q_CFLAGS}>" "$<$<COMPILE_LANGUAGE:CXX>:${Q_CXXFLAGS}>")
target_link_directories(quake PRIVATE "${PORTLIBS}/lib")
target_link_options(quake PRIVATE
	-Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create
	-Wl,--wrap=__nx_gpu_exit -Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll)
separate_arguments(FT_LIST UNIX_COMMAND "${FT_LIBS}")
target_link_libraries(quake
	"${VORBIS_DIR}/lib/libvorbisfile.a" "${VORBIS_DIR}/lib/libvorbis.a" "${VORBIS_DIR}/lib/libogg.a"
	"${OUNZE_DIR}/lib/libounze.a" -lSDL2 -lEGL -lglapi -ldrm_nouveau ${FT_LIST} -lnx -lm -lstdc++)
