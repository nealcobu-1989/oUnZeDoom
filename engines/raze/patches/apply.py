#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Patches for the Raze port to Switch 2 (and Switch). Idempotent: each patch is applied once.
# Same style as oUnZeDoom's port/patches/apply.py: small, tagged text replacements. A patch that no longer matches stops
# the build with a clear message. Tags start with NX2PORT, as in the UZDoom port, so the two can be compared.
#
# Not carried over from the UZDoom port, on purpose: the abseil patches (Raze has no abseil), the menu patches written
# for UZDoom's menus, and every patch that came from UZDoom NX2 / RDoom NX (perf-*, stab-*, s1vk-*).
import sys, os, re, shutil
if len(sys.argv) < 2: sys.exit('usage: apply.py <raze build tree> [<pristine raze tree>]')
ROOT = sys.argv[1]
# With a pristine tree, every patched file is rebuilt from the pristine copy and written to the build tree only when
# its content changes, so later versions of a patch take effect and unchanged files keep their time stamps (the
# build stays incremental). Files patched by an earlier run but not by this one are restored from the pristine copy.
PRISTINE = sys.argv[2] if len(sys.argv) > 2 else None
ok = True
_cache = {}
def P(path): return os.path.join(ROOT, path)
def rd(f):
    if f in _cache: return _cache[f]
    src = os.path.join(PRISTINE, f) if PRISTINE else P(f)
    with open(src, 'r', encoding='utf-8', newline='') as h: return h.read()
def wr(f, s):
    if PRISTINE: _cache[f] = s; return
    with open(P(f), 'w', encoding='utf-8', newline='') as h: h.write(s)
def flush():
    if not PRISTINE: return
    man = P('.nx2port-files')
    old = set(open(man).read().split('\n')) - {''} if os.path.exists(man) else set()
    for f, s in _cache.items():
        cur = open(P(f), 'r', encoding='utf-8', newline='').read() if os.path.exists(P(f)) else None
        if cur != s:
            with open(P(f), 'w', encoding='utf-8', newline='') as h: h.write(s)
            print('written', f)
    for f in old - set(_cache):
        if os.path.exists(os.path.join(PRISTINE, f)):
            shutil.copyfile(os.path.join(PRISTINE, f), P(f)); print('restored', f)
    with open(man, 'w') as h: h.write('\n'.join(sorted(_cache)) + '\n')
def nl(s, ref):  # keep the file's own line endings
    return s.replace('\n', '\r\n') if '\r\n' in ref else s
def has_tag(s, tag): return re.search(re.escape(tag) + r'(?![\w-])', s) is not None   # whole tag, not a prefix
def rep(f, old, new, tag):
    global ok
    s = rd(f)
    if has_tag(s, tag): return
    o = nl(old, s); n = nl(new, s)
    if s.count(o) != 1:
        print(f'FAILED {f}: {tag} ({s.count(o)} matches)'); ok = False; return
    wr(f, s.replace(o, n)); print(f'ok {f}: {tag}')
def append(f, text, tag):
    s = rd(f)
    if has_tag(s, tag): return
    wr(f, s + nl(text, s)); print(f'ok {f}: {tag}')

SC = 'source/CMakeLists.txt'
PLAT = 'common/platform/posix/switch2'

# ---------------------------------------------------------------- overlay: our platform files, ZMusic decoders, strings
ov = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'overlay')
for base, dirs, files in os.walk(ov):
    for fn in files:
        src = os.path.join(base, fn)
        dst = os.path.join(ROOT, os.path.relpath(src, ov))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if not os.path.exists(dst) or open(src, 'rb').read() != open(dst, 'rb').read():
            shutil.copyfile(src, dst); print('overlay', os.path.relpath(src, ov))

# ---------------------------------------------------------------- 1. global settings for devkitPro's newlib
rep('CMakeLists.txt', 'project(Raze)\n',
    'project(Raze)\n\nif(NINTENDO_SWITCH) # NX2PORT global\n\tadd_compile_definitions(_GNU_SOURCE)\n'
    '\tset(VULKAN_USE_XLIB OFF CACHE BOOL "" FORCE)\n'
    '\tset(BUILD_SHARED_LIBS OFF CACHE INTERNAL "" FORCE)\n'
    '\tinclude_directories(SYSTEM "${DEVKITPRO}/portlibs/switch/include")\n'
    '\tif(NOT NINTENDO_SWITCH2) # NX2PORT compat-inc: libnx has no dlfcn.h (libounce does)\n'
    '\t\tinclude_directories(BEFORE SYSTEM "${CMAKE_SOURCE_DIR}/source/common/platform/posix/switch2/compat")\n'
    '\tendif()\nendif()\n', 'NX2PORT global')
rep('libraries/lzma/C/CpuArch.c', '#include <sys/auxv.h>\n\n#define USE_HWCAP\n',
    '#ifndef __SWITCH__ // NX2PORT auxv\n#include <sys/auxv.h>\n#define USE_HWCAP\n#endif\n', 'NX2PORT auxv')

# ---------------------------------------------------------------- 2. libraries: ZWidget and Discord are not built
# ZWidget only has Win32, Cocoa and SDL2 back ends; the console uses its own launcher and error screen.
rep('CMakeLists.txt', 'add_subdirectory( libraries/ZWidget )\n',
    'if( NOT NINTENDO_SWITCH ) # NX2PORT nozwidget\n\tadd_subdirectory( libraries/ZWidget )\nendif()\n', 'NX2PORT nozwidget')
rep(SC, 'list( APPEND PROJECT_LIBRARIES "zwidget" )\n',
    'if( NOT NINTENDO_SWITCH ) # NX2PORT nozwidget-link\n\tlist( APPEND PROJECT_LIBRARIES "zwidget" )\nendif()\n', 'NX2PORT nozwidget-link')
# Discord rich presence: nothing to talk to on a console (the brief: disable discordrpc).
rep('CMakeLists.txt', 'add_subdirectory( libraries/discordrpc EXCLUDE_FROM_ALL )\n',
    'if( NOT NINTENDO_SWITCH ) # NX2PORT nodiscord-dir\n\tadd_subdirectory( libraries/discordrpc EXCLUDE_FROM_ALL )\nendif()\n',
    'NX2PORT nodiscord-dir')
