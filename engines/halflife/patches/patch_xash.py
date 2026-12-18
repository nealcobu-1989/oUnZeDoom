#!/usr/bin/env python3
# patch_xash.py XASH_SRC - Xash3D FWGS for Switch 2 (libounce), statically linked. Idempotent: every change carries a
# tag and is skipped when the tag is already in the file. Prints ALL_OK at the end when every change applied.
#
# What changes, in short (README.md has the reasons):
# - waf: `--nswitch` with XASH_NX2=1 in the environment targets Switch 2 (libounce, OunceVK, Cortex-A78C) instead of
#   Switch 1, without libsolder.
# - The engine, the file system, the renderers and the menu are built as static archives; build_nx2.sh isolates the
#   modules (tools/xmod.py) and links one NRO.
# - The library loader (platform/misc/lib_static.c) is ours: it finds modules and symbols in generated tables, and
#   save games keep storing functions by name.
# - main() goes through our Switch 2 front end (nx/hl_main.cpp): logs, launcher, exit path.
# - Changing game from the menu returns to our front end, which starts the engine again.
# - Gyro aiming from the console's motion sensors.
import os, shutil, sys
ROOT = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
OVERLAY = os.path.join(os.path.dirname(HERE), 'overlay', 'xash')
ok = True

def rep(rel, old, new, tag):
    global ok
    p = os.path.join(ROOT, rel)
    s = open(p, encoding='utf-8', newline='').read()
    if tag in s:
        return
    if s.count(old) != 1:
        print(f'FAILED {rel}: {tag} ({s.count(old)} matches)')
        ok = False
        return
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new, 1))
    print('ok', rel, tag)

# ---------------------------------------------------------------- build system
X = 'scripts/waifulib/xcompile.py'
rep(X, "\t\tself.libnx_dir = os.path.join(self.dkp_dir, 'libnx')\n",
    "\t\tself.nx2 = bool(os.getenv('XASH_NX2')) # NX2PORT xc-init: Switch 2 (libounce, OunceVK)\n"
    "\t\tself.libnx_dir = os.path.join(self.dkp_dir, 'libounce' if self.nx2 else 'libnx')\n", 'NX2PORT xc-init')
rep(X, "\t\tself.portlibs_dir = os.path.join(self.dkp_dir, 'portlibs', 'switch')\n",
    "\t\tself.portlibs_dir = os.path.join(self.dkp_dir, 'portlibs', 'switch2' if self.nx2 else 'switch') # NX2PORT xc-portlibs\n"
    "\t\tself.portlibs1_dir = os.path.join(self.dkp_dir, 'portlibs', 'switch')\n", 'NX2PORT xc-portlibs')
rep(X, "\t\tcflags += ['-D__SWITCH__', '-march=armv8-a+crc+crypto', '-mtune=cortex-a57', '-mtp=soft', '-ftls-model=local-exec', '-fPIE']\n",
    "\t\tif self.nx2: # NX2PORT xc-cflags: libounce's switch2_cpu.mk and switch2vars.sh\n"
    "\t\t\tcflags += ['-D__SWITCH__', '-D__SWITCH2__', '-mcpu=cortex-a78c+crypto', '-mtp=soft', '-ftls-model=local-exec', '-fPIC']\n"
    "\t\telse:\n"
    "\t\t\tcflags += ['-D__SWITCH__', '-march=armv8-a+crc+crypto', '-mtune=cortex-a57', '-mtp=soft', '-ftls-model=local-exec', '-fPIE']\n",
    'NX2PORT xc-cflags')
rep(X, "\t\tcflags += ['-isystem %s/include' % self.libnx_dir, '-isystem %s/include' % self.portlibs_dir]\n",
    "\t\tif self.nx2: # NX2PORT xc-inc: '-isystem' and its directory as two arguments (one string is one argv entry)\n"
    "\t\t\tcflags += ['-isystem', '%s/include' % self.libnx_dir, '-isystem', '%s/include' % self.portlibs_dir] # no Switch 1 portlibs: old mbedTLS headers there\n"
    "\t\telse:\n"
    "\t\t\tcflags += ['-isystem %s/include' % self.libnx_dir, '-isystem %s/include' % self.portlibs_dir]\n", 'NX2PORT xc-inc')
