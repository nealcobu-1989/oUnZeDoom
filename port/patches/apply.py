#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Patches for the UZDoom Switch 2 port. Idempotent: each patch is applied once.
import sys, os, re
if len(sys.argv) < 2: sys.exit('usage: apply.py <uzdoom source tree>')
ROOT = sys.argv[1]
ok = True
def P(path): return os.path.join(ROOT, path)
def rd(f):
    with open(P(f), 'r', encoding='utf-8', newline='') as h: return h.read()
def wr(f, s):
    with open(P(f), 'w', encoding='utf-8', newline='') as h: h.write(s)
def nl(s, ref):  # keep the file's own line endings
    return s.replace('\n', '\r\n') if '\r\n' in ref else s
def rep(f, old, new, tag):
    global ok
    s = rd(f)
    if tag in s: return
    o = nl(old, s); n = nl(new, s)
    if s.count(o) != 1:
        print(f'FAILED {f}: {tag} ({s.count(o)} matches)'); ok = False; return
    wr(f, s.replace(o, n)); print(f'ok {f}: {tag}')

# 1. Optional libvpx (VP8/VP9 movies are not needed for Doom)
rep('src/CMakeLists.txt', '	message( SEND_ERROR "Could not find libvpx" )',
    '	message( STATUS "NX2PORT: libvpx not found, VPX movies disabled" )', 'NX2PORT: libvpx')
mp = 'src/common/cutscenes/movieplayer.cpp'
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

# 2. Global settings for Switch (devkitPro's newlib)
rep('CMakeLists.txt', 'project(UZDoom)\n',
    'project(UZDoom)\n\nif(NINTENDO_SWITCH) # NX2PORT global\n\tadd_compile_definitions(_GNU_SOURCE)\n'
    '\tset(VULKAN_USE_XLIB OFF CACHE BOOL "" FORCE)\n\tinclude_directories(SYSTEM "${DEVKITPRO}/portlibs/switch/include")\nendif()\n',
    'NX2PORT global')
rep('libraries/lzma/C/CpuArch.c', '#include <sys/auxv.h>\n\n#define USE_HWCAP\n',
    '#ifndef __SWITCH__ // NX2PORT auxv\n#include <sys/auxv.h>\n#define USE_HWCAP\n#endif\n', 'NX2PORT auxv')
rep('libraries/abseil/absl/base/internal/sysinfo.cc', '  return static_cast<pid_t>(pthread_self());\n',
    '  return static_cast<pid_t>(reinterpret_cast<uintptr_t>(pthread_self())); // NX2PORT tid\n', 'NX2PORT tid')
rep('libraries/abseil/absl/base/internal/thread_identity.cc',
    '  sigset_t all_signals;\n  sigset_t curr_signals;\n  sigfillset(&all_signals);\n  pthread_sigmask(SIG_SETMASK, &all_signals, &curr_signals);\n  pthread_setspecific(thread_identity_pthread_key,\n                      reinterpret_cast<void*>(identity));\n  pthread_sigmask(SIG_SETMASK, &curr_signals, nullptr);\n',
    '#ifdef __SWITCH__ // NX2PORT sigmask\n  pthread_setspecific(thread_identity_pthread_key,\n                      reinterpret_cast<void*>(identity));\n#else\n  sigset_t all_signals;\n  sigset_t curr_signals;\n  sigfillset(&all_signals);\n  pthread_sigmask(SIG_SETMASK, &all_signals, &curr_signals);\n  pthread_setspecific(thread_identity_pthread_key,\n                      reinterpret_cast<void*>(identity));\n  pthread_sigmask(SIG_SETMASK, &curr_signals, nullptr);\n#endif\n',
    'NX2PORT sigmask')
rep('libraries/ZMusic/thirdparty/fluidsynth/src/utils/fluid_sys.c',
    '        if(pthread_setschedparam(pthread_self(), SCHED_FIFO, &priority) == 0)\n',
    '        if(0) // NX2PORT sched\n', 'NX2PORT sched')

# 3. Vulkan: Nintendo VI surface and no dynamic loader
rep('libraries/ZVulkan/src/volk/volk.c', '#if defined(VULKAN_USE_XLIB)\n',
    '#if defined(__SWITCH__) // NX2PORT volk-plat\n#define VK_USE_PLATFORM_VI_NN\n#elif defined(VULKAN_USE_XLIB)\n', 'NX2PORT volk-plat')
rep('libraries/ZVulkan/src/volk/volk.c', '#else\n#	include <dlfcn.h>\n#endif\n',
    '#elif !defined(__SWITCH__) // NX2PORT volk-dl\n#	include <dlfcn.h>\n#endif\n', 'NX2PORT volk-dl')
rep('libraries/ZVulkan/src/volk/volk.c',
    '#else\n	void* module = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);\n',
    '#elif defined(__SWITCH__) // NX2PORT volk-init\n	extern PFN_vkVoidFunction VKAPI_CALL ounce_vkGetInstanceProcAddr(VkInstance, const char*);\n'
    '	void* module = NULL;\n	vkGetInstanceProcAddr = ounce_vkGetInstanceProcAddr;\n'
    '#else\n	void* module = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);\n', 'NX2PORT volk-init')
rep('libraries/ZVulkan/src/volk/volk.c',
    '		dlclose(loadedModule);\n', '#ifndef __SWITCH__ // NX2PORT volk-close\n		dlclose(loadedModule);\n#endif\n', 'NX2PORT volk-close')
rep('libraries/ZVulkan/include/zvulkan/vulkaninstance.h',
    '#elif defined(__APPLE__)\n#define VK_USE_PLATFORM_MACOS_MVK\n#define VK_USE_PLATFORM_METAL_EXT\n#endif\n',
    '#elif defined(__APPLE__)\n#define VK_USE_PLATFORM_MACOS_MVK\n#define VK_USE_PLATFORM_METAL_EXT\n#elif defined(__SWITCH__) // NX2PORT vkinst\n#define VK_USE_PLATFORM_VI_NN\n#endif\n',
    'NX2PORT vkinst')

# 4. abseil: no in-memory ELF and no tm_gmtoff fields in newlib
rep('libraries/abseil/absl/debugging/internal/elf_mem_image.h',
    '#if defined(__ELF__) && !defined(__OpenBSD__) && !defined(__QNX__) &&    \\\n',
    '#if defined(__ELF__) && !defined(__SWITCH__) /* NX2PORT elf */ && !defined(__OpenBSD__) && !defined(__QNX__) &&    \\\n',
    'NX2PORT elf')
rep('libraries/abseil/absl/time/internal/cctz/src/time_zone_libc.cc',
    '#elif defined(__VXWORKS__)\n',
    '#elif defined(__SWITCH__) // NX2PORT tz\n'
    'auto tm_gmtoff(const std::tm& tm) -> long {\n  const bool is_dst = tm.tm_isdst > 0;\n  return -(_timezone - (is_dst ? 60 * 60 : 0));\n}\n'
    'auto tm_zone(const std::tm& tm) -> const char* {\n  const bool is_dst = tm.tm_isdst > 0;\n  return _tzname[is_dst];\n}\n'
    '#elif defined(__VXWORKS__)\n', 'NX2PORT tz')

# 5. Switch 2 platform: our own files in common/platform/posix/switch2
import shutil
ov = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'overlay')
for base, dirs, files in os.walk(ov):
    for fn in files:
        src = os.path.join(base, fn)
        dst = os.path.join(ROOT, os.path.relpath(src, ov))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if not os.path.exists(dst) or open(src, 'rb').read() != open(dst, 'rb').read():
            shutil.copyfile(src, dst); print('overlay', os.path.relpath(src, ov))
rep('src/CMakeLists.txt', '	if( NOT APPLE OR NOT OSX_COCOA_BACKEND )\n		find_package( SDL2 CONFIG REQUIRED )\n',
    '	if( NINTENDO_SWITCH ) # NX2PORT nosdl\n		list( APPEND PROJECT_LIBRARIES "${DEVKITPRO}/portlibs/switch/lib/libSDL2.a" )\n'
    '	elseif( NOT APPLE OR NOT OSX_COCOA_BACKEND )\n		find_package( SDL2 CONFIG REQUIRED )\n', 'NX2PORT nosdl')
rep('src/CMakeLists.txt', 'if( HAVE_MMX )\n\tadd_definitions( -DHAVE_MMX=1 )\n',
    'if( NINTENDO_SWITCH ) # NX2PORT plat\n'
    '	set( SYSTEM_SOURCES_DIR common/platform/posix common/platform/posix/switch2 )\n'
    '	set( PLAT_NX2_SOURCES\n'
    '		common/platform/posix/switch2/nx_hal.c\n'
    '		common/platform/posix/switch2/nx_egl_stubs.c\n'
    '		common/platform/posix/switch2/nx_launcher.cpp\n'
    '		common/platform/posix/switch2/nx_input.cpp\n'
    '		common/platform/posix/switch2/hardware.cpp\n'
    '		common/platform/posix/switch2/i_gui.cpp\n'
    '		common/platform/posix/switch2/i_main.cpp\n'
    '		common/platform/posix/switch2/i_system.cpp\n'
    '		common/platform/posix/switch2/i_specialpaths.cpp\n'
    '		common/platform/posix/switch2/st_start.cpp\n'
    '		common/platform/posix/switch2/switchvideo.cpp )\n'
    '	set( SYSTEM_SOURCES ${PLAT_POSIX_SOURCES} ${PLAT_NX2_SOURCES} )\n'
    '	set( OTHER_SYSTEM_SOURCES ${PLAT_WIN32_SOURCES} ${PLAT_OSX_SOURCES} ${PLAT_COCOA_SOURCES} ${PLAT_SDL_SOURCES} ${PLAT_UNIX_SOURCES} )\n'
    'endif()\n\nif( HAVE_MMX )\n\tadd_definitions( -DHAVE_MMX=1 )\n', 'NX2PORT plat')
rep('src/CMakeLists.txt',
    'target_link_libraries( zdoom ${PROJECT_LIBRARIES} lzma ${ZMUSIC_LIBRARIES} absl::base absl::flat_hash_map absl::strings absl::hash )\n',
    'target_link_libraries( zdoom ${PROJECT_LIBRARIES} lzma ${ZMUSIC_LIBRARIES} absl::base absl::flat_hash_map absl::strings absl::hash )\n'
    'if( NINTENDO_SWITCH ) # NX2PORT link2\n'
    '	target_compile_definitions( zdoom PRIVATE __unix__=1 )\n'
    '	target_link_directories( zdoom PRIVATE "${CMAKE_BINARY_DIR}/nx2libs" )\n'
    '	target_link_libraries( zdoom "${CMAKE_BINARY_DIR}/nx2libs/libvulkan_nx.a" -lnx -lm )\n'
    'endif()\n', 'NX2PORT link2')