rep('CMakeLists.txt', 'set( DRPC_LIBRARIES discord-rpc )\nset( DRPC_LIBRARY discord-rpc )\n',
    'if( NINTENDO_SWITCH ) # NX2PORT nodrpc-lib\n\tset( DRPC_LIBRARIES "" )\n\tset( DRPC_LIBRARY "" )\nelse()\n'
    '\tset( DRPC_LIBRARIES discord-rpc )\n\tset( DRPC_LIBRARY discord-rpc )\nendif()\n', 'NX2PORT nodrpc-lib')
rp = 'source/common/thirdparty/richpresence.cpp'
s = rd(rp)
if 'NX2PORT nodiscord-src' not in s:
    i = s.index('#include')
    s = (s[:i] + nl('#ifdef __SWITCH__ // NX2PORT nodiscord-src: no Discord on the console\n'
                    'void I_UpdateDiscordPresence(bool SendPresence, const char* curstatus, const char* appid, const char* steamappid) {}\n'
                    '#else\n', s) + s[i:] + nl('\n#endif // NX2PORT nodiscord-src\n', s))
    wr(rp, s); print('ok', rp, 'NX2PORT nodiscord-src')

# ZMusic: Raze links an external ZMusic. On the console it is the copy vendored by UZDoom (1.3.0, fetched by the build
# script into libraries/ZMusic), built statically with our built-in decoders, exactly as in oUnZeDoom.
# ZMusic is added after Raze's own source directory: its CMake utilities redefine require_stricmp() and friends with
# other arguments, which would break Raze's calls. The zmusic target can be named before it exists.
rep('CMakeLists.txt', 'add_subdirectory( source )\n',
    'if( NINTENDO_SWITCH ) # NX2PORT zmusic\n'
    '\tset( ZMUSIC_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libraries/ZMusic/include" )\n'
    '\tset( ZMUSIC_LIBRARIES zmusic )\n'
    '\tset( ZMUSIC_FOUND TRUE )\n'
    'endif()\n'
    'add_subdirectory( source )\n'
    'if( NINTENDO_SWITCH )\n'
    '\tadd_subdirectory( libraries/ZMusic )\n'
    'endif()\n', 'NX2PORT zmusic')
# Raze already has a miniz target (the same miniz.c with the same settings); ZMusic uses it.
rep('libraries/ZMusic/thirdparty/CMakeLists.txt', 'add_subdirectory(miniz)\n',
    'if(NOT TARGET miniz) # NX2PORT zm-miniz\n\tadd_subdirectory(miniz)\nendif()\n', 'NX2PORT zm-miniz')
rep(SC, 'else()\n\tfind_package( ZMusic REQUIRED )\nendif()\n',
    'elseif( NOT ZMUSIC_FOUND ) # NX2PORT zmusic-find\n\tfind_package( ZMusic REQUIRED )\nendif()\n', 'NX2PORT zmusic-find')
rep('libraries/ZMusic/thirdparty/fluidsynth/src/utils/fluid_sys.c',
    '        if(pthread_setschedparam(pthread_self(), SCHED_FIFO, &priority) == 0)\n',
    '        if(0) // NX2PORT sched\n', 'NX2PORT sched')
# NX2PORT drdecoder: ZMusic loads libsndfile and libmpg123 at run time, which the console can't do. A built-in decoder
# (overlay nx_drdecoder.cpp: stb_vorbis, dr_flac, dr_mp3, dr_wav) goes first. Blood's and Duke's CD music is Ogg.
rep('libraries/ZMusic/source/CMakeLists.txt', '\tdecoder/mpg123_decoder.cpp\n',
    '\tdecoder/mpg123_decoder.cpp\n\tdecoder/nx_drdecoder.cpp # NX2PORT drdecoder\n', 'NX2PORT drdecoder')
rep('libraries/ZMusic/source/decoder/sounddecoder.cpp', '#include "mpg123_decoder.h"\n',
    '#include "mpg123_decoder.h"\n#ifdef __SWITCH__ // NX2PORT drdecoder-inc\n#include "nx_drdecoder.h"\n#endif\n', 'NX2PORT drdecoder-inc')
rep('libraries/ZMusic/source/decoder/sounddecoder.cpp', '    SoundDecoder *decoder = NULL;\n    auto pos = reader->tell();\n',
    '    SoundDecoder *decoder = NULL;\n    auto pos = reader->tell();\n\n#ifdef __SWITCH__ // NX2PORT drdecoder-first\n'
    '\tdecoder = NX_CreateDrDecoder(reader);\n\tif (decoder)\n\t\treturn decoder;\n\treader->seek(pos, SEEK_SET);\n#endif\n',
    'NX2PORT drdecoder-first')
# MIDI: the soundfont list is split at ':' on POSIX, which cuts 'romfs:/soundfonts/raze.sf2' in two.
rep('libraries/ZMusic/source/mididevices/music_fluidsynth_mididevice.cpp',
    '#ifdef _WIN32\n\tconst char* const delim = ";";\n#else\n\tconst char* const delim = ":";\n#endif\n',
    '#if defined(_WIN32) || defined(__SWITCH__) // NX2PORT sf2-delim\n\tconst char* const delim = ";";\n#else\n\tconst char* const delim = ":";\n#endif\n', 'NX2PORT sf2-delim')

# ---------------------------------------------------------------- 3. optional libvpx (VP8/VP9 movies)
rep(SC, '	message( SEND_ERROR "Could not find libvpx" )',
    '	message( STATUS "NX2PORT: libvpx not found, VPX movies disabled" )', 'NX2PORT: libvpx')
mp = 'source/common/cutscenes/movieplayer.cpp'
rep(mp, '#include <vpx/vpx_decoder.h>\n#include <vpx/vp8dx.h>\n',
    '#ifdef USE_LIBVPX // NX2PORT vpx-inc\n#include <vpx/vpx_decoder.h>\n#include <vpx/vp8dx.h>\n#endif\n', 'NX2PORT vpx-inc')
s = rd(mp)
if 'NX2PORT vpx-class' not in s:
    a = s.index('class VpxPlayer : public MoviePlayer')
    b = s.index('struct AudioData')
    e = s.rindex('};', a, b) + 2
    stub = ('\n#else // NX2PORT vpx-class\n'
            'class VpxPlayer : public MoviePlayer\n{\npublic:\n\tint soundtrack = -1;\n'
            '\tVpxPlayer(FileReader&, TArray<int>&, int, int, FString& error) { error = "VPX video is not supported in this build"; }\n'
            '\tbool isvalid() { return false; }\n\tbool Frame(uint64_t) override { return false; }\n'
            '\tFTextureID GetTexture() override { return FTextureID(); }\n};\n#endif\n')
    s = s[:a] + nl('#ifdef USE_LIBVPX\n', s) + s[a:e] + nl(stub, s) + s[e:]
    wr(mp, s); print('ok', mp, 'NX2PORT vpx-class')

