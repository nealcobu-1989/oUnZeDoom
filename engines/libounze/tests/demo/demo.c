/* libounze launcher demo: the generic launcher with three made-up games and the files of
 * sdmc:/switch/ounze-test/mods/ as mods. PLAY writes the command line it would give an engine to demo-results.txt
 * and returns to the homebrew menu. It shows the UI, the console's fonts, the eleven languages (OPTIONS), profiles,
 * the file browser (X in the mods step) and OTHER GAMES on the console.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include "ounze/ounze.h"
#include "ounze/ounze_i18n.h"
#include "ounze/ounze_launcher.h"

static int scan_games(void *user, ounze_game *out, int max)
{
	(void)user;
	static const struct { const char *id, *title, *sub, *detail; uint32_t color; bool mods; const char *missing; } g[] = {
		{ "demo-quake", "Quake (demo entry)", "id1 + hipnotic + rogue", "A made-up entry: the launcher shows what an engine reports.", 0xC0803A, true, "" },
		{ "demo-q2", "Quake II (demo entry)", "baseq2", "Another made-up entry, with mods.", 0x5A9A5A, true, "" },
		{ "demo-missing", "Hexen II (demo entry)", "data1", "An entry whose data is missing.", 0x8A5AC0, false, "Missing: data1/pak1.pak (demo)" },
	};
	int n = 0;
	for (size_t i = 0; i < sizeof g / sizeof g[0] && n < max; i++, n++)
	{
		snprintf(out[n].id, sizeof out[n].id, "%s", g[i].id);
		snprintf(out[n].title, sizeof out[n].title, "%s", g[i].title);
		snprintf(out[n].subtitle, sizeof out[n].subtitle, "%s", g[i].sub);
		snprintf(out[n].detail, sizeof out[n].detail, "%s", g[i].detail);
		snprintf(out[n].missing, sizeof out[n].missing, "%s", g[i].missing);
		out[n].color = g[i].color;
		out[n].has_mods = g[i].mods;
	}
	return n;
}

static int scan_mods(void *user, const ounze_game *game, ounze_mod *out, int max)
{
	(void)user; (void)game;
	char dir[256];
	ounze_path(dir, sizeof dir, "mods/");
	int n = 0;
	if (n < max)
	{
		snprintf(out[n].id, sizeof out[n].id, "required-patch.pk3");
		snprintf(out[n].title, sizeof out[n].title, "required-patch.pk3 (demo)");
		out[n].required = true;
		n++;
	}
	DIR *d = opendir(dir);
	if (!d) return n;
	struct dirent *e;
	while ((e = readdir(d)) && n < max)
	{
		if (e->d_name[0] == '.') continue;
		snprintf(out[n].id, sizeof out[n].id, "%s%s", dir, e->d_name);
		snprintf(out[n].title, sizeof out[n].title, "%.95s", e->d_name);
		snprintf(out[n].detail, sizeof out[n].detail, "%s", "A file from mods/.");
		n++;
	}
	closedir(d);
	return n;
}

static const char *build_args(void *user, const ounze_profile *p, char *args, size_t size)
{
	(void)user;
	int k = snprintf(args, size, "-game %s", p->game);
	for (int i = 0; i < p->nmods && k > 0 && (size_t)k < size; i++) k += snprintf(args + k, size - (size_t)k, " -file \"%s\"", p->mods[i]);
	if (p->args[0] && k > 0 && (size_t)k < size) snprintf(args + k, size - (size_t)k, " %s", p->args);
	return NULL;
}

int main(int argc, char **argv)
{
	static const char *const folders[] = { "mods/", NULL };
	ounze_config cfg = { 0 };
	cfg.engine = "ounze-test";
	cfg.title = "libounze demo";
	cfg.log_name = "demo";
	cfg.folders = folders;
	ounze_init(&cfg);
	ounze_set_args(argc, argv);
	static const char *const speeds[] = { "Slow", "Normal", "Fast" };
	static const ounze_option opts[] = { { "demo_speed", "Demo speed", "An engine's own option, saved with the launcher's.", speeds, 3, 1 } };
	ounze_launcher l = { 0 };
	l.title = "libounze demo";
#ifdef __SWITCH2__
	l.tagline = "for Switch 2";
#else
	l.tagline = "for Switch";
#endif
	l.accent = (ounze_color){ 230, 120, 60, 255 };
	l.scan_games = scan_games;
	l.scan_mods = scan_mods;
	l.build_args = build_args;
	l.options = opts;
	l.option_count = 1;
	l.credits = "libounze test program. zlib licence.";
	l.mods_folder = "mods/";
	ounze_launch out;
	int r = ounze_launcher_run(&l, argc, argv, &out);
	FILE *f = fopen("sdmc:/switch/ounze-test/demo-results.txt", "a");
	if (f)
	{
		fprintf(f, "action %d, profile \"%s\", game %s, language %s, demo_speed %d, args: %s\n", r, out.profile.name,
			out.profile.game, ounze_i18n_tag(), ounze_setting("demo_speed", 1), out.args);
		fclose(f);
	}
	ounze_launcher_session_end();
	ounze_leave(0);
	return 0;
}