# Graphical launcher: nx_ui (software renderer, FreeType + stb_image)
rep('src/CMakeLists.txt', '		common/platform/posix/switch2/nx_launcher.cpp\n',
    '		common/platform/posix/switch2/nx_launcher.cpp\n'
    '		common/platform/posix/switch2/nx_ui.cpp # NX2PORT ui\n', 'NX2PORT ui')
rep('src/CMakeLists.txt', '		common/platform/posix/switch2/nx_ui.cpp # NX2PORT ui\n',
    '		common/platform/posix/switch2/nx_ui.cpp # NX2PORT ui\n'
    '		common/platform/posix/switch2/nx_wadinfo.cpp # NX2PORT wadinfo\n', 'NX2PORT wadinfo')
# Store editions that need more than an IWAD (Heretic + Hexen 2025, Doom 64 CE, Strife VE): nx_rerelease.
rep('src/CMakeLists.txt', '		common/platform/posix/switch2/nx_wadinfo.cpp # NX2PORT wadinfo\n',
    '		common/platform/posix/switch2/nx_wadinfo.cpp # NX2PORT wadinfo\n'
    '		common/platform/posix/switch2/nx_rerelease.cpp # NX2PORT rerelease\n', 'NX2PORT rerelease')
rep('src/CMakeLists.txt',
    '	target_link_libraries( zdoom "${CMAKE_BINARY_DIR}/nx2libs/libvulkan_nx.a" -lnx -lm )\n',
    '	target_link_libraries( zdoom "${CMAKE_BINARY_DIR}/nx2libs/libvulkan_nx.a" freetype -lnx -lm ) # NX2PORT ft\n', 'NX2PORT ft')
# NX2PORT no-link-make: the Linux post-build step links "uzdoom" next to the build; the console's executable is
# uzdoom.elf, so that step fails and stops the build. The NRO is packaged by scripts/build.sh instead.
rep('src/CMakeLists.txt', 'if (WIN32)\n\t# nothing\nelseif (APPLE)',
    'if (WIN32 OR NINTENDO_SWITCH) # NX2PORT no-link-make\n\t# nothing\nelseif (APPLE)', 'NX2PORT no-link-make')
# NX2PORT threads: nx_threads.c keeps a list of every thread (libnx's threadCreate/threadExit and pthread_create are
# wrapped at link time), so the exit can log which threads are still running before going back to the loader.
rep('src/CMakeLists.txt', '		common/platform/posix/switch2/nx_hal.c\n',
    '		common/platform/posix/switch2/nx_hal.c\n'
    '		common/platform/posix/switch2/nx_threads.c # NX2PORT threads-src\n', 'NX2PORT threads-src')
rep('src/CMakeLists.txt',
    '	target_link_libraries( zdoom "${CMAKE_BINARY_DIR}/nx2libs/libvulkan_nx.a" freetype -lnx -lm ) # NX2PORT ft\n',
    '	target_link_libraries( zdoom "${CMAKE_BINARY_DIR}/nx2libs/libvulkan_nx.a" freetype -lnx -lm ) # NX2PORT ft\n'
    '	target_link_options( zdoom PRIVATE -Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create ) # NX2PORT threads-wrap\n',
    'NX2PORT threads-wrap')
# gl_load: no desktop OpenGL on Switch
rep('src/common/rendering/gl_load/gl_load.c', '#if defined(__sgi) || defined (__sun) || defined(__unix__)\n',
    '#if (defined(__sgi) || defined (__sun) || defined(__unix__)) && !defined(__SWITCH__) // NX2PORT glload\n', 'NX2PORT glload')
# animtexture: sin libvpx

# 6. "Switch 2" menu under Options (gyro, buttons, video)
md = 'wadsrc/static/menudef.txt'
t = rd(md)
if 'NX2PORT menu-en' not in t:
    menu = """

// NX2PORT menu-en: options of the Switch 2 port
OptionValue "NXGyroModes" { 0, "Off" 1, "Always" 2, "While holding ZL" }
OptionValue "NXTurnAxis" { 0, "Turn the controller (yaw)" 1, "Tilt like a wheel (roll)" 2, "Both" }
OptionValue "NXFps" { 0, "60" 1, "120 on the console screen" 2, "40/30 (battery saver)" }
OptionValue "NXTvRes" { 0, "TV native (up to 4K)" 1, "1440p" 2, "1080p" }
OptionValue "NXAbxy" { 0, "By label (A confirms)" 1, "By position (Xbox style)" }

OptionMenu "NXSwitch2Options"
{
	Title "SWITCH 2"
	StaticText "Gyro", 1
	Option "Gyro aiming", "nx_gyro", "NXGyroModes"
	Slider "Horizontal sensitivity", "nx_gyro_sens_x", 0.1, 5.0, 0.1, 1
	Slider "Vertical sensitivity", "nx_gyro_sens_y", 0.1, 5.0, 0.1, 1
	Option "Turn axis", "nx_gyro_turn_axis", "NXTurnAxis"
	Option "Invert horizontal", "nx_gyro_invert_x", "YesNo"
	Option "Invert vertical", "nx_gyro_invert_y", "YesNo"
	Slider "Dead zone (degrees/s)", "nx_gyro_deadzone", 0.0, 10.0, 0.5, 1
	StaticText " "
	StaticText "Buttons and video", 1
	Option "A B X Y buttons", "nx_abxy", "NXAbxy"
	Option "Frame rate", "nx_fps", "NXFps"
	Option "TV resolution (after restart)", "nx_tv_res", "NXTvRes"
}

AddOptionMenu "OptionsMenu"
{
	StaticText " "
	Submenu "Switch 2", "NXSwitch2Options"
}
"""
    wr(md, t + nl(menu, t)); print('ok', md, 'NX2PORT menu')

# 7. No SDL at all on Switch 2: OpenAL-soft has its own audout backend now
rep('src/CMakeLists.txt',
    '		list( APPEND PROJECT_LIBRARIES "${DEVKITPRO}/portlibs/switch/lib/libSDL2.a" )\n',
    '		# NX2PORT nosdl2: no SDL, OpenAL-soft talks to audout directly\n', 'NX2PORT nosdl2')
rep('libraries/ZWidget/CMakeLists.txt', 'set(ZWIDGET_SOURCES\n	src/core/canvas.cpp\n',
    'if(NINTENDO_SWITCH) # NX2PORT zwsdl\n	set(SDL2_FOUND FALSE)\nendif()\n\nset(ZWIDGET_SOURCES\n	src/core/canvas.cpp\n', 'NX2PORT zwsdl')
rep('src/common/rendering/gl_load/gl_load.c',
    '			void* SDL_GL_GetProcAddress(const char* proc);\n			#define IntGetProcAddress(name) SDL_GL_GetProcAddress((const char*)name)\n',
    '			#ifdef __SWITCH__ // NX2PORT glproc\n			#define IntGetProcAddress(name) ((void*)0)\n			#else\n'
    '			void* SDL_GL_GetProcAddress(const char* proc);\n			#define IntGetProcAddress(name) SDL_GL_GetProcAddress((const char*)name)\n			#endif\n', 'NX2PORT glproc')

# NX2PORT nozwidget: GameMain wants a ZWidget display (Win32 or SDL2) for the PC launcher and error windows. The
# Switch port has its own launcher and error screen and builds ZWidget without SDL2, so none is needed there.
rep('src/d_main.cpp',
    '\tif (!zwidget)\n\t{\n\t\tfprintf(stderr, "Unable to create init zwidget\\n");\n\t\treturn -1;\n\t}\n\tDisplayBackend::Set(std::move(zwidget));\n',
    '#ifndef __SWITCH__ // NX2PORT nozwidget\n\tif (!zwidget)\n\t{\n\t\tfprintf(stderr, "Unable to create init zwidget\\n");\n\t\treturn -1;\n\t}\n#endif\n\tif (zwidget) DisplayBackend::Set(std::move(zwidget));\n',
    'NX2PORT nozwidget')

# NX2PORT devpath: on the console a full path starts with a device ("sdmc:/switch/..."), not with "/". UZDoom took
# "-iwad sdmc:/..." for a name to look up in its search paths, and never found it.
rep('src/d_iwad.cpp',
    "\t\t\tbool isAbsolute = (custwad[0] == '/');\n",
    "\t\t\tbool isAbsolute = (custwad[0] == '/');\n#ifdef __SWITCH__ // NX2PORT devpath\n\t\t\tisAbsolute |= custwad.IndexOf(\":/\") > 0;\n#endif\n",
    'NX2PORT devpath')
rep('src/common/utility/cmdlib.cpp',
    "\tif (IsSeperator(name[0])) return true;\n",
    "\tif (IsSeperator(name[0])) return true;\n#ifdef __SWITCH__ // NX2PORT devpath-abs: \"sdmc:/...\"\n\t{\n\t\tconst char *c = strchr(name, ':'), *s = strchr(name, '/');\n\t\tif (c && c[1] == '/' && (!s || c < s)) return true;\n\t}\n#endif\n",
    'NX2PORT devpath-abs')

# NX2PORT vklog: the first swapchains, acquires and presents go to uzdoom.log, so a picture that never shows can be
# traced (a swapchain the driver refuses is otherwise retried every frame without a word).
VS = 'libraries/ZVulkan/src/vulkanswapchain.cpp'
rep(VS, '#include "vulkanbuilders.h"\n',
    '#include "vulkanbuilders.h"\n\n#ifdef __SWITCH__ // NX2PORT vklog\nextern "C" void nxhal_log(const char *fmt, ...);\n'
    'static int nx_vklog = 0;\n#define NXVK(...) do { if (nx_vklog < 60) { nx_vklog++; nxhal_log(__VA_ARGS__); } } while (0)\n'
    '#else\n#define NXVK(...) do {} while (0)\n#endif\n', 'NX2PORT vklog')
rep(VS, '\tVkResult result = vkCreateSwapchainKHR(device->device, &swapChainCreateInfo, nullptr, &swapchain);\n',
    '\tVkResult result = vkCreateSwapchainKHR(device->device, &swapChainCreateInfo, nullptr, &swapchain);\n'
    '\tNXVK("Vulkan swapchain: asked %dx%d, made %ux%u (surface %ux%u..%ux%u, now %ux%u), %d images, mode %d, format %d: result %d\\n",\n'
    '\t\twidth, height, actualExtent.width, actualExtent.height, caps.Capabilites.minImageExtent.width, caps.Capabilites.minImageExtent.height,\n'
    '\t\tcaps.Capabilites.maxImageExtent.width, caps.Capabilites.maxImageExtent.height, caps.Capabilites.currentExtent.width,\n'
    '\t\tcaps.Capabilites.currentExtent.height, imageCount, (int)presentMode, (int)format.format, (int)result); // NX2PORT vklog-create\n',
    'NX2PORT vklog-create')