# NX2PORT ogv-*: Ogg Theora cutscenes (.ogv) through FFmpeg from devkitPro's portlibs (overlay nx_ogvplayer.inc).
# Blood: Refreshed Supply ships the cutscenes of Death Wish and MARROW only as .ogv while their .INI files name .smk
# files, so a missing video is also looked for with the .ogv extension.
rep(mp, 'MoviePlayer* OpenMovie(const char* filename, TArray<int>& ans, const int* frameticks, int flags, FString& error)\n',
    '#if defined(__SWITCH__) && defined(NX_HAVE_FFMPEG) // NX2PORT ogv-player\n#include "nx_ogvplayer.inc"\n#endif\n'
    'MoviePlayer* OpenMovie(const char* filename, TArray<int>& ans, const int* frameticks, int flags, FString& error)\n', 'NX2PORT ogv-player')
rep(mp, '	if (!fr.isOpen()) fr = fileSystem.ReopenFileReader(filename);\n',
    '	if (!fr.isOpen()) fr = fileSystem.ReopenFileReader(filename);\n'
    '#if defined(__SWITCH__) && defined(NX_HAVE_FFMPEG) // NX2PORT ogv-fallback\n'
    '	FString nxogvname;\n'
    '	if (!fr.isOpen())\n'
    '	{\n'
    '		nxogvname = StripExtension(filename);\n'
    '		nxogvname += ".ogv";\n'
    '		fr = fileSystem.ReopenFileReader(nxogvname.GetChars());\n'
    '		if (fr.isOpen()) filename = nxogvname.GetChars();\n'
    '	}\n'
    '#endif\n', 'NX2PORT ogv-fallback')
rep(mp, '	else if (!memcmp(id, "DKIF\\0\\0 \\0VP80", 12) || !memcmp(id, "DKIF\\0\\0 \\0VP90", 12))\n',
    '#if defined(__SWITCH__) && defined(NX_HAVE_FFMPEG) // NX2PORT ogv-open\n'
    '	else if (!memcmp(id, "OggS", 4))\n'
    '	{\n'
    '		fr.Close();\n'
    '		auto anm = new OgvPlayer(filename, flags, error);\n'
    '		if (!anm->isvalid())\n'
    '		{\n'
    '			delete anm;\n'
    '			return nullptr;\n'
    '		}\n'
    '		return anm;\n'
    '	}\n'
    '#endif\n'
    '	else if (!memcmp(id, "DKIF\\0\\0 \\0VP80", 12) || !memcmp(id, "DKIF\\0\\0 \\0VP90", 12))\n', 'NX2PORT ogv-open')
# AnimTexture's RGB format never advanced its source pointer (every pixel became the first one). Nothing upstream uses
# it; the .ogv player does.
rep('source/common/textures/animtexture.cpp',
    '				dpix[3] = 255;\n\n				dpix += 4;\n			}\n		}\n		else if (pixelformat == Paletted)\n',
    '				dpix[3] = 255;\n\n				dpix += 4;\n				img += 3; // NX2PORT animtex-rgb\n			}\n		}\n		else if (pixelformat == Paletted)\n',
    'NX2PORT animtex-rgb')

# ---------------------------------------------------------------- 4. Vulkan: Nintendo VI surface and no dynamic loader
# volk.c is identical in UZDoom and Raze, so these are the UZDoom port's patches unchanged.
V = 'libraries/ZVulkan/src/volk/volk.c'
rep(V, '#if defined(VULKAN_USE_XLIB)\n',
    '#if defined(__SWITCH__) // NX2PORT volk-plat\n#define VK_USE_PLATFORM_VI_NN\n#elif defined(VULKAN_USE_XLIB)\n', 'NX2PORT volk-plat')
rep(V, '#else\n#	include <dlfcn.h>\n#endif\n',
    '#elif !defined(__SWITCH__) // NX2PORT volk-dl\n#	include <dlfcn.h>\n#endif\n', 'NX2PORT volk-dl')
rep(V, '#else\n	void* module = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);\n',
    '#elif defined(__SWITCH__) // NX2PORT volk-init\n	extern PFN_vkVoidFunction VKAPI_CALL ounce_vkGetInstanceProcAddr(VkInstance, const char*);\n'
    '	void* module = NULL;\n	vkGetInstanceProcAddr = ounce_vkGetInstanceProcAddr;\n'
    '#else\n	void* module = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);\n', 'NX2PORT volk-init')
rep(V, '		dlclose(loadedModule);\n', '#ifndef __SWITCH__ // NX2PORT volk-close\n		dlclose(loadedModule);\n#endif\n', 'NX2PORT volk-close')
rep('libraries/ZVulkan/include/zvulkan/vulkaninstance.h',
    '#elif defined(__APPLE__)\n#define VK_USE_PLATFORM_MACOS_MVK\n#define VK_USE_PLATFORM_METAL_EXT\n#endif\n',
    '#elif defined(__APPLE__)\n#define VK_USE_PLATFORM_MACOS_MVK\n#define VK_USE_PLATFORM_METAL_EXT\n#elif defined(__SWITCH__) // NX2PORT vkinst\n#define VK_USE_PLATFORM_VI_NN\n#endif\n',
    'NX2PORT vkinst')
# Switch 1 with the Mesa SDK: volk's global function pointers get a prefix, because the SDK's static libvulkan.a
# defines the same names as functions (same as the UZDoom port; our own patch).
vh = 'libraries/ZVulkan/include/zvulkan/volk/volk.h'
t = rd(vh)
if 'NX2PORT s1-volkprefix' not in t:
    names = sorted(set(n for pfn, n in re.findall(r'^extern PFN_(\w+) (\w+);', t, re.M) if pfn == n))
    block = ('#if defined(__SWITCH__) && !defined(__SWITCH2__) /* NX2PORT s1-volkprefix */\n' +
             ''.join('#define %s nxvolk_%s\n' % (n, n) for n in names) + '#endif\n')
    a = '#ifndef VOLK_H_\n#define VOLK_H_\n'
    if t.count(nl(a, t)) != 1 or len(names) < 300:
        print('FAILED', vh, 'NX2PORT s1-volkprefix'); ok = False
    else:
        wr(vh, t.replace(nl(a, t), nl(a + block, t))); print('ok', vh, 'NX2PORT s1-volkprefix (%d names)' % len(names))

