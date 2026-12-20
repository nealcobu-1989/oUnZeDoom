#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# apply.py IORTCW_DIR - the Switch and Switch 2 changes to iortcw's single-player engine (SP/code), on top of the pinned
# upstream commit (see ../UPSTREAM.txt). Idempotent: each change carries a tag ("OUNZE <name>") and is skipped when the
# tag is already there. The new files (sys_switch.c, the switch/ folder...) come from ../overlay, copied by build.sh.
# Prints ALL_OK last when every change is in.
import os, sys

ROOT = os.path.join(sys.argv[1], 'SP', 'code')
ok = True

def rep(rel, old, new, tag, count=1):
    global ok
    p = os.path.join(ROOT, rel)
    s = open(p, encoding='utf-8', newline='').read()
    if ('OUNZE ' + tag) in s:
        return
    if s.count(old) != count:
        print(f'FAILED {rel}: {tag} ({s.count(old)} matches, expected {count})')
        ok = False
        return
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('ok', rel, tag)

# 1. The platform: AArch64, newlib, no loadable modules.
rep('qcommon/q_platform.h',
    '//================================================================= LINUX ===\n',
    '//================================================================ SWITCH ===\n'
    '// OUNZE platform: Nintendo Switch 2 (libounce) and Switch (libnx), AArch64 with newlib.\n'
    '#if defined(__SWITCH__)\n'
    '#define OS_STRING "switch"\n'
    '#define ID_INLINE inline\n'
    '#define PATH_SEP \'/\'\n'
    '#define ARCH_STRING "aarch64"\n'
    '#define Q3_LITTLE_ENDIAN\n'
    '#define DLL_EXT ".nro"\n'
    '#endif\n\n'
    '//================================================================= LINUX ===\n',
    'platform')

# 2. Game modules linked into the program (sys/sys_static_vm.c) instead of loaded with dlopen.
rep('qcommon/vm.c',
    '\tdo\n\t{\n\t\tretval = FS_FindVM(&startSearch, filename, sizeof(filename), module, (interpret == VMI_NATIVE));',
    '#ifdef OUNZE_STATIC_VMS /* OUNZE static-vm */\n'
    '\t{\n'
    '\t\textern void *Sys_LoadStaticVM( const char *name, vmMainProc *entryPoint, intptr_t (QDECL *systemcalls)(intptr_t, ...) );\n'
    '\t\tvm->dllHandle = Sys_LoadStaticVM( module, &vm->entryPoint, VM_DllSyscall );\n'
    '\t\tif ( vm->dllHandle ) {\n'
    '\t\t\tvm->systemCall = systemCalls;\n'
    '\t\t\treturn vm;\n'
    '\t\t}\n'
    '\t\tCom_Error( ERR_FATAL, "VM_Create: this build has no module named %s", module );\n'
    '\t}\n'
    '#endif\n'
    '\tdo\n\t{\n\t\tretval = FS_FindVM(&startSearch, filename, sizeof(filename), module, (interpret == VMI_NATIVE));',
    'static-vm')
rep('qcommon/vm.c',
    '\tif ( vm->dllHandle ) {\n\t\tSys_UnloadDll( vm->dllHandle );',
    '\tif ( vm->dllHandle ) {\n'
    '#ifdef OUNZE_STATIC_VMS /* OUNZE static-vm-free */\n'
    '\t\textern void Sys_UnloadStaticVM( void *handle );\n'
    '\t\tSys_UnloadStaticVM( vm->dllHandle );\n'
    '#else\n'
    '\t\tSys_UnloadDll( vm->dllHandle );\n'
    '#endif',
    'static-vm-free')

# 3. main() is the port's (switch/nx_rtcw.c: launcher first); iortcw's becomes Sys_EngineMain. The main loop tells the
#    watchdog it is alive.
rep('sys/sys_main.c',
    'int main( int argc, char **argv )\n{',
    '#ifdef __SWITCH__ /* OUNZE main */\n'
    '#undef main\n'
    '#define main Sys_EngineMain\n'
    'int Sys_EngineMain( int argc, char **argv );\n'
    'extern void Sys_SwitchFrame( void );\n'
    '#endif\n'
    'int main( int argc, char **argv )\n{',
    'main')