rep(X, "\t\tlinkflags = ['-fPIE', '-specs=%s/switch.specs' % self.libnx_dir]\n",
    "\t\tif self.nx2: # NX2PORT xc-link: one static program, nothing loaded at run time\n"
    "\t\t\treturn ['-fPIC', '-specs=%s/switch.specs' % self.libnx_dir]\n"
    "\t\tlinkflags = ['-fPIE', '-specs=%s/switch.specs' % self.libnx_dir]\n", 'NX2PORT xc-link')
rep(X, "\t\tldflags = [] # ['-lm', '-lstdc++']\n",
    "\t\tldflags = [] # ['-lm', '-lstdc++']\n"
    "\t\tif self.nx2: # NX2PORT xc-ld: configure's test programs link against libounce\n"
    "\t\t\tldflags = ['-L%s/lib' % self.libnx_dir, '-L%s/lib' % self.portlibs_dir, '-L%s/lib' % self.portlibs1_dir, '-lstdc++', '-lm', '-lnx']\n",
    'NX2PORT xc-ld')
rep(X, "\t\tconf.environ['STRIP'] = nswitch.strip()\n",
    "\t\tconf.environ['STRIP'] = nswitch.strip()\n"
    "\t\tif nswitch.nx2: # NX2PORT xc-env\n"
    "\t\t\tconf.environ['AR'] = nswitch.gen_gcc_toolchain_path() + 'ar'\n"
    "\t\t\tconf.env.NX2 = True\n", 'NX2PORT xc-env')

# The PC builds in MSYS2: the native compiler writes Windows paths (E:/...) into its .d files, which waf's gccdeps
# cannot map back to the source tree. Without it waf scans includes itself.
rep('wscript', "\tif not conf.options.WAFCACHE:\n\t\tconf.load('gccdeps')\n",
    "\tif not conf.options.WAFCACHE and not os.getenv('XASH_NX2'): # NX2PORT no-gccdeps\n\t\tconf.load('gccdeps')\n", 'NX2PORT no-gccdeps')
rep('wscript', "\tif conf.env.DEST_OS == 'nswitch':\n\t\tconf.check_cfg(package='solder'",
    "\tif conf.env.DEST_OS == 'nswitch' and conf.env.NX2: # NX2PORT no-solder\n"
    "\t\tconf.check_cc(lib='m')\n"
    "\telif conf.env.DEST_OS == 'nswitch':\n\t\tconf.check_cfg(package='solder'", 'NX2PORT no-solder')

E = 'engine/wscript'
rep(E, "\t\t\tif conf.env.DEST_OS == 'nswitch': # remove libstdc++ linking from SDL2, we link it later\n\t\t\t\tconf.env.LIB_SDL2.remove('stdc++')\n",
    "\t\t\tif conf.env.DEST_OS == 'nswitch' and 'stdc++' in conf.env.LIB_SDL2: # remove libstdc++ linking from SDL2, we link it later # NX2PORT sdl-stdc\n"
    "\t\t\t\tconf.env.LIB_SDL2.remove('stdc++')\n", 'NX2PORT sdl-stdc')
rep(E, "\tconf.define_cond('XASH_STATIC_LIBS', conf.env.STATIC_LINKING)\n",
    "\tconf.define_cond('XASH_STATIC_LIBS', conf.env.STATIC_LINKING or conf.env.NX2) # NX2PORT static-libs\n", 'NX2PORT static-libs')
rep(E, "\telif bld.env.DEST_OS == 'nswitch':\n\t\tlibs += ['SOLDER']\n",
    "\telif bld.env.DEST_OS == 'nswitch' and bld.env.NX2: # NX2PORT nx2-libs: linked by build_nx2.sh\n"
    "\t\tpass\n"
    "\telif bld.env.DEST_OS == 'nswitch':\n\t\tlibs += ['SOLDER']\n", 'NX2PORT nx2-libs')