rep(VS, '\tVkResult result = vkAcquireNextImageKHR(device->device, swapchain, 1\'000\'000\'000, semaphore ? semaphore->semaphore : VK_NULL_HANDLE, fence ? fence->fence : VK_NULL_HANDLE, &imageIndex);\n',
    '\tVkResult result = vkAcquireNextImageKHR(device->device, swapchain, 1\'000\'000\'000, semaphore ? semaphore->semaphore : VK_NULL_HANDLE, fence ? fence->fence : VK_NULL_HANDLE, &imageIndex);\n'
    '#ifdef __SWITCH__ // NX2PORT vklog-acquire\n\t{ static int n = 0; if (++n <= 3 || result != VK_SUCCESS) NXVK("Vulkan acquire %d: result %d, image %u\\n", n, (int)result, imageIndex); }\n#endif\n',
    'NX2PORT vklog-acquire')
rep(VS, '\tVkResult result = vkQueuePresentKHR(device->PresentQueue, &presentInfo);\n',
    '\tVkResult result = vkQueuePresentKHR(device->PresentQueue, &presentInfo);\n'
    '#ifdef __SWITCH__ // NX2PORT vklog-present\n\t{ static int n = 0; ++n; if (n <= 3 || n == 60 || n == 600 || result != VK_SUCCESS) NXVK("Vulkan present %d: result %d\\n", n, (int)result); }\n#endif\n',
    'NX2PORT vklog-present')

# NX2PORT drdecoder: ZMusic loads libsndfile and libmpg123 at run time, which the console can't do, so Ogg, FLAC and
# MP3 music and sounds (Brutal Doom, IDKFA) were silent. A built-in decoder (overlay nx_drdecoder.cpp) goes first.
rep('libraries/ZMusic/source/CMakeLists.txt', '\tdecoder/mpg123_decoder.cpp\n',
    '\tdecoder/mpg123_decoder.cpp\n\tdecoder/nx_drdecoder.cpp # NX2PORT drdecoder\n', 'NX2PORT drdecoder')
rep('libraries/ZMusic/source/decoder/sounddecoder.cpp', '#include "mpg123_decoder.h"\n',
    '#include "mpg123_decoder.h"\n#ifdef __SWITCH__ // NX2PORT drdecoder-inc\n#include "nx_drdecoder.h"\n#endif\n', 'NX2PORT drdecoder-inc')
rep('libraries/ZMusic/source/decoder/sounddecoder.cpp', '    SoundDecoder *decoder = NULL;\n    auto pos = reader->tell();\n',
    '    SoundDecoder *decoder = NULL;\n    auto pos = reader->tell();\n\n#ifdef __SWITCH__ // NX2PORT drdecoder-first\n'
    '\tdecoder = NX_CreateDrDecoder(reader);\n\tif (decoder)\n\t\treturn decoder;\n\treader->seek(pos, SEEK_SET);\n#endif\n',
    'NX2PORT drdecoder-first')

# NX2PORT exitlog: steps of the engine's shutdown in uzdoom.log, to find where leaving the game goes wrong.
rep('src/d_main.cpp',
    '\t// Unless something really bad happened, the game should only exit through this single point in the code.\n\t// No more \'exit\', please.\n\tD_Cleanup();\n',
    '\t// Unless something really bad happened, the game should only exit through this single point in the code.\n\t// No more \'exit\', please.\n'
    '#ifdef __SWITCH__ // NX2PORT exitlog\n\tnxhal_log("Exit: cleanup (code %d)\\n", ret);\n#endif\n\tD_Cleanup();\n', 'NX2PORT exitlog')
rep('src/d_main.cpp', '\tR_Shutdown();\n\tI_ShutdownGraphics();\n',
    '\tR_Shutdown();\n#ifdef __SWITCH__ // NX2PORT exitlog-gfx\n\tnxhal_log("Exit: closing video\\n");\n#endif\n\tI_ShutdownGraphics();\n'
    '#ifdef __SWITCH__\n\tnxhal_log("Exit: video closed\\n");\n#endif\n', 'NX2PORT exitlog-gfx')
rep('src/d_main.cpp', 'int GameMain()\n{\n',
    '#ifdef __SWITCH__ // NX2PORT exitlog-decl\nextern "C" void nxhal_log(const char *fmt, ...);\n#endif\nint GameMain()\n{\n', 'NX2PORT exitlog-decl')

# MIDI: the soundfont list is split at ':' on POSIX, which cuts 'romfs:/soundfonts/uzdoom.sf2' in two
# ("Could not find patch set romfs"). On Switch paths carry a device prefix, so split at ';' as on Windows.
rep('libraries/ZMusic/source/mididevices/music_fluidsynth_mididevice.cpp',
    '#ifdef _WIN32\n\tconst char* const delim = ";";\n#else\n\tconst char* const delim = ":";\n#endif\n',
    '#if defined(_WIN32) || defined(__SWITCH__) // NX2PORT sf2-delim\n\tconst char* const delim = ";";\n#else\n\tconst char* const delim = ":";\n#endif\n', 'NX2PORT sf2-delim')

# ---------------------------------------------------------------- Switch 1
# The same platform layer also builds for the original Switch with libnx (no __SWITCH2__). There the video is OpenGL
# through Mesa's EGL, and Vulkan too when a Mesa SDK with NVK is installed. scripts/build.sh passes the libraries in
# NX_GFX_LIBS; without it the Switch 2 default (OunceVK) stays.
rep('src/CMakeLists.txt',
    '	target_link_libraries( zdoom "${CMAKE_BINARY_DIR}/nx2libs/libvulkan_nx.a" freetype -lnx -lm ) # NX2PORT ft\n',
    '	if( NOT NX_GFX_LIBS ) # NX2PORT gfxlibs\n'
    '		set( NX_GFX_LIBS "${CMAKE_BINARY_DIR}/nx2libs/libvulkan_nx.a" )\n'
    '	endif()\n'
    '	target_link_libraries( zdoom ${NX_GFX_LIBS} freetype -lnx -lm ) # NX2PORT ft\n', 'NX2PORT gfxlibs')
rep('src/CMakeLists.txt', '	set( SYSTEM_SOURCES ${PLAT_POSIX_SOURCES} ${PLAT_NX2_SOURCES} )\n',
    '	if( NX_HAVE_EGL ) # NX2PORT egl\n'
    '		add_compile_definitions( NX_HAVE_EGL=1 )\n'
    '	endif()\n'
    '	set( SYSTEM_SOURCES ${PLAT_POSIX_SOURCES} ${PLAT_NX2_SOURCES} )\n', 'NX2PORT egl')
# OpenGL functions come from EGL on Switch 1; Switch 2 has no OpenGL renderer.
rep('src/common/rendering/gl_load/gl_load.c',
    '			#ifdef __SWITCH__ // NX2PORT glproc\n			#define IntGetProcAddress(name) ((void*)0)\n			#else\n',
    '			#if defined(__SWITCH__) && defined(NX_HAVE_EGL) // NX2PORT glproc-egl\n'
    '			void* nxgl_GetProcAddress(const char* proc);\n'
    '			#define IntGetProcAddress(name) nxgl_GetProcAddress((const char*)name)\n'
    '			#elif defined(__SWITCH__) // NX2PORT glproc\n			#define IntGetProcAddress(name) ((void*)0)\n			#else\n',
    'NX2PORT glproc-egl')
# The in-game menu is the same file for both consoles: call it "Switch".
rep('wadsrc/static/menudef.txt', '	Submenu "Switch 2", "NXSwitch2Options"', '	Submenu "Switch", "NXSwitch2Options" // NX2PORT menu-name', 'NX2PORT menu-name')
rep('wadsrc/static/menudef.txt', '	Title "SWITCH 2"\n', '	Title "SWITCH" // NX2PORT menu-title\n', 'NX2PORT menu-title')
# Switch 1 can render with OpenGL or Vulkan; Switch 2 always uses Vulkan and ignores this setting.
rep('wadsrc/static/menudef.txt', '	Option "TV resolution (after restart)", "nx_tv_res", "NXTvRes"\n',
    '	Option "TV resolution (after restart)", "nx_tv_res", "NXTvRes"\n'
    '	Option "Renderer on Switch 1 (after restart)", "vid_preferbackend", "NXBackend" // NX2PORT menu-backend\n', 'NX2PORT menu-backend')
rep('wadsrc/static/menudef.txt', 'OptionValue "NXAbxy" {', 'OptionValue "NXBackend" { 0, "OpenGL" 1, "Vulkan" } // NX2PORT menu-backendval\nOptionValue "NXAbxy" {', 'NX2PORT menu-backendval')
# libnx has no dlfcn.h (libounce does): the original Switch gets a stub header, for ZMusic's loader.
rep('CMakeLists.txt', '\tset(VULKAN_USE_XLIB OFF CACHE BOOL "" FORCE)\n',
    '\tset(VULKAN_USE_XLIB OFF CACHE BOOL "" FORCE)\n'
    '\tif(NOT NINTENDO_SWITCH2) # NX2PORT compat-inc\n'
    '\t\tinclude_directories(BEFORE SYSTEM "${CMAKE_SOURCE_DIR}/src/common/platform/posix/switch2/compat")\n'
    '\tendif()\n', 'NX2PORT compat-inc')
# UZDoom's own EGL platform header comes before Mesa's and only knows X11 for __unix__: add the Switch types
# (the same as Mesa's eglplatform.h for __SWITCH__).
rep('src/common/rendering/gles/glad/include/EGL/eglplatform.h', '#elif defined(__unix__) || defined(__APPLE__)\n\n/* X11 (tentative)  */\n',
    '#elif defined(__SWITCH__) /* NX2PORT egl-switch */\n\n'
    'typedef void            *EGLNativeDisplayType;\n'
    'typedef khronos_uint8_t *EGLNativePixmapType;\n'
    'typedef void            *EGLNativeWindowType;\n\n'
    '#elif defined(__unix__) || defined(__APPLE__)\n\n/* X11 (tentative)  */\n', 'NX2PORT egl-switch')