# ---------------------------------------------------------------- 5. the platform layer: posix/switch2
rep(SC, '	# Non-Windows version also needs SDL except native OS X backend\n	if( NOT APPLE OR NOT OSX_COCOA_BACKEND )\n',
    '	# Non-Windows version also needs SDL except native OS X backend\n'
    '	if( NINTENDO_SWITCH ) # NX2PORT nosdl: no SDL at all, OpenAL Soft talks to audout itself\n'
    '	elseif( NOT APPLE OR NOT OSX_COCOA_BACKEND )\n', 'NX2PORT nosdl')
rep(SC, 'if( HAVE_MMX )\n\tadd_definitions( -DHAVE_MMX=1 )\n',
    'if( NINTENDO_SWITCH ) # NX2PORT plat\n'
    '	set( SYSTEM_SOURCES_DIR common/platform/posix common/platform/posix/switch2 )\n'
    '	set( PLAT_NX2_SOURCES\n'
    f'		{PLAT}/nx_hal.c\n'
    f'		{PLAT}/nx_threads.c\n'
    f'		{PLAT}/nx_egl_stubs.c\n'
    f'		{PLAT}/nx_launcher.cpp\n'
    f'		{PLAT}/nx_grpinfo.cpp\n'
    f'		{PLAT}/nx_ui.cpp\n'
    f'		{PLAT}/nx_i18n.cpp\n'
    f'		{PLAT}/nx_input.cpp\n'
    f'		{PLAT}/hardware.cpp\n'
    f'		{PLAT}/i_gui.cpp\n'
    f'		{PLAT}/i_main.cpp\n'
    f'		{PLAT}/i_system.cpp\n'
    f'		{PLAT}/i_specialpaths.cpp\n'
    f'		{PLAT}/st_start.cpp\n'
    f'		{PLAT}/switchvideo.cpp )\n'
    '	set( SYSTEM_SOURCES ${PLAT_POSIX_SOURCES} ${PLAT_NX2_SOURCES} )\n'
    '	set( OTHER_SYSTEM_SOURCES ${PLAT_WIN32_SOURCES} ${PLAT_OSX_SOURCES} ${PLAT_COCOA_SOURCES} ${PLAT_SDL_SOURCES} ${PLAT_UNIX_SOURCES} )\n'
    '	if( NX_EXTRA_INCLUDE ) # Switch 1 with the Mesa SDK: its EGL/GL headers first\n'
    '		include_directories( BEFORE SYSTEM "${NX_EXTRA_INCLUDE}" )\n'
    '	endif()\n'
    '	if( NX_HAVE_EGL )\n'
    '		add_compile_definitions( NX_HAVE_EGL=1 )\n'
    '	endif()\n'
    'endif()\n\nif( HAVE_MMX )\n\tadd_definitions( -DHAVE_MMX=1 )\n', 'NX2PORT plat')
# The PC launcher (ZWidget) and the ZWidget error and network windows are left out; widgetresourcedata.cpp stays
# (it only loads the engine's fonts for them). FModule (i_module.cpp) comes from ZMusic 1.3's loader, the same code.
rep(SC, 'set( GAME_NONPCH_SOURCES ${GAME_SOURCES} )\n',
    'if( NINTENDO_SWITCH ) # NX2PORT nolauncher\n'
    '	list( FILTER GAME_SOURCES EXCLUDE REGEX "^launcher/.*\\\\.cpp$|^common/widgets/(errorwindow|netstartwindow)\\\\.cpp$|^common/utility/i_module\\\\.cpp$" )\n'
    '	list( FILTER PCH_SOURCES EXCLUDE REGEX "^launcher/.*\\\\.cpp$|^common/widgets/(errorwindow|netstartwindow)\\\\.cpp$|^common/utility/i_module\\\\.cpp$" )\n'
    'endif()\n'
    'set( GAME_NONPCH_SOURCES ${GAME_SOURCES} )\n', 'NX2PORT nolauncher')
# Linking: OunceVK (renamed copy, see build.sh) or Mesa (NX_GFX_LIBS), FreeType for the launcher, libnx/libounce.
# nx_threads.c wraps thread creation; nx_hal.c wraps libounce's last exit steps for the exit trace.
rep(SC, 'target_link_libraries( ${PROJECT_NAME} ${PROJECT_LIBRARIES} ${ZMUSIC_LIBRARIES} lzma )\n',
    'target_link_libraries( ${PROJECT_NAME} ${PROJECT_LIBRARIES} ${ZMUSIC_LIBRARIES} lzma )\n'
    'if( NINTENDO_SWITCH ) # NX2PORT link\n'
    '	target_compile_definitions( ${PROJECT_NAME} PRIVATE __unix__=1 NX_APP_RAZE=1 )\n'
    '	target_link_directories( ${PROJECT_NAME} PRIVATE "${CMAKE_BINARY_DIR}/nx2libs" )\n'
    '	if( NOT NX_GFX_LIBS )\n'
    '		set( NX_GFX_LIBS "${CMAKE_BINARY_DIR}/nx2libs/libvulkan_nx.a" )\n'
    '	endif()\n'
    '	target_include_directories( ${PROJECT_NAME} PRIVATE "${DEVKITPRO}/portlibs/switch/include/freetype2" )\n'
    '	# FreeType (launcher text) from the portlibs; it and HarfBuzz need each other.\n'
    '	# FFmpeg (portlibs) for .ogv cutscenes.\n'
    '	target_compile_definitions( ${PROJECT_NAME} PRIVATE NX_HAVE_FFMPEG=1 )\n'
    '	target_link_libraries( ${PROJECT_NAME} ${NX_GFX_LIBS} -Wl,--start-group freetype harfbuzz -Wl,--end-group avformat avcodec swresample swscale avutil dav1d png z bz2 -lnx -lm )\n'
    '	target_link_options( ${PROJECT_NAME} PRIVATE -Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create )\n'
    '	target_link_options( ${PROJECT_NAME} PRIVATE -Wl,--wrap=__nx_gpu_exit -Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll )\n'
    'endif()\n', 'NX2PORT link')
