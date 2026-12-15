# SPDX-License-Identifier: GPL-3.0-or-later
# ounze-rtcw: iortcw's single-player engine for Nintendo Switch 2 (libounce) and Switch (libnx).
# Configured twice by build.sh:
#   STAGE=modules  the game modules qagame, cgame and ui as static libraries (then isolated by tools/isolate_module.sh)
#   STAGE=engine   the program: engine, OpenGL 1 renderer, the isolated modules, the console layer, the launcher
# Inputs: IORTCW (patched iortcw tree), RTCW_TARGET (switch2 | switch1), and for the engine SDL2_INCLUDE_DIR,
# SDL2_LIBS, GL_LIBS, MODULE_OBJECTS (lists separated by ;).
cmake_minimum_required(VERSION 3.13)
project(ounze_rtcw C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_EXTENSIONS ON)

set(C ${IORTCW}/SP/code)
if(NOT EXISTS ${C}/qcommon/q_shared.h)
	message(FATAL_ERROR "IORTCW must point at the iortcw tree (no ${C}/qcommon/q_shared.h)")
endif()

set(RTCW_VERSION "1.51c-ounze" CACHE STRING "Version string")
# Common to every part, as iortcw's Makefile sets them for Linux (BASE_CFLAGS), without x86 bits.
# -fsigned-char: id's code was written for x86, where char is signed; on AArch64 it is unsigned (vitaRTCW and other
# ARM ports of this code build with it too).
set(BASE_FLAGS -fsigned-char -Wall -fno-strict-aliasing -Wno-unused-but-set-variable -Wno-unused-variable
	-Wno-format-truncation -Wno-stringop-truncation -Wno-misleading-indentation -Wno-dangling-pointer -Wno-array-bounds
	-Wno-maybe-uninitialized -Wno-format-overflow -Wno-restrict -Wno-char-subscripts
	$<$<COMPILE_LANGUAGE:C>:-Wno-incompatible-pointer-types -Wno-int-conversion -Wno-implicit-function-declaration>)
set(BASE_DEFS NO_VM_COMPILED "PRODUCT_VERSION=\"${RTCW_VERSION}\"")

if(STAGE STREQUAL "modules")
	# iortcw: OPTIMIZEVM = -O3 for the modules. GAMEDLL/QAGAME, CGAMEDLL/CGAME and UI as in DO_*_CC.
	set(G ${C}/game)
	set(QAGAME_SRC
		g_main.c ai_cast.c ai_cast_characters.c ai_cast_debug.c ai_cast_events.c ai_cast_fight.c
		ai_cast_func_attack.c ai_cast_func_boss1.c ai_cast_funcs.c ai_cast_script_actions.c ai_cast_script.c
		ai_cast_script_ents.c ai_cast_sight.c ai_cast_think.c ai_chat.c ai_cmd.c ai_dmnet.c ai_dmq3.c ai_main.c
		ai_team.c bg_animation.c bg_misc.c bg_pmove.c bg_slidemove.c bg_lib.c g_active.c g_alarm.c g_bot.c
		g_client.c g_cmds.c g_combat.c g_items.c g_mem.c g_misc.c g_missile.c g_mover.c g_props.c g_save.c
		g_script_actions.c g_script.c g_session.c g_spawn.c g_svcmds.c g_target.c g_team.c g_tramcar.c
		g_trigger.c g_utils.c g_weapon.c g_syscalls.c)
	list(TRANSFORM QAGAME_SRC PREPEND ${G}/)
	set(CGAME_SRC
		cg_main.c cg_consolecmds.c cg_draw.c cg_drawtools.c cg_effects.c cg_ents.c cg_event.c cg_flamethrower.c
		cg_info.c cg_localents.c cg_marks.c cg_newdraw.c cg_particles.c cg_players.c cg_playerstate.c
		cg_predict.c cg_scoreboard.c cg_servercmds.c cg_snapshot.c cg_sound.c cg_trails.c cg_view.c
		cg_weapons.c cg_syscalls.c)
	list(TRANSFORM CGAME_SRC PREPEND ${C}/cgame/)
	list(APPEND CGAME_SRC ${G}/bg_animation.c ${G}/bg_misc.c ${G}/bg_pmove.c ${G}/bg_slidemove.c ${G}/bg_lib.c
		${C}/ui/ui_shared.c)
	set(UI_SRC ${C}/ui/ui_main.c ${C}/ui/ui_atoms.c ${C}/ui/ui_gameinfo.c ${C}/ui/ui_players.c ${C}/ui/ui_shared.c
		${C}/ui/ui_syscalls.c ${G}/bg_misc.c ${G}/bg_lib.c)
	foreach(m qagame cgame ui)
		string(TOUPPER ${m} M)
		add_library(rtcw_${m} STATIC ${${M}_SRC} ${C}/qcommon/q_math.c ${C}/qcommon/q_shared.c)
		target_compile_options(rtcw_${m} PRIVATE ${BASE_FLAGS} -O3 -fno-data-sections)
		target_compile_definitions(rtcw_${m} PRIVATE ${BASE_DEFS})
	endforeach()
	target_compile_definitions(rtcw_qagame PRIVATE GAMEDLL QAGAME)
	target_compile_definitions(rtcw_cgame PRIVATE CGAMEDLL CGAME)
	target_compile_definitions(rtcw_ui PRIVATE UI)
	return()
