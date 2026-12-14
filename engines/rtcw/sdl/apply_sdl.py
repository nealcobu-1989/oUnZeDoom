#!/usr/bin/env python3
# Patches devkitPro's SDL 2.28 (switch-sdl-2.28) for a native Switch 2 build on libounce. Idempotent.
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

print('ALL_OK' if ok else 'SOME_FAILED')