# Precompiled header: the generated cmake_pch.hxx names g_pch.h by an MSYS path (/e/...) that devkitA64's Windows
# compiler cannot open. The same header is force-included instead (the UZDoom port builds without PCH too).
rep(SC, 'target_precompile_headers( ${PROJECT_NAME} PRIVATE g_pch.h )\n',
    'if( NINTENDO_SWITCH ) # NX2PORT nopch\n'
    '	target_compile_options( ${PROJECT_NAME} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include g_pch.h>" )\n'
    'else()\n'
    '	target_precompile_headers( ${PROJECT_NAME} PRIVATE g_pch.h )\n'
    'endif()\n', 'NX2PORT nopch')
# The Linux post-build step links "raze" next to the build; the console's executable is raze.elf. build.sh packages.
rep(SC, 'if( NOT WIN32 AND NOT APPLE )\n\tFILE( WRITE ${CMAKE_CURRENT_BINARY_DIR}/link-make',
    'if( NOT WIN32 AND NOT APPLE AND NOT NINTENDO_SWITCH ) # NX2PORT no-link-make\n\tFILE( WRITE ${CMAKE_CURRENT_BINARY_DIR}/link-make',
    'NX2PORT no-link-make')
# gl_load: no desktop OpenGL loader through SDL on the console. Switch 2 has no OpenGL renderer; Switch 1 gets the
# functions from Mesa's EGL (switchvideo.cpp).
gl = 'source/common/rendering/gl_load/gl_load.c'
rep(gl, '#if defined(__sgi) || defined (__sun) || defined(__unix__)\n#include <dlfcn.h>\n',
    '#if (defined(__sgi) || defined (__sun) || defined(__unix__)) && !defined(__SWITCH__) // NX2PORT glload\n#include <dlfcn.h>\n', 'NX2PORT glload')
rep(gl, '		#if defined(__sgi) || defined(__sun) || defined(__unix__) || defined(__HAIKU__)\n'
        '			void* SDL_GL_GetProcAddress(const char* proc);\n',
    '		#if defined(__SWITCH__) && defined(NX_HAVE_EGL) // NX2PORT glproc\n'
    '			void* nxgl_GetProcAddress(const char* proc);\n'
    '			#define IntGetProcAddress(name) nxgl_GetProcAddress((const char*)name)\n'
    '		#elif defined(__SWITCH__)\n'
    '			#define IntGetProcAddress(name) ((void*)0)\n'
    '		#elif defined(__sgi) || defined(__sun) || defined(__unix__) || defined(__HAIKU__)\n'
    '			void* SDL_GL_GetProcAddress(const char* proc);\n', 'NX2PORT glproc')
# Switch 1 (OpenGL through Mesa's EGL): Raze's own EGL platform header comes before Mesa's and only knows X11 for
# __unix__. The Switch types are the same as in Mesa's eglplatform.h for __SWITCH__ (same patch as the UZDoom port).
ep = 'source/common/rendering/gles/glad/include/EGL/eglplatform.h'
rep(ep, '#elif defined(__unix__) || defined(__APPLE__)\n\n/* X11 (tentative)  */\n',
    '#elif defined(__SWITCH__) /* NX2PORT egl-switch */\n\n'
    'typedef void            *EGLNativeDisplayType;\n'
    'typedef khronos_uint8_t *EGLNativePixmapType;\n'
    'typedef void            *EGLNativeWindowType;\n\n'
    '#ifndef EGL_CAST /* Mesa\'s egl.h expects the newer header\'s EGL_CAST */\n'
    '#if defined(__cplusplus)\n#define EGL_CAST(type, value) (static_cast<type>(value))\n#else\n#define EGL_CAST(type, value) ((type) (value))\n#endif\n#endif\n\n'
    '#elif defined(__unix__) || defined(__APPLE__)\n\n/* X11 (tentative)  */\n', 'NX2PORT egl-switch')

# NX2PORT devpath-abs: on the console a full path starts with a device ("sdmc:/switch/..."), not with "/".
rep('source/common/utility/cmdlib.cpp',
    "    if (IsSeperator(name[0])) return true;\n",
    "    if (IsSeperator(name[0])) return true;\n#ifdef __SWITCH__ // NX2PORT devpath-abs: \"sdmc:/...\"\n    {\n        const char *c = strchr(name, ':'), *s = strchr(name, '/');\n        if (c && c[1] == '/' && (!s || c < s)) return true;\n    }\n#endif\n",
    'NX2PORT devpath-abs')

# $PROGDIR is "romfs:/", so the fallback path came out as "romfs://soundfonts/raze.sf2". libounce's romfs refuses an empty
# path component: the soundfont was never found and MIDI music played through the OPL emulator.
rep('source/common/audio/music/i_soundfont.cpp',
    '		ProcessOneFile(NicePath("$PROGDIR/soundfonts/" GAMENAMELOWERCASE ".sf2").GetChars());\n',
    '#ifdef __SWITCH__ // NX2PORT romfs-soundfont\n'
    '		ProcessOneFile("romfs:/soundfonts/" GAMENAMELOWERCASE ".sf2");\n'
    '#else\n'
    '		ProcessOneFile(NicePath("$PROGDIR/soundfonts/" GAMENAMELOWERCASE ".sf2").GetChars());\n'
    '#endif\n', 'NX2PORT romfs-soundfont')