rep('src/common/rendering/gles/glad/include/EGL/eglplatform.h', 'typedef void            *EGLNativeWindowType;\n\n#elif defined(__unix__) || defined(__APPLE__)\n',
    'typedef void            *EGLNativeWindowType;\n\n'
    '#ifndef EGL_CAST /* NX2PORT egl-cast: Mesa\'s egl.h expects the newer header\'s EGL_CAST */\n'
    '#if defined(__cplusplus)\n#define EGL_CAST(type, value) (static_cast<type>(value))\n#else\n#define EGL_CAST(type, value) ((type) (value))\n#endif\n#endif\n\n'
    '#elif defined(__unix__) || defined(__APPLE__)\n', 'NX2PORT egl-cast')
# The gl_multithread worker spins on an empty queue; on x86 it pauses, on ARM it does nothing. Horizon does not
# time-slice threads of equal priority, so the spin can keep the game thread off its core and freeze the first frame
# of a level (found by UZDoom NX2 / RDoom NX, patch 0072). On Switch the worker gives the core away.
rep('src/rendering/hwrenderer/scene/hw_bsp.cpp', '			_mm_pause();\n#endif // ARCH_IA32\n',
    '			_mm_pause();\n#endif // ARCH_IA32\n#ifdef __SWITCH__ // NX2PORT bsp-yield\n			nxhal_yield();\n#endif\n', 'NX2PORT bsp-yield')
rep('src/rendering/hwrenderer/scene/hw_bsp.cpp', 'static RenderJobQueue jobQueue;',
    '#ifdef __SWITCH__ // NX2PORT bsp-yield-decl\nextern "C" void nxhal_yield(void);\n#endif\nstatic RenderJobQueue jobQueue;', 'NX2PORT bsp-yield-decl')

# ---------------------------------------------------------------- Switch 1: Vulkan through Mesa's NVK
# Workarounds learned on hardware by RDoom NX (Renan, Aeon) and kept in UZDoom NX2 (DidierSardine), both GPLv3; the
# patch numbers refer to UZDoom NX2's series. All of them apply only to the original Switch
# (__SWITCH__ without __SWITCH2__); the Switch 2 build is unchanged.

# volk defines a global pointer for every vk* function, and the Mesa SDK's static libvulkan.a defines the same names
# as functions (its libEGL calls them directly, for Zink). On the original Switch volk's names get a prefix, so both
# can be linked; volk still loads everything through the driver's vkGetInstanceProcAddr (nx_egl_stubs.c).
vh = 'libraries/ZVulkan/include/zvulkan/volk/volk.h'
t = rd(vh)
if 'NX2PORT s1vk-volkprefix' not in t:
    names = sorted(set(re.findall(r'^extern PFN_(\w+) (\w+);', t, re.M)))
    names = sorted(set(n for pfn, n in names if pfn == n))
    block = ('#if defined(__SWITCH__) && !defined(__SWITCH2__) /* NX2PORT s1vk-volkprefix */\n' +
             ''.join('#define %s nxvolk_%s\n' % (n, n) for n in names) + '#endif\n')
    a = '#ifndef VOLK_H_\n#define VOLK_H_\n'
    if t.count(nl(a, t)) != 1 or len(names) < 300:
        print('FAILED', vh, 'NX2PORT s1vk-volkprefix'); ok = False
    else:
        wr(vh, t.replace(nl(a, t), nl(a + block, t))); print('ok', vh, 'NX2PORT s1vk-volkprefix (%d names)' % len(names))

# Triangle fans hung the GM20B on the first 3D draw (0025/0026): draw them as indexed triangle lists, with the render
# state UZDoom already has for MoltenVK.
rep('src/common/rendering/vulkan/system/vk_renderdevice.cpp',
    '#ifdef __APPLE__\n	mRenderState.reset(new VkRenderStateMolten(this));\n',
    '#if defined(__APPLE__) || (defined(__SWITCH__) && !defined(__SWITCH2__)) // NX2PORT s1vk-fans\n	mRenderState.reset(new VkRenderStateMolten(this));\n',
    'NX2PORT s1vk-fans')

# ZCULL on depth buffers hung the GM20B on the first draw that used the scene depth (0024). NVK turns ZCULL on only for
# depth images with sampled/transfer usage, so on the original Switch they are attachment-only (transient); SSAO, the
# only reader, is off there. nx_vk_zcull 1 brings the normal usage back, for testing.
rep('src/common/rendering/vulkan/textures/vk_renderbuffers.cpp', '#include "hw_cvars.h"\n',
    '#include "hw_cvars.h"\n'
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) // NX2PORT s1vk-zcull\n'
    'CVAR(Bool, nx_vk_zcull, false, 0)\n'
    'bool nxvk_depth_not_sampled = false;\n'
    'VkImageUsageFlags nxvk_DepthUsage(VkImageUsageFlags usage)\n'
    '{\n'
    '	if (nx_vk_zcull) return usage;\n'
    '	nxvk_depth_not_sampled = true;\n'
    '	return (usage & ~(VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)) | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT;\n'
    '}\n'
    '#define NXVK_DEPTH(u) nxvk_DepthUsage(u)\n'
    '#else\n'
    '#define NXVK_DEPTH(u) (u)\n'
    '#endif\n', 'NX2PORT s1vk-zcull')
rep('src/common/rendering/vulkan/textures/vk_renderbuffers.cpp',
    '	builder.Format(PipelineDepthStencilFormat);\n	builder.Usage(VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);\n',
    '	builder.Format(PipelineDepthStencilFormat);\n	builder.Usage(NXVK_DEPTH(VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)); // NX2PORT s1vk-zcull-pipe\n',
    'NX2PORT s1vk-zcull-pipe')
rep('src/common/rendering/vulkan/textures/vk_renderbuffers.cpp',
    '	builder.Format(SceneDepthStencilFormat);\n	builder.Usage(VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);\n',
    '	builder.Format(SceneDepthStencilFormat);\n	builder.Usage(NXVK_DEPTH(VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)); // NX2PORT s1vk-zcull-scene\n',
    'NX2PORT s1vk-zcull-scene')
rep('src/common/rendering/vulkan/textures/vk_hwtexture.cpp',
    '			.Format(format)\n			.Usage(VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)\n			.DebugName("VkHardwareTexture.DepthStencil")\n',
    '			.Format(format)\n'
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) // NX2PORT s1vk-zcull-tex\n'
    '			.Usage(nxvk_DepthUsage(VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT))\n'
    '#else\n'
    '			.Usage(VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)\n'
    '#endif\n'
    '			.DebugName("VkHardwareTexture.DepthStencil")\n', 'NX2PORT s1vk-zcull-tex')
rep('src/common/rendering/vulkan/textures/vk_hwtexture.cpp', '#include "vk_hwtexture.h"\n',
    '#include "vk_hwtexture.h"\n'
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) // NX2PORT s1vk-zcull-texdecl\n'
    'VkImageUsageFlags nxvk_DepthUsage(VkImageUsageFlags usage);\n'
    '#endif\n', 'NX2PORT s1vk-zcull-texdecl')
rep('src/rendering/hwrenderer/hw_entrypoint.cpp', '			bool useSSAO = (gl_ssao != 0);\n',
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) && defined(HAVE_VULKAN) // NX2PORT s1vk-ssao\n'
    '			extern bool nxvk_depth_not_sampled;   // Vulkan depth buffers without ZCULL cannot be sampled\n'
    '			bool useSSAO = (gl_ssao != 0) && !nxvk_depth_not_sampled;\n'
    '#else\n'
    '			bool useSSAO = (gl_ssao != 0);\n'
    '#endif\n', 'NX2PORT s1vk-ssao')

# Depth bias hung the GM20B too, on the first decal (0026). It is emulated by moving the viewport's depth range for
# biased draws: toward the camera by a small epsilon when the bias pulls closer, away when it pushes farther.
# nx_vk_depthbias 1 uses the native depth bias again.
rs = 'src/common/rendering/vulkan/renderer/vk_renderstate.cpp'
rep(rs, 'CVAR(Int, vk_submit_size, 1000, 0);\n',
    'CVAR(Int, vk_submit_size, 1000, 0);\n'
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) // NX2PORT s1vk-bias\n'
    'CVAR(Bool, nx_vk_depthbias, false, 0)\n'
    'CVAR(Float, nx_vk_depthbias_eps, 1.0f / 8192.0f, 0)\n'
    '#endif\n', 'NX2PORT s1vk-bias')
rep(rs, 'void VkRenderState::ApplyDepthBias()\n{\n',
    'void VkRenderState::ApplyDepthBias()\n{\n'
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) // NX2PORT s1vk-bias-apply\n'
    '	if (!nx_vk_depthbias)\n	{\n		mBias.mChanged = false;   // emulated in ApplyViewport\n		return;\n	}\n'
    '#endif\n', 'NX2PORT s1vk-bias-apply')
rep(rs, '	pipelineKey.DepthBias = !(mBias.mFactor == 0 && mBias.mUnits == 0);\n',
    '	pipelineKey.DepthBias = !(mBias.mFactor == 0 && mBias.mUnits == 0);\n'
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) // NX2PORT s1vk-bias-key\n'
    '	if (!nx_vk_depthbias) pipelineKey.DepthBias = 0;\n'
    '#endif\n', 'NX2PORT s1vk-bias-key')
rep(rs, 'void VkRenderState::ApplyViewport()\n{\n	if (mViewportChanged)\n',
    'void VkRenderState::ApplyViewport()\n{\n'
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) // NX2PORT s1vk-bias-vp\n'
    '	{\n'
    '		int sign = 0;\n'
    '		if (!nx_vk_depthbias && !(mBias.mFactor == 0 && mBias.mUnits == 0))\n'
    '			sign = (mBias.mUnits < 0 || (mBias.mUnits == 0 && mBias.mFactor < 0)) ? -1 : 1;\n'
    '		if (sign != mEmuBiasSign)\n		{\n			mEmuBiasSign = sign;\n			mViewportChanged = true;\n		}\n'
    '	}\n'
    '#endif\n'
    '	if (mViewportChanged)\n', 'NX2PORT s1vk-bias-vp')
rep(rs, '		viewport.minDepth = mViewportDepthMin;\n		viewport.maxDepth = mViewportDepthMax;\n',
    '		viewport.minDepth = mViewportDepthMin;\n		viewport.maxDepth = mViewportDepthMax;\n'
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) // NX2PORT s1vk-bias-range\n'
    '		if (mEmuBiasSign)\n		{\n'
    '			float e = (float)nx_vk_depthbias_eps;\n'
    '			e = e < 0.0f ? 0.0f : (e > 0.01f ? 0.01f : e);\n'
    '			e *= mViewportDepthMax - mViewportDepthMin;\n'
    '			if (mEmuBiasSign < 0) viewport.maxDepth -= e;   // pulled toward the camera (decals, wall sprites)\n'
    '			else viewport.minDepth += e;                     // pushed away from it\n'
    '		}\n'
    '#endif\n', 'NX2PORT s1vk-bias-range')