rep('sys/sys_main.c',
    '\twhile( 1 )\n\t{\n\t\tCom_Frame( );\n\t}',
    '\twhile( 1 )\n\t{\n'
    '#ifdef __SWITCH__ /* OUNZE frame */\n'
    '\t\tSys_SwitchFrame( );\n'
    '#endif\n'
    '\t\tCom_Frame( );\n\t}',
    'frame')

# 4. OpenGL: the original renderer needs the compatibility profile (fixed function). SDL's Switch driver asks for
#    OpenGL ES unless told otherwise; Zink (Switch 2) and Mesa (Switch) both give desktop OpenGL through EGL.
rep('sdl/sdl_glimp.c',
    '\t\tif( ( SDL_window = SDL_CreateWindow( CLIENT_WINDOW_TITLE, x, y,',
    '#if defined(__SWITCH__) && !defined(USE_OPENGLES) /* OUNZE glcompat */\n'
    '\t\t// Before the window: SDL picks the EGL configuration (OpenGL or OpenGL ES) when it makes the window\'s surface.\n'
    '\t\tif ( fixedFunction ) {\n'
    '\t\t\tSDL_GL_SetAttribute( SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY );\n'
    '\t\t\tSDL_GL_SetAttribute( SDL_GL_CONTEXT_MAJOR_VERSION, 2 );\n'
    '\t\t\tSDL_GL_SetAttribute( SDL_GL_CONTEXT_MINOR_VERSION, 1 );\n'
    '\t\t} else {\n'
    '\t\t\tSDL_GL_SetAttribute( SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE );\n'
    '\t\t\tSDL_GL_SetAttribute( SDL_GL_CONTEXT_MAJOR_VERSION, 3 );\n'
    '\t\t\tSDL_GL_SetAttribute( SDL_GL_CONTEXT_MINOR_VERSION, 2 );\n'
    '\t\t}\n'
    '#endif\n'
    '\t\tif( ( SDL_window = SDL_CreateWindow( CLIENT_WINDOW_TITLE, x, y,',
    'glcompat')

# 5. Input: no text input at start (on the console it opens the on-screen keyboard); the pad's buttons go through
#    NX_PadKey (menus get clicks, Escape and arrows); gyro and the menu pointer once per frame.
rep('sdl/sdl_input.c',
    '\tSDL_StartTextInput( );\n\n\tmouseAvailable',
    '#ifndef __SWITCH__ /* OUNZE notext */\n\tSDL_StartTextInput( );\n#endif\n\n\tmouseAvailable',
    'notext')
rep('sdl/sdl_input.c',
    '\t\t\t\tCom_QueueEvent(in_eventTime, SE_KEY, K_PAD0_A + i, pressed, 0, NULL);',
    '#ifdef __SWITCH__ /* OUNZE padkey */\n'
    '\t\t\t\t{\n'
    '\t\t\t\t\textern int NX_PadKey( int key, qboolean down );\n'
    '\t\t\t\t\tint nxKey = NX_PadKey( K_PAD0_A + i, pressed );\n'
    '\t\t\t\t\tif ( nxKey )\n'
    '\t\t\t\t\t\tCom_QueueEvent(in_eventTime, SE_KEY, nxKey, pressed, 0, NULL);\n'
    '\t\t\t\t}\n'
    '#else\n'
    '\t\t\t\tCom_QueueEvent(in_eventTime, SE_KEY, K_PAD0_A + i, pressed, 0, NULL);\n'
    '#endif',
    'padkey')
rep('sdl/sdl_input.c',
    'void IN_Frame( void )\n{\n\tqboolean loading;\n\n\tIN_JoyMove( );\n',
    'void IN_Frame( void )\n{\n\tqboolean loading;\n\n\tIN_JoyMove( );\n'
    '#ifdef __SWITCH__ /* OUNZE inframe */\n'
    '\t{\n\t\textern void Sys_SwitchInputFrame( void );\n\t\tSys_SwitchInputFrame( );\n\t}\n'
    '#endif\n',
    'inframe')