# ---------------------------------------------------------------- 6. Raze: where the games are, logs, start-up
# Search paths. On PC they come from raze.ini ([GameSearch.Directories]). On the console the launcher passes the folder
# of the chosen game (-nxgamedir); Raze scans it and every folder below it (Fresh Supply keeps Cryptic Passage in
# addons/Cryptic Passage). Without -nxgamedir every folder in games/ is scanned.
sp = 'source/core/searchpaths.cpp'
rep(sp, 'TArray<FString> CollectSearchPaths()\n{\n	TArray<FString> searchpaths;\n',
    '#ifdef __SWITCH__ // NX2PORT searchpaths\n'
    '#include "nx_hal.h"\n'
    'static void NX_AddTree(TArray<FString> &searchpaths, const FString &dir, int depth)\n'
    '{\n'
    '	searchpaths.Push(dir);\n'
    '	if (depth <= 0) return;\n'
    '	FileSys::FileList list;\n'
    '	if (FileSys::ScanDirectory(list, dir.GetChars(), "*", true))\n'
    '	{\n'
    '		for (auto& entry : list)\n'
    '			if (entry.isDirectory) NX_AddTree(searchpaths, FString(entry.FilePath.c_str()), depth - 1);\n'
    '	}\n'
    '}\n'
    '#endif\n'
    'TArray<FString> CollectSearchPaths()\n{\n	TArray<FString> searchpaths;\n'
    '#ifdef __SWITCH__\n'
    '	{\n'
    '		const char *gamedir = Args->CheckValue("-nxgamedir");\n'
    '		FString root = gamedir ? FString(gamedir) : FString(NX_ROOT "games");\n'
    '		while (root.Len() > 1 && root.Back() == \'/\') root.Truncate(root.Len() - 1);\n'
    '		if (DirExists(root.GetChars())) NX_AddTree(searchpaths, root, gamedir ? 3 : 4);\n'
    '		for (auto &str : searchpaths) str.Substitute("//", "/");\n'
    '		return searchpaths;\n'
    '	}\n'
    '#endif\n', 'NX2PORT searchpaths')
gc = 'source/core/gamecontrol.cpp'
# Raze always writes its own raze.log; on the console stdout already goes to sdmc:/switch/raze/raze.log (nx_hal.c),
# so the engine's own copy is only written with +logfile.
rep(gc, '	if (logfile.IsEmpty()) logfile.Format("%s" GAMENAMELOWERCASE ".log", M_GetDocumentsPath().GetChars());\n',
    '#ifndef __SWITCH__ // NX2PORT nologfile\n'
    '	if (logfile.IsEmpty()) logfile.Format("%s" GAMENAMELOWERCASE ".log", M_GetDocumentsPath().GetChars());\n'
    '#endif\n', 'NX2PORT nologfile')
# The message for "no game data" names our folder.
rep(gc, '		"\\nInstall game data files in subfolders of \'%s\'\\n\\n", M_GetAppDataPath(false).GetChars());\n',
    '#ifdef __SWITCH__ // NX2PORT nodata-msg\n'
    '		"\\nPut each game in its own folder in sdmc:/switch/raze/games/ (see README-SD.txt)\\n\\n");\n'
    '#else\n'
    '		"\\nInstall game data files in subfolders of \'%s\'\\n\\n", M_GetAppDataPath(false).GetChars());\n'
    '#endif\n', 'NX2PORT nodata-msg')

# The launcher names the game it identified (-nxgame: its GameID, or its name when it has none). Raze's own detection
# still runs on the folder; this only replaces its picker. Base games and add-ons found by their files (Cryptic
# Passage, Twin Dragon, Route 66) are picked the same way.
rep(gc, '	auto game = GetGameFronUserFiles();\n',
    '	auto game = GetGameFronUserFiles();\n'
    '#ifdef __SWITCH__ // NX2PORT nxgame\n'
    '	if (const char *want = Args->CheckValue("-nxgame"))\n'
    '	{\n'
    '		int g = 0;\n'
    '		for (auto& grp : groups)\n'
    '		{\n'
    '			if (grp.FileInfo.gameid.CompareNoCase(want) == 0 || grp.FileInfo.name.CompareNoCase(want) == 0) { groupno = g; break; }\n'
    '			g++;\n'
    '		}\n'
    '		if (groupno >= 0) goto foundit;\n'
    '		Printf("The launcher asked for %s, which Raze did not find in this folder\\n", want);\n'
    '	}\n'
    '#endif\n', 'NX2PORT nxgame')

# Exit trace inside GameMain (nx_hal.c: every step to raze.log and logs/exit-trace.txt, fsync'ed).
rep(gc, 'int GameMain()\n{\n	int r;\n',
    '#ifdef __SWITCH__ // NX2PORT exittrace-decl\nextern "C" void nxhal_trace(const char *fmt, ...);\n#define NXTRACE(...) nxhal_trace(__VA_ARGS__)\n'
    '#else\n#define NXTRACE(...) do {} while (0)\n#endif\n'
    'int GameMain()\n{\n	int r;\n', 'NX2PORT exittrace-decl')
rep(gc, '	//DeleteScreenJob();\n	if (gi)\n',
    '	NXTRACE("Exit: quitting the game (code %d): freeing the level, menus and sound", r); // NX2PORT exittrace-gm\n'
    '	//DeleteScreenJob();\n	if (gi)\n', 'NX2PORT exittrace-gm')
rep(gc, '	I_CloseSound();\n	I_ShutdownInput();\n	G_SaveConfig();\n',
    '	I_CloseSound();\n	NXTRACE("Exit: sound closed"); // NX2PORT exittrace-snd\n	I_ShutdownInput();\n	G_SaveConfig();\n'
    '	NXTRACE("Exit: settings saved");\n', 'NX2PORT exittrace-snd')
rep(gc, '	TexMan.DeleteAll();\n	I_ShutdownGraphics();\n',
    '	TexMan.DeleteAll();\n	NXTRACE("Exit: closing video"); // NX2PORT exittrace-gfx\n	I_ShutdownGraphics();\n	NXTRACE("Exit: video closed");\n',
    'NX2PORT exittrace-gfx')
rep(gc, '	C_UninitCVars();\n	if (Args) delete Args;\n	return r;\n',
    '	C_UninitCVars();\n	if (Args) delete Args;\n'
    '#ifdef __SWITCH__ // NX2PORT exittrace-end\n	Args = nullptr;   // i_main.cpp must not delete it again\n#endif\n'
    '	NXTRACE("Exit: GameMain done");\n	return r;\n', 'NX2PORT exittrace-end')

# OpenAL: closing the device stops the audout mixer thread (openal/nxaudio.cpp).
oal = 'source/common/audio/sound/oalsound.cpp'
rep(oal, '#include "oalload.h"\n',
    '#include "oalload.h"\n#ifdef __SWITCH__ // NX2PORT exittrace-oal-decl\nextern "C" void nxhal_trace(const char *fmt, ...);\n#endif\n',
    'NX2PORT exittrace-oal-decl')