rep('src/common/rendering/vulkan/renderer/vk_renderstate.h', '	bool mViewportChanged = true;\n',
    '	bool mViewportChanged = true;\n	int mEmuBiasSign = 0;   // NX2PORT s1vk-bias-member: Switch 1, depth bias through the viewport range\n',
    'NX2PORT s1vk-bias-member')

# The Tegra X1 does not snoop the CPU's data cache. NVK on Horizon maps HOST_COHERENT memory uncached, which needs
# nothing; memory that is HOST_CACHED is cleaned when it is unmapped (0013, made conditional in 0020).
rep('libraries/ZVulkan/include/zvulkan/vulkanobjects.h', 'inline void VulkanBuffer::Unmap()\n{\n',
    'inline void VulkanBuffer::Unmap()\n{\n'
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) // NX2PORT s1vk-dcache\n'
    '	{\n'
    '		VkMemoryPropertyFlags flags = 0;\n'
    '		vmaGetAllocationMemoryProperties(device->allocator, allocation, &flags);\n'
    '		VmaAllocationInfo info;\n'
    '		vmaGetAllocationInfo(device->allocator, allocation, &info);\n'
    '		if ((flags & VK_MEMORY_PROPERTY_HOST_CACHED_BIT) && info.pMappedData)\n'
    '			nxvk_DCacheClean(info.pMappedData, (size_t)info.size);\n'
    '	}\n'
    '#endif\n', 'NX2PORT s1vk-dcache')
rep('libraries/ZVulkan/include/zvulkan/vulkanobjects.h', '#include "vulkandevice.h"\n',
    '#include "vulkandevice.h"\n'
    '#if defined(__SWITCH__) && !defined(__SWITCH2__) // NX2PORT s1vk-dcache-decl\n'
    'extern "C" void nxvk_DCacheClean(void *addr, size_t size);   // armDCacheClean, in nx_hal.c\n'
    '#endif\n', 'NX2PORT s1vk-dcache-decl')
# Switch 1 with the Mesa SDK: its headers (newer EGL/GL) come before devkitPro's switch-mesa in portlibs/switch.
rep('src/CMakeLists.txt', '	if( NX_HAVE_EGL ) # NX2PORT egl\n',
    '	if( NX_EXTRA_INCLUDE ) # NX2PORT extra-inc\n'
    '		include_directories( BEFORE SYSTEM "${NX_EXTRA_INCLUDE}" )\n'
    '	endif()\n'
    '	if( NX_HAVE_EGL ) # NX2PORT egl\n', 'NX2PORT extra-inc')

# ---------------------------------------------------------------------------------------------------------------------
# Performance and stability, ported from UZDoom NX2 (DidierSardine) / RDoom NX (Renan, Aeon). Both consoles unless noted.

# NX2PORT perf-ticstab (0055): r_ticstability busy-waits every frame without a new tic to keep the play simulation's
# timing even. On the console that wait burns a CPU core the renderer needs, so it is off by default. Configs saved
# before this change still say "true": they are migrated once (nx_cfgrev 1) right after the global config is read.
rep('src/d_net.cpp', 'CVAR(Bool, r_ticstability, true, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)\n',
    '#ifdef __SWITCH__ // NX2PORT perf-ticstab\n'
    'CVAR(Bool, r_ticstability, false, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)   // UZDoom NX2 0055: no busy wait on the console\n'
    '#else\n'
    'CVAR(Bool, r_ticstability, true, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)\n'
    '#endif\n', 'NX2PORT perf-ticstab')
rep('src/m_misc.cpp', 'void M_LoadDefaults ()\n{\n	GameConfig = new FGameConfigFile;\n	GameConfig->DoGlobalSetup ();\n}\n',
    '#ifdef __SWITCH__ // NX2PORT perf-cfgrev\n'
    '// Port defaults that changed after a config was saved are applied once per revision.\n'
    'CVAR(Int, nx_cfgrev, 0, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)\n'
    'EXTERN_CVAR(Bool, r_ticstability)\n'
    '#endif\n'
    'void M_LoadDefaults ()\n{\n	GameConfig = new FGameConfigFile;\n	GameConfig->DoGlobalSetup ();\n'
    '#ifdef __SWITCH__\n'
    '	if (nx_cfgrev < 1) r_ticstability = false;   // 1: no tic stability busy wait (UZDoom NX2 0055)\n'
    '	nx_cfgrev = 1;\n'
    '#endif\n'
    '}\n', 'NX2PORT perf-cfgrev')

# NX2PORT perf-submit (0032): the frame went to the GPU in very large blocks, so the GPU sat idle while the CPU
# recorded. Blocks of 300 draws on the console instead of 1000.
rep('src/common/rendering/vulkan/renderer/vk_renderstate.cpp', 'CVAR(Int, vk_submit_size, 1000, 0);\n',
    '#ifdef __SWITCH__ // NX2PORT perf-submit\n'
    'CVAR(Int, vk_submit_size, 300, 0);   // UZDoom NX2 0032: smaller blocks keep the GPU busy while the CPU records\n'
    '#else\n'
    'CVAR(Int, vk_submit_size, 1000, 0);\n'
    '#endif\n', 'NX2PORT perf-submit')
# NX2PORT perf-earlysubmit (0032): hand the finished 3D scene to the GPU before post-processing. Only the end-of-frame
# submit waits for a free swapchain image; with the whole frame in it, the scene itself waited for the display.
rep('src/common/rendering/vulkan/system/vk_renderdevice.cpp',
    'void VulkanRenderDevice::PostProcessScene(bool swscene, int fixedcm, float flash, const std::function<void()> &afterBloomDrawEndScene2D)\n{\n',
    '#ifdef __SWITCH__ // NX2PORT perf-earlysubmit\n'
    'CVAR(Bool, rd_vk_earlysubmit, true, 0)   // UZDoom NX2 0032\n'
    '#endif\n'
    'void VulkanRenderDevice::PostProcessScene(bool swscene, int fixedcm, float flash, const std::function<void()> &afterBloomDrawEndScene2D)\n{\n'
    '#ifdef __SWITCH__\n'
    '	// Submit the 3D scene now, so it does not wait for the display with the rest of the frame.\n'
    '	if (rd_vk_earlysubmit) mCommands->FlushCommands(false);\n'
    '#endif\n', 'NX2PORT perf-earlysubmit')

# NX2PORT perf-lights (0010, adapted): dynamic light budget (nx_dynlight_max / nx_dynlight_dist, off by default) and the
# frame rate stabilizer (nx_stabilizer = target FPS; 30 on Switch 1, off on Switch 2). Code in switch2/nx_lights.cpp
# and switch2/nx_governor.cpp; the hooks below only ask them which lights may be used and how bright.
rep('src/CMakeLists.txt', '		common/platform/posix/switch2/switchvideo.cpp )\n',
    '		common/platform/posix/switch2/nx_governor.cpp # NX2PORT perf-src\n'
    '		common/platform/posix/switch2/nx_lights.cpp\n'
    '		common/platform/posix/switch2/switchvideo.cpp )\n', 'NX2PORT perf-src')
rep('src/playsim/a_dynlight.h', '	FDynamicLightTouchLists touchlists;\n',
    '	FDynamicLightTouchLists touchlists;\n\n'
    '	// NX2PORT perf-lightfields: dynamic light budget (nx_lights.cpp)\n'
    '	int nxFrame = 0;		// frame in which the light may be drawn\n'
    '	float nxFade = 0.f;		// brightness multiplier (fading in/out)\n'
    '	bool nxCut = false;		// left out by the light count (fades back in)\n', 'NX2PORT perf-lightfields')
rep('src/rendering/hwrenderer/hw_entrypoint.cpp', '#include "g_levellocals.h"\n#include "a_dynlight.h"\n',
    '#include "g_levellocals.h"\n#include "a_dynlight.h"\n#include "nx_lights.h" // NX2PORT perf-inc-entry\n#include "nx_governor.h"\n', 'NX2PORT perf-inc-entry')
rep('src/rendering/hwrenderer/hw_entrypoint.cpp', '	R_SetupFrame(mainvp, r_viewwindow, camera);\n',
    '	R_SetupFrame(mainvp, r_viewwindow, camera);\n'
    '	// NX2PORT perf-select: frame rate stabilizer, then the dynamic lights that may be drawn this frame\n'
    '	if (mainview) NXGovernor_Frame();\n'
    '	if (mainview && camera->Level->HasDynamicLights) NXLights_Select(camera->Level, mainvp.Pos);\n', 'NX2PORT perf-select')
rep('src/rendering/hwrenderer/hw_dynlightdata.cpp', '	// Multiply intensity from GLDEFS\n	cs *= (float)light->GetLightDefIntensity();\n',
    '	// Multiply intensity from GLDEFS (and the light budget fade, NX2PORT perf-fade-dld)\n'
    '	cs *= (float)light->GetLightDefIntensity() * NXLightFade(light);\n', 'NX2PORT perf-fade-dld')
rep('src/rendering/hwrenderer/hw_dynlightdata.cpp', '#include "hw_dynlightdata.h"\n',
    '#include "hw_dynlightdata.h"\n#include "nx_lights.h" // NX2PORT perf-inc-dld\n', 'NX2PORT perf-inc-dld')
for f in ('src/rendering/hwrenderer/scene/hw_walls.cpp', 'src/rendering/hwrenderer/scene/hw_flats.cpp',
          'src/rendering/hwrenderer/scene/hw_spritelight.cpp'):
    rep(f, '#include "hw_dynlightdata.h"\n',
        '#include "hw_dynlightdata.h"\n#include "nx_lights.h" // NX2PORT perf-inc-scene\n', 'NX2PORT perf-inc-scene')
hw = 'src/rendering/hwrenderer/scene/hw_walls.cpp'
s2 = rd(hw)
if 'NX2PORT perf-lights-wall' not in s2:   # both wall loops (top/bottom light lists)
    o = nl('			if (lightsource->IsActive() && !lightsource->DontLightMap())\n', s2)
    if s2.count(o) != 2: print('FAILED', hw, 'NX2PORT perf-lights-wall'); ok = False
    else:
        wr(hw, s2.replace(o, nl('			if (lightsource->IsActive() && !lightsource->DontLightMap() && NXLightAllowed(lightsource)) // NX2PORT perf-lights-wall\n', s2)))
        print('ok', hw, 'NX2PORT perf-lights-wall')