rep(E, "\t\tf(source = source,\n\t\t\ttarget = 'xash',\n",
    "\t\tif bld.env.NX2: # NX2PORT nx2-stlib: the program is linked by build_nx2.sh with the isolated modules\n"
    "\t\t\tf = bld.stlib\n"
    "\t\tf(source = source,\n\t\t\ttarget = 'xash',\n", 'NX2PORT nx2-stlib')

# The modules are static archives on Switch 2 (isolated afterwards by tools/xmod.py).
rep('filesystem/wscript', "\tbld.shlib(target = 'filesystem_stdio',",
    "\t(bld.stlib if bld.env.NX2 else bld.shlib)(target = 'filesystem_stdio', # NX2PORT stlib", 'NX2PORT stlib')
rep('ref/gl/wscript', "\t\tbld.shlib(source = source,\n\t\t\ttarget = k,",
    "\t\t(bld.stlib if bld.env.NX2 else bld.shlib)(source = source, # NX2PORT stlib\n\t\t\ttarget = k,", 'NX2PORT stlib')
rep('ref/soft/wscript', "\tbld.shlib(source   = bld.path.ant_glob('*.c'),",
    "\t(bld.stlib if bld.env.NX2 else bld.shlib)(source   = bld.path.ant_glob('*.c'), # NX2PORT stlib", 'NX2PORT stlib')
rep('3rdparty/mainui/wscript', "\tbld.shlib(\n\t\tsource   = source,\n\t\ttarget   = 'menu',",
    "\t(bld.stlib if bld.env.NX2 else bld.shlib)( # NX2PORT stlib\n\t\tsource   = source,\n\t\ttarget   = 'menu',", 'NX2PORT stlib')

# ---------------------------------------------------------------- engine
rep('engine/common/launcher.c', "int main( int argc, char **argv )\n{\n",
    "#if defined( __SWITCH2__ ) // NX2PORT main: our front end (nx/hl_main.cpp) runs the engine\n"
    "int NX2_Main( int argc, char **argv, int (*host_main)( int, char ** ));\n"
    "static int NX2_HostMain( int argc, char **argv )\n"
    "{\n\treturn Host_Main( argc, argv, XASH_GAMEDIR, 0, Sys_ChangeGame );\n}\n"
    "#endif\n\n"
    "int main( int argc, char **argv )\n{\n"
    "#if defined( __SWITCH2__ )\n\treturn NX2_Main( argc, argv, NX2_HostMain );\n#endif\n", 'NX2PORT main')

# Changing game (the menu's "Custom game"): no chaining of NROs here. The front end gets the new arguments and starts
# the engine again once Host_Main has returned.
rep('engine/common/system.c', "#if XASH_NSWITCH\n\tchar cmdline[4096] = \"\";",
    "#if XASH_NSWITCH && defined( __SWITCH2__ ) // NX2PORT newinstance\n"
    "\t{\n"
    "\t\tvoid NX2_RequestRestart( int argc, char **argv );\n"
    "\t\tNX2_RequestRestart( count, newargs );\n"
    "\t\tHost_ShutdownWithReason( finalmsg );\n"
    "\t\tHost_ExitInMain();\n"
    "\t}\n"
    "#elif XASH_NSWITCH\n\tchar cmdline[4096] = \"\";", 'NX2PORT newinstance')

# Switch 1's platform file needs libsolder; Switch 2 uses sys_nx2.c (overlay) instead.
rep('engine/platform/nswitch/sys_nswitch.c', '#include "platform/platform.h"\n#include <stdlib.h>\n',
    '#include "platform/platform.h"\n#if !defined( __SWITCH2__ ) // NX2PORT s1-only: see sys_nx2.c\n#include <stdlib.h>\n', 'NX2PORT s1-only')
p = os.path.join(ROOT, 'engine/platform/nswitch/sys_nswitch.c')
s = open(p, encoding='utf-8', newline='').read()
if 'NX2PORT s1-end' not in s:
    open(p, 'a', encoding='utf-8', newline='').write('#endif // !__SWITCH2__ NX2PORT s1-end\n')
    print('ok sys_nswitch.c s1-end')