rep(oal, '\talcMakeContextCurrent(NULL);\n\talcDestroyContext(Context);\n\tContext = NULL;\n\talcCloseDevice(Device);\n\tDevice = NULL;\n',
    '#ifdef __SWITCH__ // NX2PORT exittrace-oal-close\n\tnxhal_trace("Sound: closing the OpenAL context and device (audout)");\n#endif\n'
    '\talcMakeContextCurrent(NULL);\n\talcDestroyContext(Context);\n\tContext = NULL;\n\talcCloseDevice(Device);\n\tDevice = NULL;\n'
    '#ifdef __SWITCH__\n\tnxhal_trace("Sound: OpenAL device closed");\n#endif\n', 'NX2PORT exittrace-oal-close')

# ZVulkan: device, instance, surface and swapchain destruction in the exit trace.
zd = 'libraries/ZVulkan/src/vulkandevice.cpp'
rep(zd, 'void VulkanDevice::ReleaseResources()\n{\n',
    '#ifdef __SWITCH__ // NX2PORT exittrace-vkdev-decl\nextern "C" void nxhal_trace(const char *fmt, ...);\n#endif\n'
    'void VulkanDevice::ReleaseResources()\n{\n', 'NX2PORT exittrace-vkdev-decl')
s = rd(zd)
if 'NX2PORT exittrace-vkdev-free' not in s:
    o = nl('	if (device)\n		vkDestroyDevice(device, nullptr);\n', s)
    if s.count(o) != 1: print('FAILED', zd, 'NX2PORT exittrace-vkdev-free'); ok = False
    else:
        wr(zd, s.replace(o, nl('#ifdef __SWITCH__ // NX2PORT exittrace-vkdev-free\n	if (device) nxhal_trace("Vulkan exit: vkDestroyDevice...");\n#endif\n', s) + o +
                         nl('#ifdef __SWITCH__\n	if (device) nxhal_trace("Vulkan exit: device destroyed");\n#endif\n', s)))
        print('ok', zd, 'NX2PORT exittrace-vkdev-free')
zi = 'libraries/ZVulkan/src/vulkaninstance.cpp'
rep(zi, 'void VulkanInstance::ReleaseResources()\n{\n',
    '#ifdef __SWITCH__ // NX2PORT exittrace-vkinst-decl\nextern "C" void nxhal_trace(const char *fmt, ...);\n#endif\n'
    'void VulkanInstance::ReleaseResources()\n{\n', 'NX2PORT exittrace-vkinst-decl')
rep(zi, '	if (Instance)\n		vkDestroyInstance(Instance, nullptr);\n	Instance = nullptr;\n',
    '#ifdef __SWITCH__ // NX2PORT exittrace-vkinst-free\n	if (Instance) nxhal_trace("Vulkan exit: vkDestroyInstance...");\n#endif\n'
    '	if (Instance)\n		vkDestroyInstance(Instance, nullptr);\n'
    '#ifdef __SWITCH__\n	if (Instance) nxhal_trace("Vulkan exit: instance destroyed");\n#endif\n'
    '	Instance = nullptr;\n', 'NX2PORT exittrace-vkinst-free')
zs = 'libraries/ZVulkan/src/vulkansurface.cpp'
rep(zs, 'VulkanSurface::~VulkanSurface()\n{\n	vkDestroySurfaceKHR(Instance->Instance, Surface, nullptr);\n}\n',
    '#ifdef __SWITCH__ // NX2PORT exittrace-vksurf\nextern "C" void nxhal_trace(const char *fmt, ...);\n#endif\n'
    'VulkanSurface::~VulkanSurface()\n{\n'
    '#ifdef __SWITCH__\n	nxhal_trace("Vulkan exit: vkDestroySurfaceKHR");\n#endif\n'
    '	vkDestroySurfaceKHR(Instance->Instance, Surface, nullptr);\n}\n', 'NX2PORT exittrace-vksurf')

# Start screen with a progress bar, as oUnZeDoom shows it: GZDoom's generic start screen (common/startscreen, compiled
# in Raze but never used) draws graphics/bootlogo (ours, from the launcher's art) with a bar that moves at each start-up
# step and with each shader compiled. It is created once the first material shader exists (UZDoom's order) and
# removed before the first game frame. -nostartup turns it off, as in GZDoom.
rep(gc, 'static void InitTextures(TArray<GrpEntry>& usedgroups)\n{\n',
    '#ifdef __SWITCH__ // NX2PORT startscreen-decl\n#include "startscreen.h"\n'
    'static FStartScreen* nxStartScreen;\n'
    'static int nxStartPos, nxStartMax;\n'
    'static void NX_StartScreenStep()\n{\n	if (nxStartScreen && nxStartPos < nxStartMax) { nxStartPos++; nxStartScreen->Progress(1); }\n}\n'
    'static void NX_StartScreenEnd()\n{\n	if (!nxStartScreen) return;\n'
    '	while (nxStartPos < nxStartMax) { nxStartPos++; nxStartScreen->Progress(1); }   // the bar to the end\n'
    '	nxStartScreen->Render(true);\n	delete nxStartScreen;\n	nxStartScreen = nullptr;\n}\n'
    '#endif\n'
    'static void InitTextures(TArray<GrpEntry>& usedgroups)\n{\n', 'NX2PORT startscreen-decl')
rep(gc, '	TexMan.Init();\n	TexMan.AddTextures([]() {}, [](BuildInfo&) {});\n',
    '	TexMan.Init();\n'
    '#ifdef __SWITCH__ // NX2PORT startscreen-make\n'
    '	screen->CompileNextShader();   // the start screen draws with the first material shader\n'
    '	nxStartPos = 0;\n	nxStartMax = 12 + max(screen->GetShaderCount(), 0);\n'
    '	nxStartScreen = GetGameStartScreen(nxStartMax);\n'
    '	if (nxStartScreen) nxStartScreen->Render(true);\n'
    '#endif\n'
    '	TexMan.AddTextures([]() {}, [](BuildInfo&) {});\n', 'NX2PORT startscreen-make')
s_ = rd(gc)
if 'NX2PORT startscreen-steps' not in s_:
    o = nl('	StartWindow->Progress();\n', s_)
    n = s_.count(o)
    if n < 8: print('FAILED', gc, 'NX2PORT startscreen-steps (%d matches)' % n); ok = False
    else:
        s_ = s_.replace(o, nl('	StartWindow->Progress();\n#ifdef __SWITCH__ // NX2PORT startscreen-steps\n	NX_StartScreenStep();\n#endif\n', s_))
        wr(gc, s_); print('ok', gc, 'NX2PORT startscreen-steps (%d)' % n)