# The loading bar on the first load of each map. RTCW draws its bar from the hunk size that map needed last time
# (hunkusage.dat); the first time there is none and it writes "please wait". Here the bar is drawn then too, moving
# on with time and slowing down (as the oUnZe engines' ounze_loadbar.h does when the work is not known), so every
# load shows a bar as oUnZeDoom does.
rep('ui/ui_main.c',
    '\t} else {\n//\t\tText_Paint( rect->x, rect->y, UI_FONT_DEFAULT, 0.2f, color, "Please Wait...", 0, 0, 0);\n'
    '\t\tText_Paint( rect->x, rect->y, UI_FONT_DEFAULT, 0.2f, color, DC->getTranslatedString( "pleasewait" ), 0, 0, 0 );\n\t}\n',
    '\t} else {\n#if defined(__SWITCH__) /* OUNZE loadbar */\n'
    '\t\tstatic int start, last;\n\t\tint now = trap_Milliseconds();\n\t\tfloat t;\n\n'
    '\t\tif ( !start || now - last > 15000 || now < last ) {   // a new load\n\t\t\tstart = now;\n\t\t}\n'
    '\t\tlast = now;\n\t\tt = ( now - start ) / 1000.0f;\n'
    '\t\tpercentDone = 0.9f * t / ( t + 8.0f );\n'
    '\t\tUI_FilledBar( rect->x, rect->y, rect->w, rect->h, color, NULL, NULL, percentDone, flags );\n#else\n'
    '//\t\tText_Paint( rect->x, rect->y, UI_FONT_DEFAULT, 0.2f, color, "Please Wait...", 0, 0, 0);\n'
    '\t\tText_Paint( rect->x, rect->y, UI_FONT_DEFAULT, 0.2f, color, DC->getTranslatedString( "pleasewait" ), 0, 0, 0 );\n'
    '#endif\n\t}\n',
    'loadbar')

# The on-screen keyboard only while a text field is edited (a save's name): the menus tell the engine through
# ui_nxEditing, which nx_rtcw.c (NX_TextFieldKeyboard) watches. X opened it by hand before, and in menus it got in
# the way (console test).
rep('ui/ui_shared.c',
    '\tif ( g_editingField && down ) {\n\t\tif ( !Item_TextField_HandleKey( g_editItem, key ) ) {\n\t\t\tg_editingField = qfalse;\n'
    '\t\t\tg_editItem = NULL;\n\t\t\treturn;\n\t\t} else if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_MOUSE3 ) {\n'
    '\t\t\tg_editingField = qfalse;\n\t\t\tg_editItem = NULL;\n',
    '\tif ( g_editingField && down ) {\n\t\tif ( !Item_TextField_HandleKey( g_editItem, key ) ) {\n\t\t\tg_editingField = qfalse;\n'
    '\t\t\tg_editItem = NULL;\n#if defined(__SWITCH__) /* OUNZE editkbd */\n\t\t\tDC->setCVar( "ui_nxEditing", "0" );\n#endif\n'
    '\t\t\treturn;\n\t\t} else if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_MOUSE3 ) {\n'
    '\t\t\tg_editingField = qfalse;\n\t\t\tg_editItem = NULL;\n#if defined(__SWITCH__)\n\t\t\tDC->setCVar( "ui_nxEditing", "0" );\n#endif\n',
    'editkbd')
rep('ui/ui_shared.c',
    '\t\t\t\t\titem->cursorPos = 0;\n\t\t\t\t\tg_editingField = qtrue;\n\t\t\t\t\tg_editItem = item;\n',
    '\t\t\t\t\titem->cursorPos = 0;\n\t\t\t\t\tg_editingField = qtrue;\n\t\t\t\t\tg_editItem = item;\n'
    '#if defined(__SWITCH__) /* OUNZE editkbd-click */\n\t\t\t\t\tDC->setCVar( "ui_nxEditing", "1" );\n#endif\n',
    'editkbd-click')
rep('ui/ui_shared.c',
    '\t\t\t\titem->cursorPos = 0;\n\t\t\t\tg_editingField = qtrue;\n\t\t\t\tg_editItem = item;\n',
    '\t\t\t\titem->cursorPos = 0;\n\t\t\t\tg_editingField = qtrue;\n\t\t\t\tg_editItem = item;\n'
    '#if defined(__SWITCH__) /* OUNZE editkbd-enter */\n\t\t\t\tDC->setCVar( "ui_nxEditing", "1" );\n#endif\n',
    'editkbd-enter')

print('ALL_OK' if ok else 'SOME_FAILED')
sys.exit(0 if ok else 1)