endif()

# ------------------------------------------------------------------ engine
set(CLIENT_SRC
	client/cl_cgame.c client/cl_cin.c client/cl_console.c client/cl_input.c client/cl_keys.c client/cl_main.c
	client/cl_net_chan.c client/cl_parse.c client/cl_scrn.c client/cl_ui.c client/cl_avi.c
	qcommon/cm_load.c qcommon/cm_patch.c qcommon/cm_polylib.c qcommon/cm_test.c qcommon/cm_trace.c
	qcommon/cmd.c qcommon/common.c qcommon/cvar.c qcommon/files.c qcommon/md4.c qcommon/md5.c qcommon/msg.c
	qcommon/net_chan.c qcommon/huffman.c
	client/snd_adpcm.c client/snd_dma.c client/snd_mem.c client/snd_mix.c client/snd_wavelet.c client/snd_main.c
	client/snd_codec.c client/snd_codec_wav.c client/snd_openal.c
	server/sv_bot.c server/sv_ccmds.c server/sv_client.c server/sv_game.c server/sv_init.c server/sv_main.c
	server/sv_net_chan.c server/sv_snapshot.c server/sv_world.c
	qcommon/q_math.c qcommon/q_shared.c
	zlib-1.2.11/unzip.c zlib-1.2.11/ioapi.c qcommon/puff.c qcommon/vm.c qcommon/vm_interpreted.c
	zlib-1.2.11/adler32.c zlib-1.2.11/crc32.c zlib-1.2.11/inffast.c zlib-1.2.11/inflate.c zlib-1.2.11/inftrees.c
	zlib-1.2.11/zutil.c
	sdl/sdl_input.c sdl/sdl_snd.c
	sys/con_log.c sys/sys_main.c
	# the port (overlay/)
	sys/sys_switch.c sys/net_switch.c sys/sys_static_vm.c sys/con_switch.c)