rep('src/rendering/hwrenderer/scene/hw_flats.cpp', '		if (!light->IsActive() || light->DontLightMap())\n',
    '		if (!light->IsActive() || light->DontLightMap() || !NXLightAllowed(light)) // NX2PORT perf-lights-flat\n', 'NX2PORT perf-lights-flat')
rep('src/rendering/hwrenderer/scene/hw_renderhacks.cpp', '#include "a_sharedglobal.h"\n#include "a_dynlight.h"\n',
    '#include "a_sharedglobal.h"\n#include "a_dynlight.h"\n#include "nx_lights.h" // NX2PORT perf-inc-hacks\n', 'NX2PORT perf-inc-hacks')
rep('src/rendering/hwrenderer/scene/hw_renderhacks.cpp', '			if (!light->IsActive())\n			{\n				continue;\n',
    '			if (!light->IsActive() || !NXLightAllowed(light)) // NX2PORT perf-lights-plane\n			{\n				continue;\n', 'NX2PORT perf-lights-plane')
sl = 'src/rendering/hwrenderer/scene/hw_spritelight.cpp'
rep(sl, '	for(FDynamicLight * light : sec->dlist)\n	{\n		if (light->ShouldLightActor(self))\n',
    '	for(FDynamicLight * light : sec->dlist)\n	{\n		if (light->ShouldLightActor(self) && NXLightAllowed(light)) // NX2PORT perf-allow-spr\n', 'NX2PORT perf-allow-spr')
rep(sl, '					lr *= light->GetLightDefIntensity();\n					lg *= light->GetLightDefIntensity();\n					lb *= light->GetLightDefIntensity();\n',
    '					// NX2PORT perf-fade-spr: GLDEFS intensity and the light budget fade\n'
    '					const float nxint = float(light->GetLightDefIntensity()) * NXLightFade(light);\n'
    '					lr *= nxint;\n					lg *= nxint;\n					lb *= nxint;\n', 'NX2PORT perf-fade-spr')
rep(sl, '			for(FDynamicLight * light : sec->dlist)\n			{\n				if (light->ShouldLightActor(self))\n',
    '			for(FDynamicLight * light : sec->dlist)\n			{\n				if (light->ShouldLightActor(self) && NXLightAllowed(light)) // NX2PORT perf-lights-modela\n', 'NX2PORT perf-lights-modela')
rep(sl, '				for(FDynamicLight * light : subsector->section->dlist)\n				{\n					if (light->ShouldLightActor(self))\n',
    '				for(FDynamicLight * light : subsector->section->dlist)\n				{\n					if (light->ShouldLightActor(self) && NXLightAllowed(light)) // NX2PORT perf-lights-modelb\n', 'NX2PORT perf-lights-modelb')
rep('src/rendering/hwrenderer/scene/hw_sprites.cpp',
    '				di->GetDynSpriteLight(gl_light_sprites ? actor : nullptr, gl_light_particles ? particle : nullptr, out);\n',
    '				// NX2PORT perf-gov-sprlight: at its higher levels the stabilizer stops lighting sprites with dynamic lights\n'
    '				const bool nxlit = NXGov_SpriteLights();\n'
    '				di->GetDynSpriteLight((gl_light_sprites && nxlit) ? actor : nullptr, (gl_light_particles && nxlit) ? particle : nullptr, out);\n',
    'NX2PORT perf-gov-sprlight')
rep('src/rendering/hwrenderer/scene/hw_sprites.cpp', '#include "colorspace.h"\n',
    '#include "colorspace.h"\n#include "nx_governor.h" // NX2PORT perf-inc-spr\n', 'NX2PORT perf-inc-spr')
bsp = 'src/rendering/hwrenderer/scene/hw_bsp.cpp'
rep(bsp, '#include "p_lnspec.h"\n', '#include "nx_governor.h" // NX2PORT perf-inc-bsp\n#include "p_lnspec.h"\n', 'NX2PORT perf-inc-bsp')
rep(bsp, '				double check = r_actorspriteshadowdist;\n',
    '				double check = NXGov_ShadowDist(r_actorspriteshadowdist); // NX2PORT perf-gov-shadowa\n', 'NX2PORT perf-gov-shadowa')
rep(bsp, '			double check = r_actorspriteshadowdist;\n',
    '			double check = NXGov_ShadowDist(r_actorspriteshadowdist); // NX2PORT perf-gov-shadowb\n', 'NX2PORT perf-gov-shadowb')
# Waiting for the GPU, vsync or the frame limiter is idle time for the stabilizer.
rep('src/common/rendering/vulkan/system/vk_commandbuffer.cpp', 'void VkCommandBufferManager::WaitForCommands(bool finish, bool uploadOnly)\n{\n',
    'void VkCommandBufferManager::WaitForCommands(bool finish, bool uploadOnly)\n{\n'
    '	NXGovWaitScope nxwait; // NX2PORT perf-gov-vkwait\n', 'NX2PORT perf-gov-vkwait')
rep('src/common/rendering/vulkan/system/vk_commandbuffer.cpp', '#include "v_video.h"\n',
    '#include "v_video.h"\n#include "nx_governor.h" // NX2PORT perf-inc-vkcb\n', 'NX2PORT perf-inc-vkcb')
rep('src/common/rendering/gl/gl_framebuffer.cpp', 'void OpenGLFrameBuffer::Swap()\n{\n',
    'void OpenGLFrameBuffer::Swap()\n{\n'
    '	NXGovWaitScope nxwait; // NX2PORT perf-gov-glwait\n', 'NX2PORT perf-gov-glwait')
rep('src/common/rendering/gl/gl_framebuffer.cpp', '#include "hw_cvars.h"\n',
    '#include "hw_cvars.h"\n#include "nx_governor.h" // NX2PORT perf-inc-glfb\n', 'NX2PORT perf-inc-glfb')

# NX2PORT perf-lightdedup (0010, adapted to the light buffer): walls and flats lit by the same lights upload the same
# light data one after another. The previous upload's slot is reused when the data is identical (per thread, reset
# whenever the buffer is cleared for a new frame), which saves writes to GPU-visible memory.
lb = 'src/common/rendering/hwrenderer/data/hw_lightbuffer.cpp'
rep(lb, 'static const int ELEMENT_SIZE = (4*sizeof(float));\n',
    'static const int ELEMENT_SIZE = (4*sizeof(float));\n\n'
    '#ifdef __SWITCH__ // NX2PORT perf-lightdedup\n'
    '#include <vector>\n#include <cstring>\n'
    'static std::atomic<unsigned> nxLightGen{ 0 };\n'
    'struct NXLightLast\n{\n'
    '	const void *owner = nullptr;\n	unsigned gen = 0;\n	int index = -1;\n	int size[3] = {};\n	std::vector<float> data[3];\n'
    '	bool Same(const void *o, unsigned g, const int *sz, FDynLightData &d) const\n	{\n'
    '		if (owner != o || gen != g || index < 0) return false;\n'
    '		for (int i = 0; i < 3; i++)\n'
    '			if (size[i] != sz[i] || (sz[i] && memcmp(data[i].data(), d.arrays[i].Data(), sz[i] * ELEMENT_SIZE))) return false;\n'
    '		return true;\n	}\n'
    '	void Keep(const void *o, unsigned g, int idx, const int *sz, FDynLightData &d)\n	{\n'
    '		owner = o; gen = g; index = idx;\n'
    '		for (int i = 0; i < 3; i++) { size[i] = sz[i]; data[i].assign(d.arrays[i].Data(), d.arrays[i].Data() + sz[i] * 4); }\n'
    '	}\n};\n'
    'static thread_local NXLightLast nxLightLast;\n'
    '#endif\n', 'NX2PORT perf-lightdedup')
rep(lb, '	mIndex = 0;\n\n	mPipelinePos++;\n',
    '	mIndex = 0;\n#ifdef __SWITCH__\n	nxLightGen++;   // NX2PORT perf-ldd-clear\n#endif\n\n	mPipelinePos++;\n', 'NX2PORT perf-ldd-clear')
rep(lb, '	if (totalsize <= 1) return -1;	// there are no lights\n\n	unsigned thisindex = mIndex.fetch_add(totalsize);\n',
    '	if (totalsize <= 1) return -1;	// there are no lights\n\n'
    '#ifdef __SWITCH__ // NX2PORT perf-ldd-use\n'
    '	const int nxsz[3] = { size0, size1, size2 };\n'
    '	const unsigned nxgen = nxLightGen.load(std::memory_order_relaxed);\n'
    '	if (nxLightLast.Same(this, nxgen, nxsz, data)) return nxLightLast.index;\n'
    '#endif\n'
    '	unsigned thisindex = mIndex.fetch_add(totalsize);\n', 'NX2PORT perf-ldd-use')
rep(lb, '		memcpy(&copyptr[4 + 4*(size0 + size1)], &data.arrays[2][0], size2 * ELEMENT_SIZE);\n		return thisindex;\n',
    '		memcpy(&copyptr[4 + 4*(size0 + size1)], &data.arrays[2][0], size2 * ELEMENT_SIZE);\n'
    '#ifdef __SWITCH__\n		nxLightLast.Keep(this, nxgen, (int)thisindex, nxsz, data);   // NX2PORT perf-ldd-keep\n#endif\n'
    '		return thisindex;\n', 'NX2PORT perf-ldd-keep')

# NX2PORT stab-fencewait (0071): a GPU that stops answering froze the console forever (infinite fence waits). Waits are
# bounded now: 4 x 5 s, then a fatal error ("GPU hang") instead of a frozen screen. After a hang or a lost device the
# remaining waits are skipped, so the error can still be shown and Vulkan torn down.
cb = 'src/common/rendering/vulkan/system/vk_commandbuffer.cpp'
rep(cb, 'void VkCommandBufferManager::FlushCommands(VulkanCommandBuffer** commands, size_t count, bool finish, bool lastsubmit)\n{\n',
    '#ifdef __SWITCH__ // NX2PORT stab-fencewait\n'
    'extern bool nxvk_device_lost;   // ZVulkan vulkandevice.cpp\n'
    'static void NX_WaitFences(VkDevice device, uint32_t count, const VkFence *fences)\n{\n'
    '	if (nxvk_device_lost || count == 0) return;\n'
    '	for (int i = 0; i < 4; i++)\n	{\n'
    '		const VkResult r = vkWaitForFences(device, count, fences, VK_TRUE, 5000000000ull);\n'
    '		if (r == VK_SUCCESS) return;\n'
    '		if (r != VK_TIMEOUT)\n		{\n'
    '			nxvk_device_lost = true;\n'
    '			VulkanError("The GPU stopped (device lost while waiting for a frame)");\n'
    '		}\n	}\n'
    '	nxvk_device_lost = true;\n'
    '	VulkanError("The GPU did not finish a frame in 20 seconds (GPU hang)");\n'
    '}\n'
    '#endif\n\n'
    'void VkCommandBufferManager::FlushCommands(VulkanCommandBuffer** commands, size_t count, bool finish, bool lastsubmit)\n{\n',
    'NX2PORT stab-fencewait')