rep(gc, '	while (!screen->CompileNextShader())\n	{\n		// here we can do some visual updates later\n	}\n',
    '	while (!screen->CompileNextShader())\n	{\n'
    '#ifdef __SWITCH__ // NX2PORT startscreen-shaders\n		NX_StartScreenStep();\n#endif\n	}\n', 'NX2PORT startscreen-shaders')
rep(gc, '	setVideoMode();\n\n	LoadVoxelModels();\n',
    '	setVideoMode();\n#ifdef __SWITCH__ // NX2PORT startscreen-end\n	NX_StartScreenStep();\n#endif\n\n	LoadVoxelModels();\n'
    '#ifdef __SWITCH__\n	NX_StartScreenEnd();\n#endif\n', 'NX2PORT startscreen-end')
# The bar in the launcher's ember colour (upstream: a dark red that is hard to see on our background).
rep('source/common/startscreen/startscreen_generic.cpp', '		RgbQuad bcolor = { 2, 25, 87, 255 }; // todo: make configurable\n',
    '#ifdef __SWITCH__ // NX2PORT startscreen-colour (RgbQuad is blue, green, red)\n'
    '		RgbQuad bcolor = { 40, 110, 230, 255 };\n#else\n'
    '		RgbQuad bcolor = { 2, 25, 87, 255 }; // todo: make configurable\n#endif\n', 'NX2PORT startscreen-colour')

# Rumble: Raze has no rumble API. Damage shows as a red flash drawn by DrawFullscreenBlends every frame; nx_input.cpp
# turns a sudden rise of its red part into a short rumble.
rep('source/core/palette.cpp', 'void DrawFullscreenBlends()\n{\n',
    '#ifdef __SWITCH__ // NX2PORT rumble\nvoid NX_RumbleFromBlend(int r, int g, int b, int a, int tr, int tg, int tb);\n#endif\n'
    'void DrawFullscreenBlends()\n{\n'
    '#ifdef __SWITCH__\n\tNX_RumbleFromBlend(palfadergb.r, palfadergb.g, palfadergb.b, palfadergb.a, tint_blood_r, tint_blood_g, tint_blood_b);\n#endif\n',
    'NX2PORT rumble')

# ---------------------------------------------------------------- 7. controller defaults and the in-game "Switch" menu
# Raze's own pad bindings name commands it does not have (+attack, +open...). On the console the pad is the main
# controller, so its section is replaced by a full layout: ZR fire, ZL alt fire, A use/open, B jump, X crouch, Y quick kick (Duke),
# L/R previous/next weapon, D-pad inventory and map, + menu, - map, sticks click: run / turn around.
cb = 'wadsrc/static/engine/commonbinds.txt'
s = rd(cb)
if 'NX2PORT pad-binds' not in s:
    a = s.index('// Xbox 360 / PS2 controllers')
    if s[a:].count('\n') > 16: print('FAILED', cb, 'NX2PORT pad-binds: the pad section is not at the end any more'); ok = False
    s = s[:a] + nl(
        '// NX2PORT pad-binds: Nintendo Switch controllers (the face buttons follow their labels; see nx_abxy)\n'
        'rtrigger "+Fire"\nltrigger "+Alt_Fire"\npad_a "+Open"\npad_b "+Jump"\npad_x "+Crouch"\npad_y "+Quick_Kick"\n'
        'lshoulder "weapprev"\nrshoulder "weapnext"\ndpadleft "invprev"\ndpadright "invnext"\ndpaddown "invuse"\ndpadup "weapalt"\n'
        'pad_start "menu_main"\npad_back "togglemap"\nlthumb "+Run"\nrthumb "turnaround"\n', s)
    wr(cb, s); print('ok', cb, 'NX2PORT pad-binds (replaces Raze\'s pad section)')

md = 'wadsrc/static/menudef.txt'
append(md, """

// NX2PORT menu: options of the Switch port (strings in language.nx2port.csv)
OptionValue "NXGyroModes" { 0, "$NXVAL_OFF" 1, "$NXVAL_ALWAYS" 2, "$NXVAL_HOLD_ZL" }
OptionValue "NXTurnAxis" { 0, "$NXVAL_YAW" 1, "$NXVAL_ROLL" 2, "$NXVAL_BOTH" }
OptionValue "NXFps" { 0, "60" 1, "$NXVAL_FPS120" 2, "$NXVAL_FPS4030" }
OptionValue "NXTvRes" { 0, "$NXVAL_TVNATIVE" 1, "1440p" 2, "1080p" }
OptionValue "NXAbxy" { 0, "$NXVAL_BY_LABEL" 1, "$NXVAL_BY_POS" }
OptionValue "NXBackend" { 0, "OpenGL" 1, "Vulkan" }

OptionMenu "NXSwitch2Options"
{
	Title "SWITCH"
	StaticText "$NXMNU_GYRO", 1
	Option "$NXMNU_GYRO_AIM", "nx_gyro", "NXGyroModes"
	Slider "$NXMNU_SENS_X", "nx_gyro_sens_x", 0.1, 5.0, 0.1, 1
	Slider "$NXMNU_SENS_Y", "nx_gyro_sens_y", 0.1, 5.0, 0.1, 1
	Option "$NXMNU_TURN_AXIS", "nx_gyro_turn_axis", "NXTurnAxis"
	Option "$NXMNU_INVERT_X", "nx_gyro_invert_x", "YesNo"
	Option "$NXMNU_INVERT_Y", "nx_gyro_invert_y", "YesNo"
	Slider "$NXMNU_DEADZONE", "nx_gyro_deadzone", 0.0, 10.0, 0.5, 1
	StaticText " "
	StaticText "$NXMNU_BUTTONS_VIDEO", 1
	Option "$NXMNU_ABXY", "nx_abxy", "NXAbxy"
	Slider "$NXMNU_RUMBLE", "nx_rumble", 0.0, 2.0, 0.1, 1
	Option "$NXMNU_FPS", "nx_fps", "NXFps"
	Option "$NXMNU_TVRES", "nx_tv_res", "NXTvRes"
	Option "$NXMNU_BACKEND", "vid_preferbackend", "NXBackend"
}

AddOptionMenu "OptionsMenu"
{
	StaticText " "
	Submenu "Switch", "NXSwitch2Options"
}
""", 'NX2PORT menu')

if ok: flush()
print('ALL_OK' if ok else 'SOME_FAILED')