# Gyro: the console's controllers all have one, read through libounce (SDL's Switch driver has no sensors); the
# readings are factory-calibrated, so no calibration pass.
J = 'engine/platform/sdl2/joy_sdl2.c'
rep(J, "\t\tJoy_SetCapabilities( have_gyro, num_touchpads, SDLash_GameControllerPreset( g_current_gamepad ));\n",
    "#if defined( __SWITCH2__ ) // NX2PORT gyro-caps\n"
    "\t\t{\n\t\t\tqboolean NX2_GyroAvailable( void );\n\t\t\thave_gyro = NX2_GyroAvailable();\n\t\t}\n"
    "#endif\n"
    "\t\tJoy_SetCapabilities( have_gyro, num_touchpads, SDLash_GameControllerPreset( g_current_gamepad ));\n"
    "#if defined( __SWITCH2__ )\n"
    "\t\tif( have_gyro )\n\t\t\tJoy_SetCalibrationState( JOY_CALIBRATED );\n"
    "#endif\n", 'NX2PORT gyro-caps')
rep('engine/platform/sdl2/host_sdl2.c',
    "\twhile( host.status != HOST_CRASHED && !host.shutdown_issued && SDL_PollEvent( &event ) )\n\t\tSDLash_EventHandler( &event );\n",
    "\twhile( host.status != HOST_CRASHED && !host.shutdown_issued && SDL_PollEvent( &event ) )\n\t\tSDLash_EventHandler( &event );\n"
    "#if defined( __SWITCH2__ ) // NX2PORT gyro-poll\n"
    "\t{\n\t\tvoid NX2_Frame( void );\n\t\tNX2_Frame();\n\t}\n"
    "#endif\n", 'NX2PORT gyro-poll')

# The window is 1920x1080 on Switch 2 (handheld too).
rep('common/defaults.h', "#elif XASH_NSWITCH\n\t#define DEFAULT_TOUCH_ENABLE \"1\"\n\t#define DEFAULT_M_IGNORE     \"1\"\n\t#define DEFAULT_MODE_WIDTH   1280\n\t#define DEFAULT_MODE_HEIGHT  720\n",
    "#elif XASH_NSWITCH && defined( __SWITCH2__ ) // NX2PORT defaults\n"
    "\t#define DEFAULT_TOUCH_ENABLE \"0\"\n\t#define DEFAULT_M_IGNORE     \"1\"\n\t#define DEFAULT_MODE_WIDTH   1920\n\t#define DEFAULT_MODE_HEIGHT  1080\n"
    "\t#define DEFAULT_ALLOWCONSOLE 1\n"
    "#elif XASH_NSWITCH\n\t#define DEFAULT_TOUCH_ENABLE \"1\"\n\t#define DEFAULT_M_IGNORE     \"1\"\n\t#define DEFAULT_MODE_WIDTH   1280\n\t#define DEFAULT_MODE_HEIGHT  720\n",
    'NX2PORT defaults')