rep(cb, '		vkWaitForFences(fb->device->device, 1, &mSubmitFence[currentIndex]->fence, VK_TRUE, std::numeric_limits<uint64_t>::max());\n',
    '#ifdef __SWITCH__\n		NX_WaitFences(fb->device->device, 1, &mSubmitFence[currentIndex]->fence);   // NX2PORT stab-waitflush\n'
    '#else\n		vkWaitForFences(fb->device->device, 1, &mSubmitFence[currentIndex]->fence, VK_TRUE, std::numeric_limits<uint64_t>::max());\n#endif\n',
    'NX2PORT stab-waitflush')
rep(cb, '		vkWaitForFences(fb->device->device, numWaitFences, mSubmitWaitFences, VK_TRUE, std::numeric_limits<uint64_t>::max());\n',
    '#ifdef __SWITCH__\n		NX_WaitFences(fb->device->device, numWaitFences, mSubmitWaitFences);   // NX2PORT stab-waitframe\n'
    '#else\n		vkWaitForFences(fb->device->device, numWaitFences, mSubmitWaitFences, VK_TRUE, std::numeric_limits<uint64_t>::max());\n#endif\n',
    'NX2PORT stab-waitframe')
rep('libraries/ZVulkan/src/vulkandevice.cpp', 'void VulkanDevice::ReleaseResources()\n{\n	if (device)\n		vkDeviceWaitIdle(device);\n',
    '#ifdef __SWITCH__ // NX2PORT stab-devlost\n'
    'bool nxvk_device_lost = false;   // set by the bounded fence waits (vk_commandbuffer.cpp): the GPU hung or was lost\n'
    '#endif\n'
    'void VulkanDevice::ReleaseResources()\n{\n'
    '#ifdef __SWITCH__\n	if (device && !nxvk_device_lost)\n#else\n	if (device)\n#endif\n'
    '		vkDeviceWaitIdle(device);\n', 'NX2PORT stab-devlost')
rep('src/common/rendering/vulkan/system/vk_renderdevice.cpp',
    '	vkDeviceWaitIdle(device->device); // make sure the GPU is no longer using any objects before RAII tears them down\n',
    '#ifdef __SWITCH__ // NX2PORT stab-lostwaitidle: a hung GPU would never go idle\n'
    '	extern bool nxvk_device_lost;\n'
    '	if (!nxvk_device_lost)\n'
    '#endif\n'
    '	vkDeviceWaitIdle(device->device); // make sure the GPU is no longer using any objects before RAII tears them down\n',
    'NX2PORT stab-lostwaitidle')

# ---------------------------------------------------------------- i18n (own block, appended for easy merging)
# Our own screens are translated in nx_i18n.cpp. The in-game "Switch" menu uses UZDoom's LANGUAGE mechanism:
# overlay wadsrc/static/language.nx2port.csv (its short lump name is LANGUAGE) holds the $NXMNU_/$NXVAL_ strings.
rep('src/CMakeLists.txt', '		common/platform/posix/switch2/nx_launcher.cpp\n',
    '		common/platform/posix/switch2/nx_launcher.cpp\n'
    '		common/platform/posix/switch2/nx_i18n.cpp # NX2PORT i18n-src\n', 'NX2PORT i18n-src')
t = rd(md)
if 'NX2PORT i18n-menu' not in t:
    pairs = [
        ('StaticText "Gyro", 1', 'StaticText "$NXMNU_GYRO", 1'),
        ('Option "Gyro aiming", "nx_gyro"', 'Option "$NXMNU_GYRO_AIM", "nx_gyro"'),
        ('Slider "Horizontal sensitivity", "nx_gyro_sens_x"', 'Slider "$NXMNU_SENS_X", "nx_gyro_sens_x"'),
        ('Slider "Vertical sensitivity", "nx_gyro_sens_y"', 'Slider "$NXMNU_SENS_Y", "nx_gyro_sens_y"'),
        ('Option "Turn axis", "nx_gyro_turn_axis"', 'Option "$NXMNU_TURN_AXIS", "nx_gyro_turn_axis"'),
        ('Option "Invert horizontal", "nx_gyro_invert_x"', 'Option "$NXMNU_INVERT_X", "nx_gyro_invert_x"'),
        ('Option "Invert vertical", "nx_gyro_invert_y"', 'Option "$NXMNU_INVERT_Y", "nx_gyro_invert_y"'),
        ('Slider "Dead zone (degrees/s)", "nx_gyro_deadzone"', 'Slider "$NXMNU_DEADZONE", "nx_gyro_deadzone"'),
        ('StaticText "Buttons and video", 1', 'StaticText "$NXMNU_BUTTONS_VIDEO", 1'),
        ('Option "A B X Y buttons", "nx_abxy"', 'Option "$NXMNU_ABXY", "nx_abxy"'),
        ('Option "Frame rate", "nx_fps"', 'Option "$NXMNU_FPS", "nx_fps"'),
        ('Option "TV resolution (after restart)", "nx_tv_res"', 'Option "$NXMNU_TVRES", "nx_tv_res"'),
        ('Option "Renderer on Switch 1 (after restart)", "vid_preferbackend"', 'Option "$NXMNU_BACKEND", "vid_preferbackend"'),
        ('OptionValue "NXGyroModes" { 0, "Off" 1, "Always" 2, "While holding ZL" }',
         'OptionValue "NXGyroModes" { 0, "$NXVAL_OFF" 1, "$NXVAL_ALWAYS" 2, "$NXVAL_HOLD_ZL" }'),
        ('OptionValue "NXTurnAxis" { 0, "Turn the controller (yaw)" 1, "Tilt like a wheel (roll)" 2, "Both" }',
         'OptionValue "NXTurnAxis" { 0, "$NXVAL_YAW" 1, "$NXVAL_ROLL" 2, "$NXVAL_BOTH" }'),
        ('OptionValue "NXFps" { 0, "60" 1, "120 on the console screen" 2, "40/30 (battery saver)" }',
         'OptionValue "NXFps" { 0, "60" 1, "$NXVAL_FPS120" 2, "$NXVAL_FPS4030" }'),
        ('OptionValue "NXTvRes" { 0, "TV native (up to 4K)" 1, "1440p" 2, "1080p" }',
         'OptionValue "NXTvRes" { 0, "$NXVAL_TVNATIVE" 1, "1440p" 2, "1080p" }'),
        ('OptionValue "NXAbxy" { 0, "By label (A confirms)" 1, "By position (Xbox style)" }',
         'OptionValue "NXAbxy" { 0, "$NXVAL_BY_LABEL" 1, "$NXVAL_BY_POS" }'),
    ]
    bad = [a for a, b in pairs if t.count(nl(a, t)) != 1]
    if bad:
        for a in bad: print('FAILED', md, 'NX2PORT i18n-menu:', a)
        ok = False
    else:
        for a, b in pairs: t = t.replace(nl(a, t), nl(b, t))
        t = t.replace(nl('OptionMenu "NXSwitch2Options"\n', t), nl('// NX2PORT i18n-menu: labels from language.nx2port.csv\nOptionMenu "NXSwitch2Options"\n', t), 1)
        wr(md, t); print('ok', md, 'NX2PORT i18n-menu')

# ---------------------------------------------------------------- exit trace (own block, appended for easy merging)
# Quitting a game crashed after main() had returned (black screen, then the console went to HOME). nx_hal.c writes
# every exit step to logs/exit-trace.txt, fsync'ed line by line with timestamps, up to the SD card being unmounted.
# These hooks add the steps inside the engine's shutdown, the Vulkan teardown and libounce's own exit.
# libounce's __appExit runs userAppExit, then the graphics driver's hook (__nx_gpu_exit), the default window
# (__nx_win_exit) and fsdevUnmountAll: the three are wrapped at link time to log around them (nx_hal.c).
rep('src/CMakeLists.txt',
    '	target_link_options( zdoom PRIVATE -Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create ) # NX2PORT threads-wrap\n',
    '	target_link_options( zdoom PRIVATE -Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create ) # NX2PORT threads-wrap\n'
    '	target_link_options( zdoom PRIVATE -Wl,--wrap=__nx_gpu_exit -Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll ) # NX2PORT exittrace-wrap\n',
    'NX2PORT exittrace-wrap')

# The engine's shutdown in GameMain.
rep('src/d_main.cpp', '#ifdef __SWITCH__ // NX2PORT exitlog-decl\nextern "C" void nxhal_log(const char *fmt, ...);\n#endif\n',
    '#ifdef __SWITCH__ // NX2PORT exitlog-decl\nextern "C" void nxhal_log(const char *fmt, ...);\n'
    'extern "C" void nxhal_trace(const char *fmt, ...); // NX2PORT exittrace-decl\n#endif\n', 'NX2PORT exittrace-decl')
rep('src/d_main.cpp', '\tnxhal_log("Exit: cleanup (code %d)\\n", ret);\n#endif\n\tD_Cleanup();\n',
    '\tnxhal_log("Exit: cleanup (code %d)\\n", ret);\n'
    '\tnxhal_trace("Exit: quitting the game (code %d): freeing the engine\'s data, closing the sound", ret); // NX2PORT exittrace-gm\n'
    '#endif\n\tD_Cleanup();\n#ifdef __SWITCH__\n\tnxhal_trace("Exit: engine data freed, sound closed");\n#endif\n',
    'NX2PORT exittrace-gm')
rep('src/d_main.cpp', '\tM_SaveDefaultsFinal();\n',
    '\tM_SaveDefaultsFinal();\n#ifdef __SWITCH__ // NX2PORT exittrace-cfg\n\tnxhal_trace("Exit: settings saved");\n#endif\n',
    'NX2PORT exittrace-cfg')

# OpenAL: the device close stops the audout mixer thread and closes audout (port/openal/nxaudio.cpp).
oal = 'src/common/audio/sound/oalsound.cpp'
rep(oal, '#include "oalload.h"\n',
    '#include "oalload.h"\n#ifdef __SWITCH__ // NX2PORT exittrace-oal-decl\nextern "C" void nxhal_trace(const char *fmt, ...);\n#endif\n',
    'NX2PORT exittrace-oal-decl')
