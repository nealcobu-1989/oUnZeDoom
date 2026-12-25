/*
Copyright (C) 2003-2012 Andrey Nazarov
Copyright (C) 2026 oUnZe contributors (Switch 2 port)

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

// q2_sys.c - Q2PRO's system layer for Switch 2 (and Switch). Takes the place of src/unix/system.c, from which most of
// it comes. Differences:
// - No dlopen: the game libraries are linked into the program (each one isolated, see isolate_game.sh) and
//   Sys_LoadLibrary picks one from a table by the game directory in the path it is given.
// - Quitting and fatal errors go back to our main() (longjmp) instead of calling exit(), so the port's own exit
//   path (thread report, watchdog, relaunch) always runs.
// - The system console is our log: stdout is quake2.log, and errors also go to quake2-err.log.

#include "shared/shared.h"
#include "common/cmd.h"
#include "common/common.h"
#include "common/cvar.h"
#include "common/files.h"
#include "client/client.h"
#include "client/video.h"
#include "system/system.h"

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <errno.h>
#include <setjmp.h>
#include <time.h>
#include <pthread.h>

#include "q2_nx.h"

cvar_t  *sys_basedir;
cvar_t  *sys_libdir;
cvar_t  *sys_homedir;

static pthread_t main_thread;
static jmp_buf *s_quit_jmp;
static int s_quit_code;

// ---------------------------------------------------------------- the static game libraries

typedef struct {
    const char *name;       // what the log calls it
    void *(*get_api)(void *import);
    const void *(*get_api_ex)(const void *import);
    // The module's writable data (isolate_game.sh): restored before every load after the first, so the game starts
    // as fresh as a library loaded again from disk.
    char *data_start, *data_end, *bss_start, *bss_end;
    char *data_copy;
    bool loaded;
} nxq2_game_t;

// The isolated game objects (isolate_game.sh renames their GetGameAPI and GetGameAPIEx).
void *q2g_baseq2_GetGameAPI(void *import);
void *q2g_xatrix_GetGameAPI(void *import);
void *q2g_rogue_GetGameAPI(void *import);
void *q2g_rr_GetGameAPI(void *import);
const void *q2g_rr_GetGameAPIEx(const void *import);

#define GAME_SECTIONS(n) \
    extern char __start_q2g_data_##n[] __attribute__((weak)), __stop_q2g_data_##n[] __attribute__((weak)); \
    extern char __start_q2g_bss_##n[] __attribute__((weak)), __stop_q2g_bss_##n[] __attribute__((weak));
GAME_SECTIONS(baseq2)
GAME_SECTIONS(xatrix)
GAME_SECTIONS(rogue)
GAME_SECTIONS(rr)
#define SECTIONS_OF(n) __start_q2g_data_##n, __stop_q2g_data_##n, __start_q2g_bss_##n, __stop_q2g_bss_##n

static nxq2_game_t s_games[] = {
    { "baseq2 (Q2PRO's original game code)", q2g_baseq2_GetGameAPI, NULL, SECTIONS_OF(baseq2) },
    { "xatrix (The Reckoning, Yamagi Quake II)", q2g_xatrix_GetGameAPI, NULL, SECTIONS_OF(xatrix) },
    { "rogue (Ground Zero, Yamagi Quake II)", q2g_rogue_GetGameAPI, NULL, SECTIONS_OF(rogue) },
    { "re-release (q2pro-rerelease-dll)", q2g_rr_GetGameAPI, q2g_rr_GetGameAPIEx, SECTIONS_OF(rr) },
};

// First load: keep a copy of the module's initial data. Later loads: put it back and clear its bss.
static void fresh_start(nxq2_game_t *g)
{
    size_t data = g->data_end - g->data_start, bss = g->bss_end - g->bss_start;
    if (!g->data_start || !g->data_end) {
        Com_WPrintf("%s: its data sections were not found; it keeps its state between games\n", g->name);
        return;
    }
    if (!g->loaded) {
        g->data_copy = malloc(data ? data : 1);
        if (g->data_copy)
            memcpy(g->data_copy, g->data_start, data);
        g->loaded = true;
        Com_DPrintf("%s: %zu bytes of data, %zu of bss\n", g->name, data, bss);
        return;
    }
    if (g->data_copy)
        memcpy(g->data_start, g->data_copy, data);
    if (g->bss_start && bss)
        memset(g->bss_start, 0, bss);
}

// The game directory is the next to last part of the path the server builds: <libdir>/<gamedir>/gamearm64.so.
static nxq2_game_t *pick_game(const char *path)
{
    char dir[MAX_QPATH] = "";
    const char *end = strrchr(path, '/');
    if (end) {
        const char *start = end;
        while (start > path && start[-1] != '/')
            start--;
        size_t n = end - start;
        if (n < sizeof(dir)) {
            memcpy(dir, start, n);
            dir[n] = 0;
        }
    }
    // The re-release game code plays every map of the re-release (base game, both mission packs, Quake II 64, Call of
    // the Machine) and the data-only mods made for it.
    if (nxq2_edition == NXQ2_RERELEASE)
        return &s_games[3];
    if (!Q_stricmp(dir, "xatrix"))
        return &s_games[1];
    if (!Q_stricmp(dir, "rogue"))
        return &s_games[2];
    // baseq2 and any data-only mod of the original game
    return &s_games[0];
}

void Sys_FreeLibrary(void *handle)
{
    (void)handle;
}

void *Sys_LoadLibrary(const char *path, const char *sym, void **handle)
{
    nxq2_game_t *g = pick_game(path);
    *handle = NULL;
    if (sym && strcmp(sym, "GetGameAPI")) {
        Com_SetLastError(va("%s: only game libraries are linked in", sym));
        return NULL;
    }
    Com_Printf("Game code: %s (asked for %s)\n", g->name, path);
    fresh_start(g);
    *handle = (void *)g;
    return sym ? (void *)g->get_api : NULL;
}

void *Sys_GetProcAddress(void *handle, const char *sym)
{
    const nxq2_game_t *g = handle;
    if (g && !strcmp(sym, "GetGameAPI"))
        return (void *)g->get_api;
    if (g && !strcmp(sym, "GetGameAPIEx") && g->get_api_ex)
        return (void *)g->get_api_ex;
    Com_SetLastError(va("%s not found", sym));
    return NULL;
}

// ---------------------------------------------------------------- general routines

void Sys_DebugBreak(void)
{
    nxhal_log("Sys_DebugBreak\n");
}

bool Sys_IsMainThread(void)
{
    return pthread_equal(main_thread, pthread_self());
}

unsigned Sys_Milliseconds(void)
{
    struct timespec ts;
    (void)clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000UL + ts.tv_nsec / 1000000UL;
}

// Never returns: back to nxq2_run(), after Com_Quit has shut everything down.
void Sys_Quit(void)
{
    nxhal_trace("Exit: Q2PRO has shut down (Sys_Quit)");
    s_quit_code = EXIT_SUCCESS;
    if (s_quit_jmp)
        longjmp(*s_quit_jmp, 1);
    exit(EXIT_SUCCESS);
}

// The port's controller bindings and Switch settings go in right after default.cfg (apply_q2.py "pad-defaults"):
// default.cfg begins with unbindall.
void Sys_AddDefaultConfig(void)
{
}

void Sys_Sleep(int msec)
{
    struct timespec req = {
        .tv_sec = msec / 1000,
        .tv_nsec = (msec % 1000) * 1000000
    };
    nanosleep(&req, NULL);
}

const char *Sys_ErrorString(int err)
{
    return strerror(err);
}

bool Sys_SetNonBlock(int fd, bool nb)
{
    int ret = fcntl(fd, F_GETFL, 0);
    if (ret == -1)
        return false;
    if ((bool)(ret & O_NONBLOCK) == nb)
        return true;
    return fcntl(fd, F_SETFL, ret ^ O_NONBLOCK) == 0;
}

void Sys_Init(void)
{
    // basedir: the edition's data (rerelease/ or classic/); homedir: where configs, saves and screenshots go.
    sys_basedir = Cvar_Get("basedir", nxq2_basedir, CVAR_NOSET);
    sys_homedir = Cvar_Get("homedir", nxq2_homedir, CVAR_NOSET);
    sys_libdir = Cvar_Get("libdir", nxq2_basedir, CVAR_NOSET);
}

void Sys_Error(const char *error, ...)
{
    va_list     argptr;
    char        text[MAXERRORMSG];

    va_start(argptr, error);
    Q_vsnprintf(text, sizeof(text), error, argptr);
    va_end(argptr);

    fprintf(stderr, "********************\nFATAL: %s\n********************\n", text);
    nxhal_trace("Exit: fatal error: %s", text);

    if (vid && vid->fatal_shutdown)
        vid->fatal_shutdown();

    nxhal_show_error(text);
    s_quit_code = EXIT_FAILURE;
    if (s_quit_jmp)
        longjmp(*s_quit_jmp, 1);
    exit(EXIT_FAILURE);
}

// ---------------------------------------------------------------- system console = our log

static bool s_con_error;

void Sys_RunConsole(void) {}
void Sys_SetConsoleTitle(const char *title) { (void)title; }
void Sys_LoadHistory(void) {}
void Sys_SaveHistory(void) {}

void Sys_SetConsoleColor(color_index_t color)
{
    s_con_error = color == COLOR_RED || color == COLOR_YELLOW;
}

void Sys_ConsoleOutput(const char *text, size_t len)
{
    if (nxhal_log_level() == 0)
        return;
    // Q2PRO's high-bit characters (green console text) are written as plain ASCII.
    char buf[1024];
    while (len) {
        size_t n = len < sizeof(buf) ? len : sizeof(buf);
        for (size_t i = 0; i < n; i++) {
            unsigned char c = (unsigned char)text[i] & 127;
            buf[i] = (c < 32 && c != '\n' && c != '\t') ? '.' : (char)c;
        }
        fwrite(buf, 1, n, stdout);
        if (s_con_error)
            fwrite(buf, 1, n, stderr);
        text += n;
        len -= n;
    }
}

// ---------------------------------------------------------------- files

void Sys_ListFiles_r(listfiles_t *list, const char *path, int depth)
{
    struct dirent *ent;
    DIR *dir;
    struct stat st;
    char fullpath[MAX_OSPATH];
    char *name;
    void *info;

    if (list->count >= MAX_LISTED_FILES) {
        return;
    }

    if ((dir = opendir(path)) == NULL) {
        return;
    }

    while ((ent = readdir(dir)) != NULL) {
        if (ent->d_name[0] == '.') {
            continue; // ignore dotfiles
        }

        if (Q_concat(fullpath, sizeof(fullpath), path, "/",
                     ent->d_name) >= sizeof(fullpath)) {
            continue;
        }

        st.st_mode = 0;

        // the SD card's dirent gives the type: avoid stat() where we can
        if (!(list->flags & FS_SEARCH_EXTRAINFO)) {
            if (ent->d_type == DT_DIR)
                st.st_mode = S_IFDIR;
            else if (ent->d_type == DT_REG)
                st.st_mode = S_IFREG;
        }

        if (st.st_mode == 0 && stat(fullpath, &st) == -1) {
            continue;
        }

        // pattern search implies recursive search
        if ((list->flags & (FS_SEARCH_BYFILTER | FS_SEARCH_RECURSIVE))
            && S_ISDIR(st.st_mode) && depth < MAX_LISTED_DEPTH) {
            Sys_ListFiles_r(list, fullpath, depth + 1);

            // re-check count
            if (list->count >= MAX_LISTED_FILES) {
                break;
            }
        }

        // check type
        if (list->flags & FS_SEARCH_DIRSONLY) {
            if (!S_ISDIR(st.st_mode)) {
                continue;
            }
        } else {
            if (!S_ISREG(st.st_mode)) {
                continue;
            }
        }

        // check filter
        if (list->filter) {
            if (list->flags & FS_SEARCH_BYFILTER) {
                if (!FS_WildCmp(list->filter, fullpath + list->baselen)) {
                    continue;
                }
            } else {
                if (!FS_ExtCmp(list->filter, ent->d_name)) {
                    continue;
                }
            }
        }

        // skip path
        name = fullpath + list->baselen;

        // strip extension
        if (list->flags & FS_SEARCH_STRIPEXT) {
            *COM_FileExtension(name) = 0;

            if (!*name) {
                continue;
            }
        }

        // copy info off
        if (list->flags & FS_SEARCH_EXTRAINFO) {
            info = FS_CopyInfo(name, st.st_size, st.st_ctime, st.st_mtime);
        } else {
            info = FS_CopyString(name);
        }

        list->files = FS_ReallocList(list->files, list->count + 1);
        list->files[list->count++] = info;

        if (list->count >= MAX_LISTED_FILES) {
            break;
        }
    }

    closedir(dir);
}

// ---------------------------------------------------------------- the engine's main loop

// Runs Q2PRO until the player quits, the system asks the program to close, or a fatal error. Returns the exit code.
int nxq2_run(int argc, char **argv)
{
    jmp_buf quit;
    s_quit_jmp = &quit;
    if (setjmp(quit)) {
        s_quit_jmp = NULL;
        return s_quit_code;
    }

    main_thread = pthread_self();
    nxhal_trace_heap("Q2PRO: starting");
    Qcommon_Init(argc, argv);
    nxhal_trace_heap("Q2PRO: initialized");

    while (nxhal_applet_loop())
        Qcommon_Frame();

    nxhal_trace("Exit: the system asked the program to close");
    Com_Quit(NULL, ERR_DISCONNECT);
    return EXIT_SUCCESS;    // never gets here: Com_Quit ends in Sys_Quit
}