# ---------------------------------------------------------------- loading screen with a bar
# As oUnZeDoom shows its start screen: while a map loads, the "loading" plaque (over the levelshot when there is one,
# else over black) and a bar under it, in Half-Life's HUD orange (engine/client/ounze_loadbar.h, zlib, the progress
# model every oUnZe engine shares). CL_PrecacheResources reports the world and then each resource (real counts) and
# redraws that frame at most 15 times a second, through the frozen screen of the loading plaque too. Background
# maps behind the main menu show no bar.
CS = 'engine/client/cl_scrn.c'
rep(CS, '/*\n================\nSCR_DrawPlaque\n================\n*/\nstatic qboolean SCR_DrawPlaque( void )\n{\n'
    '\tif(( cl_allow_levelshots.value && !cls.changelevel ) || cl.background )\n\t{\n'
    '\t\tint levelshot = ref.dllFuncs.GL_LoadTexture( cl_levelshot_name.string, NULL, 0, TF_IMAGE );\n'
    '\t\tref.dllFuncs.GL_SetRenderMode( kRenderNormal );\n'
    '\t\tref.dllFuncs.R_DrawStretchPic( 0, 0, refState.width, refState.height, 0, 0, 1, 1, levelshot );\n'
    '\t\tif( !cl.background ) CL_DrawHUD( CL_LOADING );\n\n\t\treturn true;\n\t}\n\n\treturn false;\n}\n',
    '#if XASH_NSWITCH // OUNZE loadbar\n#include "ounze_loadbar.h"\nstatic ounze_loadbar scr_loadbar;\n\n'
    'static void SCR_LoadBarFill( void *ctx, int role, int x, int y, int w, int h )\n{\n'
    '\t// Half-Life\'s HUD orange\n'
    '\tstatic const byte colors[4][3] = { { 150, 100, 30 }, { 18, 18, 18 }, { 255, 160, 0 }, { 255, 208, 112 } };\n'
    '\t(void)ctx;\n'
    '\tref.dllFuncs.FillRGBA( kRenderTransTexture, x, y, w, h, colors[role][0], colors[role][1], colors[role][2], 255 );\n}\n\n'
    'static void SCR_DrawLoadBar( void )\n{\n\tint x, y, w, h;\n\n'
    '\tounze_loadbar_begin( &scr_loadbar, Platform_DoubleTime( ));\n'
    '\tounze_loadbar_rect( refState.width, refState.height, &x, &y, &w, &h );\n'
    '\tounze_loadbar_draw( &scr_loadbar, Platform_DoubleTime( ), SCR_LoadBarFill, NULL, x, y, w, h );\n}\n\n'
    '/*\n================\nSCR_LoadingProgress\n\nmore work known / work done while a map loads; redraws the loading screen now and then\n================\n*/\n'
    'void SCR_LoadingProgress( int units_add, int units_done )\n{\n\tfloat saved;\n\n'
    '\tounze_loadbar_begin( &scr_loadbar, Platform_DoubleTime( ));\n'
    '\tounze_loadbar_add( &scr_loadbar, units_add );\n\tounze_loadbar_step( &scr_loadbar, units_done );\n'
    '\tif( cl.background || cls.state < ca_connecting || cls.state > ca_validate )\n\t\treturn;\n'
    '\tif( !ounze_loadbar_due( &scr_loadbar, Platform_DoubleTime( )))\n\t\treturn;\n'
    '\tsaved = cls.disable_screen;\n\tcls.disable_screen = 0.0f;\n'
    '\tSCR_UpdateScreen();\n'
    '\tcls.disable_screen = saved;\n}\n#endif\n\n'
    '/*\n================\nSCR_DrawPlaque\n================\n*/\nstatic qboolean SCR_DrawPlaque( void )\n{\n'
    '\tif(( cl_allow_levelshots.value && !cls.changelevel ) || cl.background )\n\t{\n'
    '\t\tint levelshot = ref.dllFuncs.GL_LoadTexture( cl_levelshot_name.string, NULL, 0, TF_IMAGE );\n'
    '\t\tref.dllFuncs.GL_SetRenderMode( kRenderNormal );\n'
    '\t\tref.dllFuncs.R_DrawStretchPic( 0, 0, refState.width, refState.height, 0, 0, 1, 1, levelshot );\n'
    '\t\tif( !cl.background ) CL_DrawHUD( CL_LOADING );\n'
    '#if XASH_NSWITCH // OUNZE loadbar\n\t\tif( !cl.background ) SCR_DrawLoadBar();\n#endif\n\n\t\treturn true;\n\t}\n\n'
    '#if XASH_NSWITCH // OUNZE loadbar: no levelshot, a black screen with the plaque and the bar\n'
    '\tif( !cl.background )\n\t{\n'
    '\t\tref.dllFuncs.FillRGBA( kRenderTransTexture, 0, 0, refState.width, refState.height, 0, 0, 0, 255 );\n'
    '\t\tCL_DrawHUD( CL_LOADING );\n\t\tSCR_DrawLoadBar();\n\t\treturn true;\n\t}\n#endif\n\n'
    '\treturn false;\n}\n', 'OUNZE loadbar')
