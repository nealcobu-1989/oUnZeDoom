// Q2PRO's config.h for the Switch builds (written by hand: meson generates it on other systems).
#pragma once
#define REVISION 0
#define VERSION "r0~" Q2PRO_COMMIT
#define CPUSTRING "arm64"
#ifdef __SWITCH2__
#define BUILDSTRING "Switch2"
#else
#define BUILDSTRING "Switch"
#endif
#define BASEGAME "baseq2"
#define DEFGAME ""
#define DATADIR "."
#define LIBDIR "."
#define HOMEDIR ""
#define R_TEXTURE_FORMATS "png jpg tga"
#define VID_GEOMETRY "1920x1080"
#define VID_MODELIST "1920x1080"
#define DEFGLPROFILE ""
#define USE_LITTLE_ENDIAN 1
#define USE_PROTOCOL_EXTENSIONS 1
#define USE_ZLIB 1
#define USE_PNG 1
#define USE_JPG 1
#define USE_TGA 1
#define USE_MD3 1
#define USE_MD5 1
#define USE_UI 1
#define USE_SNDDMA 1
#define USE_SYSCON 1
#define USE_SAVEGAMES 1
#define USE_AUTOREPLY 1
#define USE_MVD_SERVER 1
#define USE_MVD_CLIENT 1
// USE_AVCODEC comes from CMake (-DUSE_AVCODEC=1), only when FFmpeg is linked: Q2PRO tests it with #ifdef.
#define USE_NXPAD 1