rep(oal, '\talcMakeContextCurrent(NULL);\n\talcDestroyContext(Context);\n\tContext = NULL;\n\talcCloseDevice(Device);\n\tDevice = NULL;\n',
    '#ifdef __SWITCH__ // NX2PORT exittrace-oal-close\n\tnxhal_trace("Sound: closing the OpenAL context and device (audout)");\n#endif\n'
    '\talcMakeContextCurrent(NULL);\n\talcDestroyContext(Context);\n\tContext = NULL;\n\talcCloseDevice(Device);\n\tDevice = NULL;\n'
    '#ifdef __SWITCH__\n\tnxhal_trace("Sound: OpenAL device closed");\n#endif\n', 'NX2PORT exittrace-oal-close')

# Vulkan renderer teardown. RDoom NX patch 0062 (Renan, Aeon; kept in UZDoom NX2 by DidierSardine) fixed a black
# screen and a crash in nvk_FreeDescriptorSets at quit: descriptor sets left in the delete lists were freed after the
# descriptor set manager had destroyed their pools. Their cause was their frame overlap, which this port does not have,
# but the same order exists here: the delete lists are emptied right after the GPU is idle and again before the pools
# go, and a set that still reaches them later is dropped without vkFreeDescriptorSets (its pool already freed it).
vrd = 'src/common/rendering/vulkan/system/vk_renderdevice.cpp'
rep(vrd, 'VulkanRenderDevice::~VulkanRenderDevice()\n{\n',
    '#ifdef __SWITCH__ // NX2PORT exit-vk-decl\n'
    'extern "C" void nxhal_trace(const char *fmt, ...);\n'
    'static size_t NX_DeleteListSize(const VkCommandBufferManager::DeleteList *l)\n{\n'
    '	return l ? l->Buffers.size() + l->Samplers.size() + l->Images.size() + l->ImageViews.size() + l->Framebuffers.size() +\n'
    '		l->AccelStructs.size() + l->DescriptorPools.size() + l->Descriptors.size() + l->Shaders.size() + l->CommandBuffers.size() : 0;\n'
    '}\n'
    'static void NX_TraceDeleteLists(const char *when, VkCommandBufferManager *c)\n{\n'
    '	if (!c) return;\n'
    '	const VkCommandBufferManager::DeleteList *d = c->DrawDeleteList.get(), *t = c->TransferDeleteList.get();\n'
    '	nxhal_trace("Vulkan exit: %s, %u object(s) in the delete lists (%u descriptor set(s), %u descriptor pool(s))", when,\n'
    '		unsigned(NX_DeleteListSize(d) + NX_DeleteListSize(t)),\n'
    '		unsigned((d ? d->Descriptors.size() : 0) + (t ? t->Descriptors.size() : 0)),\n'
    '		unsigned((d ? d->DescriptorPools.size() : 0) + (t ? t->DescriptorPools.size() : 0)));\n'
    '}\n'
    '// After the descriptor set manager is gone: destroying a pool freed its sets, so vkFreeDescriptorSets must not run.\n'
    'static void NX_DropOrphanDescriptorSets(VkCommandBufferManager::DeleteList *l)\n{\n'
    '	if (!l || l->Descriptors.empty()) return;\n'
    '	nxhal_trace("Vulkan exit: %u descriptor set(s) outlived their pool: dropped without vkFreeDescriptorSets", unsigned(l->Descriptors.size()));\n'
    '	for (auto &set : l->Descriptors) (void)set.release();\n'
    '	l->Descriptors.clear();\n'
    '}\n'
    '#endif\n'
    'VulkanRenderDevice::~VulkanRenderDevice()\n{\n', 'NX2PORT exit-vk-decl')
rep(vrd, '	vkDeviceWaitIdle(device->device); // make sure the GPU is no longer using any objects before RAII tears them down\n',
    '	vkDeviceWaitIdle(device->device); // make sure the GPU is no longer using any objects before RAII tears them down\n'
    '#ifdef __SWITCH__ // NX2PORT exit-vk-idle\n'
    '	{\n'
    '		const VkResult nxidle = nxvk_device_lost ? VK_ERROR_DEVICE_LOST : vkDeviceWaitIdle(device->device);\n'
    '		nxhal_trace("Vulkan exit: vkDeviceWaitIdle result %d (0 = the GPU is idle)%s", (int)nxidle,\n'
    '			nxvk_device_lost ? ", not waited: the GPU was lost or hung" : "");\n'
    '		// RDoom NX 0062 (Renan, Aeon), via UZDoom NX2: free what earlier frames left in the delete lists now, while\n'
    '		// every manager and descriptor pool still exists.\n'
    '		if (mCommands)\n'
    '		{\n'
    '			NX_TraceDeleteLists("after the GPU went idle", mCommands.get());\n'
    '			mCommands->DeleteFrameObjects();\n'
    '		}\n'
    '	}\n'
    '#endif\n', 'NX2PORT exit-vk-idle')
rep(vrd, '	if (mShaderManager)\n		mShaderManager->Deinit();\n\n	mCommands->DeleteFrameObjects();\n}\n',
    '	if (mShaderManager)\n		mShaderManager->Deinit();\n\n	mCommands->DeleteFrameObjects();\n'
    '#ifdef __SWITCH__ // NX2PORT exit-vk-order\n'
    '	// The members go in the order the compiler would destroy them anyway (reverse declaration order), one by one so\n'
    '	// the exit trace shows the step a crash or a hang is in. The delete lists are emptied once more before the\n'
    '	// descriptor pools go (RDoom NX 0062).\n'
    '	nxhal_trace("Vulkan exit: render state, render passes and the pipeline cache (written to the SD card)");\n'
    '	mRenderState.reset();\n'
    '	mRaytrace.reset();\n'
    '	mRenderPassManager.reset();\n'
    '	NX_TraceDeleteLists("before the descriptor pools", mCommands.get());\n'
    '	mCommands->DeleteFrameObjects();\n'
    '	nxhal_trace("Vulkan exit: descriptor pools");\n'
    '	mDescriptorSetManager.reset();\n'
    '	nxhal_trace("Vulkan exit: postprocess, scene buffers and shaders");\n'
    '	mPostprocess.reset();\n'
    '	mSaveBuffers.reset();\n'
    '	mScreenBuffers.reset();\n'
    '	mShaderManager.reset();\n'
    '	nxhal_trace("Vulkan exit: swapchain (releases the window\'s images)");\n'
    '	mFramebufferManager.reset();\n'
    '	nxhal_trace("Vulkan exit: textures, samplers and buffers");\n'
    '	mTextureManager.reset();\n'
    '	mSamplerManager.reset();\n'
    '	mBufferManager.reset();\n'
    '	NX_TraceDeleteLists("before the command buffers", mCommands.get());\n'
    '	NX_DropOrphanDescriptorSets(mCommands->DrawDeleteList.get());\n'
    '	NX_DropOrphanDescriptorSets(mCommands->TransferDeleteList.get());\n'
    '	mCommands->DeleteFrameObjects();\n'
    '	mCommands.reset();\n'
    '	nxhal_trace("Vulkan exit: command buffers freed; releasing the device (%ld owner(s))", (long)device.use_count());\n'
    '	device.reset();\n'
    '	nxhal_trace("Vulkan exit: renderer done");\n'
    '#endif\n'
    '}\n', 'NX2PORT exit-vk-order')

# ZVulkan: device memory still allocated, device, instance, surface and swapchain destruction.
zd = 'libraries/ZVulkan/src/vulkandevice.cpp'
rep(zd, 'void VulkanDevice::ReleaseResources()\n{\n',
    '#ifdef __SWITCH__ // NX2PORT exittrace-vkdev-decl\nextern "C" void nxhal_trace(const char *fmt, ...);\n#endif\n'
    'void VulkanDevice::ReleaseResources()\n{\n', 'NX2PORT exittrace-vkdev-decl')
rep(zd, '		vkDeviceWaitIdle(device);\n\n	if (allocator)\n		vmaDestroyAllocator(allocator);\n\n	if (device)\n		vkDestroyDevice(device, nullptr);\n	device = nullptr;\n}\n',
    '		vkDeviceWaitIdle(device);\n\n'
    '#ifdef __SWITCH__ // NX2PORT exittrace-vkdev-free\n'
    '	if (allocator)\n'
    '	{\n'
    '		// Allocations never freed would keep their memory registered with the GPU after the device is gone.\n'
    '		VmaTotalStatistics nxst = {};\n'
    '		vmaCalculateStatistics(allocator, &nxst);\n'
    '		nxhal_trace("Vulkan exit: %u allocation(s) (%llu bytes) still in %u block(s) of device memory (%llu bytes) before vmaDestroyAllocator",\n'
    '			nxst.total.statistics.allocationCount, (unsigned long long)nxst.total.statistics.allocationBytes,\n'
    '			nxst.total.statistics.blockCount, (unsigned long long)nxst.total.statistics.blockBytes);\n'
    '	}\n'
    '#endif\n'
    '	if (allocator)\n		vmaDestroyAllocator(allocator);\n\n'
    '#ifdef __SWITCH__\n	if (device) nxhal_trace("Vulkan exit: vkDestroyDevice...");\n#endif\n'
    '	if (device)\n		vkDestroyDevice(device, nullptr);\n'
    '#ifdef __SWITCH__\n	if (device) nxhal_trace("Vulkan exit: device destroyed");\n#endif\n'
    '	device = nullptr;\n}\n', 'NX2PORT exittrace-vkdev-free')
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
rep(VS, 'static int nx_vklog = 0;\n',
    'extern "C" void nxhal_trace(const char *fmt, ...); // NX2PORT exittrace-vksc-decl\nstatic int nx_vklog = 0;\n',
    'NX2PORT exittrace-vksc-decl')
rep(VS, 'VulkanSwapChain::~VulkanSwapChain()\n{\n	views.clear();\n	images.clear();\n	if (swapchain)\n		vkDestroySwapchainKHR(device->device, swapchain, nullptr);\n}\n',
    'VulkanSwapChain::~VulkanSwapChain()\n{\n	views.clear();\n	images.clear();\n'
    '#ifdef __SWITCH__ // NX2PORT exittrace-vksc-free\n	if (swapchain) nxhal_trace("Vulkan exit: vkDestroySwapchainKHR...");\n#endif\n'
    '	if (swapchain)\n		vkDestroySwapchainKHR(device->device, swapchain, nullptr);\n'
    '#ifdef __SWITCH__\n	if (swapchain) nxhal_trace("Vulkan exit: swapchain destroyed");\n#endif\n}\n', 'NX2PORT exittrace-vksc-free')

print('ALL_OK' if ok else 'SOME_FAILED')