rep(CS, 'void SCR_BeginLoadingPlaque( qboolean is_background )\n{\n',
    'void SCR_BeginLoadingPlaque( qboolean is_background )\n{\n'
    '#if XASH_NSWITCH // OUNZE loadbar-begin: each load starts its own bar\n'
    '\tounze_loadbar_end( &scr_loadbar );\n\tif( !is_background )\n\t\tounze_loadbar_begin( &scr_loadbar, Platform_DoubleTime( ));\n#endif\n',
    'OUNZE loadbar-begin')
rep(CS, 'void SCR_EndLoadingPlaque( void )\n{\n',
    'void SCR_EndLoadingPlaque( void )\n{\n#if XASH_NSWITCH // OUNZE loadbar-end\n\tounze_loadbar_end( &scr_loadbar );\n#endif\n',
    'OUNZE loadbar-end')
rep('engine/client/client.h', 'void SCR_EndLoadingPlaque( void );\n',
    'void SCR_EndLoadingPlaque( void );\n#if XASH_NSWITCH // OUNZE loadbar-h\nvoid SCR_LoadingProgress( int units_add, int units_done );\n#endif\n',
    'OUNZE loadbar-h')
CM = 'engine/client/cl_main.c'
rep(CM, '\t\tcl.models[pRes->nIndex] = Mod_LoadWorld( pRes->szFileName, true );\n',
    '#if XASH_NSWITCH // OUNZE loadbar-world\n\t\tSCR_LoadingProgress( 0, 0 );\n#endif\n'
    '\t\tcl.models[pRes->nIndex] = Mod_LoadWorld( pRes->szFileName, true );\n'
    '#if XASH_NSWITCH\n\t\tSCR_LoadingProgress( 0, 0 );\n#endif\n', 'OUNZE loadbar-world')
rep(CM, '\tif( cls.state != ca_active )\n\t\tS_BeginRegistration();\n\n\t// precache all the remaining resources where order is doesn\'t matter\n',
    '\tif( cls.state != ca_active )\n\t\tS_BeginRegistration();\n\n'
    '#if XASH_NSWITCH // OUNZE loadbar-count: the work ahead\n\t{\n\t\tint n = 0;\n\n'
    '\t\tfor( pRes = cl.resourcesonhand.pNext; pRes && pRes != &cl.resourcesonhand; pRes = pRes->pNext )\n'
    '\t\t\tif( !FBitSet( pRes->ucFlags, RES_PRECACHED ))\n\t\t\t\tn++;\n'
    '\t\tSCR_LoadingProgress( n, 0 );\n\t}\n#endif\n\n'
    '\t// precache all the remaining resources where order is doesn\'t matter\n', 'OUNZE loadbar-count')
rep(CM, '\t\tdefault:\n\t\t\tbreak;\n\t\t}\n\n\t\tSetBits( pRes->ucFlags, RES_PRECACHED );\n\t}\n',
    '\t\tdefault:\n\t\t\tbreak;\n\t\t}\n\n\t\tSetBits( pRes->ucFlags, RES_PRECACHED );\n'
    '#if XASH_NSWITCH // OUNZE loadbar-step\n\t\tSCR_LoadingProgress( 0, 1 );\n#endif\n\t}\n', 'OUNZE loadbar-step')

# ---------------------------------------------------------------- overlay files (copied whole)
for dirpath, _, files in os.walk(OVERLAY):
    for f in files:
        src = os.path.join(dirpath, f)
        rel = os.path.relpath(src, OVERLAY)
        dst = os.path.join(ROOT, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if not os.path.exists(dst) or open(src, 'rb').read() != open(dst, 'rb').read():
            shutil.copyfile(src, dst)
            print('ok overlay', rel)

print('ALL_OK' if ok else 'SOME_FAILED')
