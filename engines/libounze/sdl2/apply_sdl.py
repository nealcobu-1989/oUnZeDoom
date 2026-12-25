#!/usr/bin/env python3
# Patches devkitPro's SDL 2.28 (switch-sdl-2.28) for a native Switch 2 build on libounce. Idempotent.
# From the PokeDaisy port (steps 1-5); libounze adds SDL_Vulkan_* on the console's window (steps 6-9).
# SPDX-License-Identifier: Zlib (this script; the SDL files it copies keep SDL's zlib licence and notices).
import os, shutil, sys
ROOT = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
ok = True
def rep(rel, old, new, tag):
    global ok
    p = os.path.join(ROOT, rel)
    s = open(p, encoding='utf-8', newline='').read()
    if tag in s: return
    if s.count(old) != 1:
        print(f'FAILED {rel}: {tag} ({s.count(old)} matches)'); ok = False; return
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new, 1)); print('ok', rel, tag)

# 1. Audio through audout (devkitPro's switch-sdl-2.28-audout driver), the same path the UZDoom port uses:
#    libounce routes audout to the Switch 2 audio service.
for f in ('SDL_switchaudio.c', 'SDL_switchaudio.h'):
    dst = os.path.join(ROOT, 'src/audio/switch', f)
    src = os.path.join(HERE, 'sdl_audout', f)
    if open(src, 'rb').read() != open(dst, 'rb').read():
        shutil.copyfile(src, dst); print('ok audout', f)

# 2. The Switch 2 screen is 1080p in handheld mode too.
rep('src/video/switch/SDL_switchvideo.c',
    '            if(operationMode == AppletOperationMode_Handheld) {\n                SDL_SetWindowSize(switch_window, 1280, 720);',
    '            if(operationMode == AppletOperationMode_Handheld) {\n#if defined(__SWITCH2__) /* NX2PORT 1080p */\n                SDL_SetWindowSize(switch_window, 1920, 1080);\n#else\n                SDL_SetWindowSize(switch_window, 1280, 720);\n#endif',
    'NX2PORT 1080p')

# 3. Input files replaced whole (sdl_nx2/, each marked as altered): Joy-Con 2 mouse mode (SDL_switchmouse.c), 1080p
#    touch with the right finger ids (SDL_switchtouch.c), text from a hardware keyboard (SDL_switchkeyboard.c), and
#    Return / Escape from the on-screen keyboard's OK / cancel (SDL_switchswkb.c).
for f in ('SDL_switchmouse.c', 'SDL_switchtouch.c', 'SDL_switchkeyboard.c', 'SDL_switchswkb.c'):
    dst = os.path.join(ROOT, 'src/video/switch', f)
    src = os.path.join(HERE, 'sdl_nx2', f)
    if open(src, 'rb').read() != open(dst, 'rb').read():
        shutil.copyfile(src, dst); print('ok input', f)

# 4. A hardware keyboard keeps typing while a text field is open (the on-screen keyboard's mode stops all input).
rep('src/video/switch/SDL_switchvideo.c',
    '        SWITCH_PollMouse();\n    }\n',
    '        SWITCH_PollMouse();\n    }\n'
    '    else if(SWITCH_HardwareTextInput()) { /* NX2PORT kbd */\n        SWITCH_PollKeyboard();\n    }\n',
    'NX2PORT kbd')
rep('src/video/switch/SDL_switchswkb.h',
    'extern void SWITCH_StopTextInput(_THIS);',
    'extern void SWITCH_StopTextInput(_THIS);\nextern SDL_bool SWITCH_HardwareTextInput(void); /* NX2PORT kbd */',
    'NX2PORT kbd')

# 5. While a Joy-Con is a mouse, its shoulder buttons click: the game doesn't get them (SWITCH_PointerButtonMask).
rep('src/joystick/switch/SDL_sysjoystick.c',
    open(os.path.join(HERE, 'sdl_nx2', 'joy_old.txt')).read(),
    open(os.path.join(HERE, 'sdl_nx2', 'joy_new.txt')).read(),
    'NX2PORT pointer-mask')

