/* libounze - a generic launcher: RECENT (profiles), PLAY (games, then mods), OTHER GAMES (registry) and OPTIONS,
 * drawn with ounze_ui before the engine starts. The engine fills in the games, mods, options and command line through
 * callbacks.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 *
 * Files in the engine's root: profiles/<name>.txt (one per profile), profiles/_stats.txt (play time),
 * profiles/_launcher.txt (settings: lang, log, fps, tvres, gyro and the engine's own option keys),
 * profiles/_pending.txt (a start asked for by another engine).
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ounze_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OUNZE_MAX_MODS 32

typedef struct ounze_game
{
	char id[64];          /* stable id: profiles refer to it ("id1", "quake-rerelease", "blood-fresh-supply") */
	char title[96];       /* "Quake" */
	char subtitle[128];   /* "Steam re-release, id1 + hipnotic + rogue" */
	char detail[512];     /* side panel text, already translated */
	char missing[256];    /* not empty: what is missing (shown in red; the game cannot start) */
	uint32_t color;       /* accent 0xRRGGBB, 0 = the launcher's */
	bool has_mods;        /* show the mods step for this game */
} ounze_game;

typedef struct ounze_mod
{
	char id[256];         /* what the engine gets back (a path or a name) */
	char title[96];
	char detail[256];
	bool required;        /* always on (a patch the game needs) */
	bool on_by_default;
} ounze_mod;

typedef struct ounze_option
{
	const char *key;              /* in _launcher.txt; read it with ounze_setting(key, def) */
	const char *label;            /* English, translated through ounze_tr */
	const char *help;
	const char *const *values;    /* English names of the values */
	int count;
	int def;
} ounze_option;

typedef struct ounze_profile
{
	char name[64];
	char game[64];
	int nmods;
	char mods[OUNZE_MAX_MODS][256];
	char args[256];               /* extra command line, free text */
	bool favorite;
	long seconds, last;           /* play time, last start (epoch) */
} ounze_profile;

enum
{
	OUNZE_LAUNCHER_NO_VIDEO = 1u << 0,   /* no frame rate / TV resolution rows in OPTIONS */
	OUNZE_LAUNCHER_NO_GYRO = 1u << 1,    /* no gyro row */
};

typedef struct ounze_launcher
{
	const char *title;            /* "vkQuake" */
	const char *tagline;          /* "for Switch 2" (translated) */
	ounze_color accent;
	void *user;
	int (*scan_games)(void *user, ounze_game *out, int max);
	int (*scan_mods)(void *user, const ounze_game *game, ounze_mod *out, int max);   /* optional */
	/* Writes the engine's command line (after argv[0]) for p into args. Returns NULL, or an error to show. */
	const char *(*build_args)(void *user, const ounze_profile *p, char *args, size_t size);
	const ounze_option *options;
	int option_count;
	const char *credits;          /* OPTIONS side panel: engine authors and licence (translated by the engine) */
	const char *const *mod_extensions;   /* file browser filter (".pak", ".pk3"...), NULL-terminated; NULL = all */
	const char *mods_folder;      /* where the file browser starts, relative to the root ("mods/") */
	unsigned flags;               /* OUNZE_LAUNCHER_* */
	const ounze_ui_config *ui;    /* fonts; NULL = the console's */
} ounze_launcher;

enum { OUNZE_LAUNCH_QUIT, OUNZE_LAUNCH_PLAY, OUNZE_LAUNCH_CHAINED };

typedef struct ounze_launch
{
	int action;                   /* OUNZE_LAUNCH_* */
	ounze_profile profile;
	char args[2048];              /* from build_args; split it with ounze_split_args */
} ounze_launch;

/* Runs the launcher until the player starts a game, quits, or starts another engine's game (CHAINED: return from
 * main now). argv: "--ounze-game <id>" (from another engine) or a pending start skip the menus. The UI is closed
 * before it returns. */
int ounze_launcher_run(const ounze_launcher *l, int argc, char **argv, ounze_launch *out);
/* Adds the time since the start to the profile's play time. Call when the game ends. */
void ounze_launcher_session_end(void);
/* A value from profiles/_launcher.txt: "lang" (code), "log", "fps", "tvres", "gyro" or an engine option key. */
int ounze_setting(const char *key, int def);
void ounze_setting_set(const char *key, int value);
/* Splits a command line in place (double quotes group words). Returns argc; argv[argc] = NULL when room. */
int ounze_split_args(char *line, char **argv, int max);
/* A modal file browser on the SD card. exts: NULL-terminated filter, NULL = every file. want_folder: picks a folder
 * (X) instead of a file. Returns true with the path in out. The UI must be open. */
bool ounze_browse(const char *title, const char *start_dir, const char *const *exts, bool want_folder, char *out,
	size_t size);
/* The system keyboard. Returns true when the player confirmed. */
bool ounze_ask_text(const char *header, const char *guide, char *text, size_t size);

#ifdef __cplusplus
}
#endif