list(TRANSFORM CLIENT_SRC PREPEND ${C}/)
file(GLOB BOTLIB_SRC ${C}/botlib/*.c)
set(SPLINES_SRC math_angles.cpp math_matrix.cpp math_quaternion.cpp math_vector.cpp q_parse.cpp splines.cpp
	util_str.cpp)
list(TRANSFORM SPLINES_SRC PREPEND ${C}/splines/)
set(RENDERER_SRC
	tr_animation.c tr_backend.c tr_bsp.c tr_cmds.c tr_cmesh.c tr_curve.c tr_flares.c tr_font.c tr_image.c
	tr_image_bmp.c tr_image_jpg.c tr_image_pcx.c tr_image_png.c tr_image_tga.c tr_init.c tr_light.c tr_main.c
	tr_marks.c tr_mesh.c tr_model.c tr_model_iqm.c tr_noise.c tr_scene.c tr_shade.c tr_shade_calc.c tr_shader.c
	tr_shadows.c tr_sky.c tr_surface.c tr_world.c)
list(TRANSFORM RENDERER_SRC PREPEND ${C}/renderer/)
list(APPEND RENDERER_SRC ${C}/sdl/sdl_gamma.c ${C}/sdl/sdl_glimp.c)
set(JPEG_SRC jaricom.c jcapimin.c jcapistd.c jcarith.c jccoefct.c jccolor.c jcdctmgr.c jchuff.c jcinit.c jcmainct.c
	jcmarker.c jcmaster.c jcomapi.c jcparam.c jcprepct.c jcsample.c jctrans.c jdapimin.c jdapistd.c jdarith.c
	jdatadst.c jdatasrc.c jdcoefct.c jdcolor.c jddctmgr.c jdhuff.c jdinput.c jdmainct.c jdmarker.c jdmaster.c
	jdmerge.c jdpostct.c jdsample.c jdtrans.c jerror.c jfdctflt.c jfdctfst.c jfdctint.c jidctflt.c jidctfst.c
	jidctint.c jmemmgr.c jmemnobs.c jquant1.c jquant2.c jutils.c)
list(TRANSFORM JPEG_SRC PREPEND ${C}/jpeg-8c/)
set(PORT_SRC ${C}/switch/nx_rtcw.c ${C}/switch/nx_hal.c ${C}/switch/nx_threads.c ${C}/switch/nx_i18n.c
	${C}/switch/nx_ui.cpp ${C}/switch/nx_launcher.cpp)
if(RTCW_NATIVE_TEST)   # a compile and link check on a PC: the console layer is replaced by stubs
	set(PORT_SRC ${C}/switch/nx_rtcw.c ${CMAKE_CURRENT_SOURCE_DIR}/tools/native_stubs.c)
endif()

# FreeType for the launcher's text: iortcw's own copy (2.9), with its default modules and no outside libraries.
set(FT ${C}/freetype-2.9/src)
set(FT_SRC base/ftsystem.c base/ftdebug.c base/ftinit.c base/ftbase.c base/ftbbox.c base/ftbdf.c base/ftbitmap.c
	base/ftcid.c base/ftfntfmt.c base/ftfstype.c base/ftgasp.c base/ftglyph.c base/ftgxval.c base/ftlcdfil.c base/ftmm.c
	base/ftotval.c base/ftpatent.c base/ftpfr.c base/ftstroke.c base/ftsynth.c base/fttype1.c base/ftwinfnt.c
	truetype/truetype.c type1/type1.c cff/cff.c cid/type1cid.c pfr/pfr.c type42/type42.c winfonts/winfnt.c pcf/pcf.c
	bdf/bdf.c sfnt/sfnt.c autofit/autofit.c pshinter/pshinter.c raster/raster.c smooth/smooth.c cache/ftcache.c
	gzip/ftgzip.c lzw/ftlzw.c bzip2/ftbzip2.c psaux/psaux.c psnames/psnames.c)
list(TRANSFORM FT_SRC PREPEND ${FT}/)
add_library(rtcw_freetype STATIC ${FT_SRC})
target_include_directories(rtcw_freetype PUBLIC ${C}/freetype-2.9/include)
target_compile_definitions(rtcw_freetype PRIVATE FT2_BUILD_LIBRARY)
target_compile_options(rtcw_freetype PRIVATE -O2 -w)

add_executable(rtcw ${CLIENT_SRC} ${BOTLIB_SRC} ${SPLINES_SRC} ${RENDERER_SRC} ${JPEG_SRC} ${PORT_SRC} ${MODULE_OBJECTS})
set_target_properties(rtcw PROPERTIES OUTPUT_NAME rtcw SUFFIX ".elf" LINKER_LANGUAGE CXX)
target_include_directories(rtcw PRIVATE ${SDL2_INCLUDE_DIR} ${C}/zlib-1.2.11 ${C}/jpeg-8c)
target_compile_definitions(rtcw PRIVATE ${BASE_DEFS} USE_ICON USE_INTERNAL_JPEG NO_GZIP OUNZE_STATIC_VMS IOAPI_NO_64
	$<$<COMPILE_LANGUAGE:C>:_GNU_SOURCE>)
# iortcw: OPTIMIZE = -O3 -ffast-math for the engine and renderer.
target_compile_options(rtcw PRIVATE ${BASE_FLAGS} -O3 -ffast-math
	$<$<COMPILE_LANGUAGE:CXX>:-Wno-write-strings -fpermissive -Wno-narrowing>)
set_source_files_properties(${BOTLIB_SRC} PROPERTIES COMPILE_DEFINITIONS BOTLIB)
set_source_files_properties(${C}/switch/nx_hal.c ${C}/switch/nx_threads.c ${C}/switch/nx_i18n.c
	${C}/switch/nx_ui.cpp ${C}/switch/nx_launcher.cpp PROPERTIES COMPILE_OPTIONS "-Wno-error")

# The thread tracker and the exit trace wrap these at link time (nx_threads.c, nx_hal.c).
if(NOT RTCW_NATIVE_TEST)
target_link_options(rtcw PRIVATE
	-Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create
	-Wl,--wrap=__nx_gpu_exit -Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll
	-Wl,-Map,${CMAKE_BINARY_DIR}/rtcw.map)
endif()
target_link_libraries(rtcw PRIVATE rtcw_freetype ${SDL2_LIBS} ${GL_LIBS})