# 6. Vulkan: SDL_Vulkan_* on the default NWindow (VK_NN_vi_surface), with the driver linked into the program.
shutil.copyfile(os.path.join(HERE, 'SDL_switchvulkan.c'), os.path.join(ROOT, 'src/video/switch/SDL_switchvulkan.c'))
shutil.copyfile(os.path.join(HERE, 'SDL_switchvulkan.h'), os.path.join(ROOT, 'src/video/switch/SDL_switchvulkan.h'))
print('ok vulkan files')
rep('CMakeLists.txt',
    '    set(SDL_VIDEO_OPENGL 1)\n    set(HAVE_VIDEO_OPENGL TRUE)\n  endif()\n  set(SDL_STATIC_PIC ON)\n',
    '    set(SDL_VIDEO_OPENGL 1)\n    set(HAVE_VIDEO_OPENGL TRUE)\n    set(SDL_VIDEO_VULKAN 1) # OUNZE vulkan: the driver is linked in, no loader\n  endif()\n  set(SDL_STATIC_PIC ON)\n',
    'OUNZE vulkan')
# 7. No loadable modules on the console, and the VI surface platform.
rep('src/video/SDL_vulkan_internal.h',
    '#if SDL_LOADSO_DISABLED || SDL_LOADSO_DUMMY\n#error You should not be here.\n#endif\n',
    '#if (SDL_LOADSO_DISABLED || SDL_LOADSO_DUMMY) && !SDL_VIDEO_DRIVER_SWITCH /* OUNZE vulkan */\n#error You should not be here.\n#endif\n'
    '#if SDL_VIDEO_DRIVER_SWITCH\n#define VK_USE_PLATFORM_VI_NN\n#endif\n',
    'OUNZE vulkan')
# 8. The driver's Vulkan hooks, and Vulkan windows without an EGL surface on the same NWindow.
rep('src/video/switch/SDL_switchvideo.c',
    '#include "SDL_switchswkb.h"\n',
    '#include "SDL_switchswkb.h"\n#include "SDL_switchvulkan.h" /* OUNZE vulkan */\n',
    'SDL_switchvulkan.h')
rep('src/video/switch/SDL_switchvideo.c',
    '    device->GL_DefaultProfileConfig = SWITCH_GLES_DefaultProfileConfig;\n',
    '    device->GL_DefaultProfileConfig = SWITCH_GLES_DefaultProfileConfig;\n'
    '#if SDL_VIDEO_VULKAN /* OUNZE vulkan-hooks */\n'
    '    device->Vulkan_LoadLibrary = SWITCH_Vulkan_LoadLibrary;\n'
    '    device->Vulkan_UnloadLibrary = SWITCH_Vulkan_UnloadLibrary;\n'
    '    device->Vulkan_GetInstanceExtensions = SWITCH_Vulkan_GetInstanceExtensions;\n'
    '    device->Vulkan_CreateSurface = SWITCH_Vulkan_CreateSurface;\n'
    '    device->Vulkan_GetDrawableSize = SWITCH_Vulkan_GetDrawableSize;\n'
    '#endif\n',
    'OUNZE vulkan-hooks')
rep('src/video/switch/SDL_switchvideo.c',
    '    if (!_this->egl_data) {\n        return SDL_SetError("EGL not initialized");\n    }\n',
    '    if (!_this->egl_data && !(window->flags & SDL_WINDOW_VULKAN)) { /* OUNZE vulkan-window */\n        return SDL_SetError("EGL not initialized");\n    }\n',
    'OUNZE vulkan-window')
rep('src/video/switch/SDL_switchvideo.c',
    '    window_data->egl_surface = SDL_EGL_CreateSurface(_this, nWindow);\n    if (window_data->egl_surface == EGL_NO_SURFACE) {\n        return SDL_SetError("Could not create GLES window surface");\n    }\n',
    '    if (window->flags & SDL_WINDOW_VULKAN) { /* OUNZE vulkan-nosurface: the swapchain takes the NWindow */\n'
    '        window_data->egl_surface = EGL_NO_SURFACE;\n    } else {\n'
    '    window_data->egl_surface = SDL_EGL_CreateSurface(_this, nWindow);\n    if (window_data->egl_surface == EGL_NO_SURFACE) {\n        return SDL_SetError("Could not create GLES window surface");\n    }\n    }\n',
    'OUNZE vulkan-nosurface')

print('ALL_OK' if ok else 'SOME_FAILED')
