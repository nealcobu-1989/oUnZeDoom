/*
Copyright (C) 2026 oUnZe contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/
// nxq_launcher.cpp - the front end of the Quake port (vkQuake) for Switch 2 and Switch.
//
// Three tabs, drawn with nx_ui into a libnx framebuffer before Vulkan starts:
//   GAMES   Quake and the add-ons found in the data folder (the 2021 re-release, or the classic id1 layout).
//   MODS    any other game folder there (a mod), to run on top of the chosen game.
//   OPTIONS edition, frame rate, render resolution, TV resolution, graphics, gyro, language, logging.
// The choice becomes vkQuake's command line. vkQuake's own menus (Maps, Mods, Options) work as on the PC.
// The look follows oUnZeDoom's launcher (nx_launcher.cpp); the code is new.
#include <switch.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "nx_hal.h"
#include "nx_i18n.h"
#include "nx_ui.h"
#include "nxq_launcher.h"

using namespace nxui;
using nxi18n::T;
using nxi18n::F;

namespace {

// ------------------------------------------------------------------ data

struct Settings
{
	int lang = NXL_AUTO;
	int fps = 0;         // 0 = 60, 1 = 40 handheld / 30 TV, 2 = 30
	int scale = 0;       // index in kScales
	int tv = 0;          // 0 TV's own, 1 1440p, 2 1080p (Switch 2)
	int gfx = 0;         // 0 fast, 1 full (vkQuake's own settings)
	int gyro = 1;
	int log = 1;
	int edition = 0;     // index in the editions found
	std::string game = "id1", mod;
};

#ifdef NXQ_QS
// QuakeSpasm (Switch 1): r_scale divides the 3D view's resolution by a whole number.
const int kScales[] = { 100, 50, 33 };
#else
const int kScales[] = { 100, 90, 80, 70, 60, 50 };
#endif
const int kNumScales = int(sizeof kScales / sizeof kScales[0]);
#ifdef __SWITCH2__
const int kFpsModes = 3;   // 60, 40 (30 on a TV), 30
#else
const int kFpsModes = 2;   // 60, 30 (the original Switch has no 40 Hz mode)
#endif

struct Edition
{
	std::string basedir;     // no trailing slash
	bool rerelease;
};

struct Game
{
	const char *dir, *title, *flag;   // flag: "-hipnotic", "-rogue" or "" (then -game dir, except for id1)
	const char *blurb;
};

// The re-release ships id1, hipnotic, rogue, dopa, mg1 and (since its 2026 update) mg3; q64 (Quake 64) is an add-on.
const Game kGames[] = {
	{ "id1", "Quake", "", "The original four episodes, by id Software (1996)." },
	{ "hipnotic", "Scourge of Armagon", "-hipnotic", "Mission pack 1, by Hipnotic Interactive (1997)." },
	{ "rogue", "Dissolution of Eternity", "-rogue", "Mission pack 2, by Rogue Entertainment (1997)." },
	{ "dopa", "Dimension of the Past", "", "Episode 5, by MachineGames (2016)." },
	{ "mg1", "Dimension of the Machine", "", "The 2021 expansion, by MachineGames." },
	{ "mg3", "Dawn of the Machine", "", "The 2026 expansion, by MachineGames." },
	{ "q64", "Quake 64", "", "The Nintendo 64 version (1998), from the re-release's add-ons." },
};
const int kNumGames = int(sizeof kGames / sizeof kGames[0]);

// Folders in the data folder that are not mods.
const char *const kNotMods[] = { "id1", "hipnotic", "rogue", "dopa", "mg1", "mg3", "q64", "ctf", "logs", "profiles", "config", "cache",
	"classic", "launcher", "screenshots", "localization", "music", "gfx", "sound", "maps", "progs", nullptr };

Settings S;
std::vector<Edition> editions;
std::vector<int> games;              // indices in kGames, for the current edition
std::vector<std::string> mods;        // folder names; "" = none
std::string self_path;

bool exists(const std::string &p)
{
	struct stat st;
	return stat(p.c_str(), &st) == 0;
}

bool is_dir(const std::string &p)
{
	struct stat st;
	return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool has_ext(const char *name, const char *ext)
{
	size_t n = strlen(name), e = strlen(ext);
	return n > e && !strcasecmp(name + n - e, ext);
}

// A game folder: a .pak or .pk3, progs.dat, or a maps folder.
bool looks_like_game(const std::string &dir)
{
	DIR *d = opendir(dir.c_str());
	if (!d) return false;
	bool yes = false;
	while (struct dirent *e = readdir(d))
	{
		if (has_ext(e->d_name, ".pak") || has_ext(e->d_name, ".pk3") || !strcasecmp(e->d_name, "progs.dat") ||
			!strcasecmp(e->d_name, "maps"))
		{
			yes = true;
			break;
		}
	}
	closedir(d);
	return yes;
}

void find_editions()
{
	editions.clear();
	std::string root = NX_ROOT;
	root.pop_back();   // no trailing slash
	if (exists(root + "/id1/pak0.pak"))
		editions.push_back({ root, exists(root + "/QuakeEX.kpf") });
	if (exists(root + "/classic/id1/pak0.pak"))
		editions.push_back({ root + "/classic", exists(root + "/classic/QuakeEX.kpf") });
	if (S.edition >= int(editions.size())) S.edition = 0;
}

void find_games()
{
	games.clear();
	mods.clear();
	mods.push_back("");
	if (editions.empty()) return;
	const std::string &base = editions[S.edition].basedir;
	for (int i = 0; i < kNumGames; i++)
		if (i == 0 ? exists(base + "/id1/pak0.pak") : looks_like_game(base + "/" + kGames[i].dir))
			games.push_back(i);
	DIR *d = opendir(base.c_str());
	if (d)
	{
		std::vector<std::string> found;
		while (struct dirent *e = readdir(d))
		{
			if (e->d_name[0] == '.') continue;
			bool skip = false;
			for (int k = 0; kNotMods[k]; k++)
				if (!strcasecmp(e->d_name, kNotMods[k])) skip = true;
			if (skip) continue;
			std::string p = base + "/" + e->d_name;
			if (is_dir(p) && looks_like_game(p)) found.push_back(e->d_name);
		}
		closedir(d);
		std::sort(found.begin(), found.end(), [](const std::string &a, const std::string &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
		mods.insert(mods.end(), found.begin(), found.end());
	}
}

// ------------------------------------------------------------------ settings file

const char *kSettings = NX_ROOT "profiles/_launcher.txt";

void load_settings()
{
	FILE *f = fopen(kSettings, "r");
	if (!f) return;
	char line[512];
	while (fgets(line, sizeof line, f))
	{
		line[strcspn(line, "\r\n")] = 0;
		char *eq = strchr(line, '=');
		if (!eq) continue;
		*eq = 0;
		const char *k = line, *v = eq + 1;
		int n = atoi(v);
		if (!strcmp(k, "lang")) S.lang = nxi18n_from_code(v);
		else if (!strcmp(k, "fps")) S.fps = n < 0 || n >= kFpsModes ? 0 : n;
		else if (!strcmp(k, "scale")) S.scale = n < 0 || n >= kNumScales ? 0 : n;
		else if (!strcmp(k, "tv")) S.tv = n < 0 || n > 2 ? 0 : n;
		else if (!strcmp(k, "gfx")) S.gfx = n ? 1 : 0;
		else if (!strcmp(k, "gyro")) S.gyro = n ? 1 : 0;
		else if (!strcmp(k, "log")) S.log = n < 0 || n > 2 ? 1 : n;
		else if (!strcmp(k, "edition")) S.edition = n < 0 ? 0 : n;
		else if (!strcmp(k, "game")) S.game = v;
		else if (!strcmp(k, "mod")) S.mod = v;
	}
	fclose(f);
}

void save_settings()
{
	FILE *f = fopen(kSettings, "w");
	if (!f) return;
	fprintf(f, "lang=%s\nfps=%d\nscale=%d\ntv=%d\ngfx=%d\ngyro=%d\nlog=%d\nedition=%d\ngame=%s\nmod=%s\n",
		nxi18n_code(S.lang), S.fps, S.scale, S.tv, S.gfx, S.gyro, S.log, S.edition, S.game.c_str(), S.mod.c_str());
	fclose(f);
}

// ------------------------------------------------------------------ drawing

struct Art
{
	Image row, row_sel, tab_on, tab_off, check0, check1;
	std::map<std::string, Image> btn;
} art;

const Color kWhite = { 235, 228, 214, 255 }, kDim = { 160, 150, 135, 255 }, kGold = { 230, 170, 70, 255 },
			kRed = { 200, 70, 50, 255 }, kBar = { 0, 0, 0, 150 };

enum Tab { TAB_GAMES, TAB_MODS, TAB_OPTIONS, TAB_COUNT };
int tab = TAB_GAMES;
int cursor[TAB_COUNT];
int scroll[TAB_COUNT];
std::string toast;
u64 toast_until;

void background()
{
	// A dark, warm vertical gradient (no game art is shipped).
	for (int y = 0; y < Height(); y += 8)
	{
		const int t = y * 255 / Height();
		FillRect(0, y, Width(), 8, { uint8_t(34 + t / 10), uint8_t(24 + t / 16), uint8_t(18 + t / 24), 255 });
	}
	FillRect(0, 0, Width(), 150, kBar);
	FillRect(0, Height() - 96, Width(), 96, kBar);
	Text(FONT_TITLE, 64, 60, 24, "QUAKE", kGold);
	Text(FONT_BODY, 26, 330, 52, NX_APPNAME, kDim);
}

void tabs()
{
	const char *names[TAB_COUNT] = { "GAMES", "MODS", "OPTIONS" };
	int x = 900;
	Blit(art.btn["L"], x - 70, 72);
	for (int i = 0; i < TAB_COUNT; i++)
	{
		Blit(i == tab ? art.tab_on : art.tab_off, x, 70);
		const std::string s = T(names[i]);
		const int size = FitSize(FONT_GOTHIC, 30, s, 210, 18);
		Text(FONT_GOTHIC, size, x + (230 - TextWidth(FONT_GOTHIC, size, s)) / 2, 80, s, i == tab ? kWhite : kDim);
		x += 240;
	}
	Blit(art.btn["R"], x - 6, 72);
}

void footer(const std::vector<std::pair<std::string, std::string>> &hints)
{
	int x = 60;
	for (auto &h : hints)
	{
		auto it = art.btn.find(h.first);
		if (it != art.btn.end()) Blit(it->second, x, Height() - 76);
		x += 64;
		x += Text(FONT_BODY, 28, x, Height() - 66, h.second, kWhite) + 40;
	}
	if (!toast.empty() && armGetSystemTick() < toast_until)
		Text(FONT_BODY, 28, Width() - 60 - TextWidth(FONT_BODY, 28, toast), Height() - 66, toast, kGold);
}

// A list of rows; returns the first visible index after scrolling.
const int kRowsTop = 200, kRowStep = 82, kVisible = 9;

void list_row(int i, int first, bool sel, const std::string &label, const std::string &value, const std::string &note, int check)
{
	const int y = kRowsTop + (i - first) * kRowStep;
	if (sel) Blit(art.row_sel, 30, y - 40); else Blit(art.row, 70, y);
	int x = 110;
	if (check >= 0) { Blit(check ? art.check1 : art.check0, x, y + 11); x += 56; }
	Text(FONT_BODY, 32, x, y + 12, Ellipsize(FONT_BODY, 32, label, value.empty() ? 880 : 560), sel ? kWhite : kDim);
	if (!value.empty())
		Text(FONT_BODY, 30, 1060 - TextWidth(FONT_BODY, 30, value), y + 13, value, sel ? kGold : kDim);
	if (sel && !note.empty())
		Text(FONT_BODY, 26, 1180, y + 16, Ellipsize(FONT_BODY, 26, note, 700), kDim);
}

int first_visible(int t, int count)
{
	if (cursor[t] < scroll[t]) scroll[t] = cursor[t];
	if (cursor[t] >= scroll[t] + kVisible) scroll[t] = cursor[t] - kVisible + 1;
	if (scroll[t] > count - kVisible) scroll[t] = count - kVisible;
	if (scroll[t] < 0) scroll[t] = 0;
	return scroll[t];
}

void message_lines(const std::vector<std::string> &lines)
{
	int y = 230;
	for (auto &l : lines) { Text(FONT_BODY, 32, 110, y, l, kWhite); y += 52; }
}

// ------------------------------------------------------------------ options

enum Opt { OPT_EDITION, OPT_FPS, OPT_SCALE, OPT_TV, OPT_GFX, OPT_GYRO, OPT_LANG, OPT_LOG, OPT_COUNT };

std::vector<int> option_rows()
{
	std::vector<int> r;
	for (int o = 0; o < OPT_COUNT; o++)
	{
		if (o == OPT_EDITION && editions.size() < 2) continue;
#ifdef NXQ_QS
		if (o == OPT_GFX) continue;   // QuakeSpasm: its own video menu has the few settings it has
#endif
#ifndef __SWITCH2__
		if (o == OPT_TV) continue;
#endif
		r.push_back(o);
	}
	return r;
}

std::string edition_name(int i)
{
	if (i >= int(editions.size())) return "";
	const Edition &e = editions[i];
	return e.rerelease ? T("2021 re-release") : T("Classic (1996 files)");
}

void option_text(int o, std::string &label, std::string &value, std::string &note)
{
	switch (o)
	{
	case OPT_EDITION:
		label = T("Edition"); value = edition_name(S.edition);
		note = editions[S.edition].basedir; break;
	case OPT_FPS:
		label = T("Frame rate");
#ifdef __SWITCH2__
		value = S.fps == 0 ? T("60 fps") : S.fps == 1 ? T("40 fps (30 on a TV)") : T("30 fps");
#else
		value = S.fps == 0 ? T("60 fps") : T("30 fps");
#endif
		note = T("Lower rates save battery and keep busy maps smooth."); break;
	case OPT_SCALE:
		label = T("Render resolution"); value = std::to_string(kScales[S.scale]) + " %";
		note = T("Below 100 % the 3D view is drawn smaller and scaled up."); break;
	case OPT_TV:
		label = T("TV resolution");
		value = S.tv == 0 ? T("The TV's own") : S.tv == 1 ? "1440p" : "1080p";
		note = T("Takes effect at the next start."); break;
	case OPT_GFX:
		label = T("Graphics");
		value = S.gfx == 0 ? T("Fast") : T("As set in the game");
		note = S.gfx == 0 ? T("No anti-aliasing and no ambient occlusion.") : T("vkQuake's own video settings are kept."); break;
	case OPT_GYRO:
		label = T("Gyro aiming"); value = S.gyro ? T("On") : T("Off");
		note = T("Aim by moving the console or the right Joy-Con."); break;
	case OPT_LANG:
		label = T("Language"); value = S.lang == NXL_AUTO ? T("Console language") : nxi18n_name(S.lang);
#ifdef NXQ_QS
		note = T("Menus of this launcher (the game itself is in English here)."); break;
#else
		note = T("Menus of this launcher; the re-release's own texts where it has them."); break;
#endif
	case OPT_LOG:
		label = T("Logging");
		value = S.log == 0 ? T("Off") : S.log == 1 ? T("Normal") : T("Verbose");
		note = T("Logs are written to switch/quake/ on the SD card."); break;
	}
}

void change_option(int o, int dir)
{
	auto wrap = [](int v, int n) { return (v % n + n) % n; };
	switch (o)
	{
	case OPT_EDITION:
		S.edition = wrap(S.edition + dir, int(editions.size()));
		find_games();
		cursor[TAB_GAMES] = cursor[TAB_MODS] = 0;
		break;
	case OPT_FPS: S.fps = wrap(S.fps + dir, kFpsModes); break;
	case OPT_SCALE: S.scale = wrap(S.scale - dir, kNumScales); break;
	case OPT_TV: S.tv = wrap(S.tv + dir, 3); break;
	case OPT_GFX: S.gfx ^= 1; break;
	case OPT_GYRO: S.gyro ^= 1; break;
	case OPT_LANG:
		S.lang = wrap(S.lang + 1 + dir, NXL_COUNT + 1) - 1;
		nxi18n_set(S.lang);
		break;
	case OPT_LOG:
		S.log = wrap(S.log + dir, 3);
		toast = T("Takes effect at the next start.");
		toast_until = armGetSystemTick() + armNsToTicks(3000000000ull);
		break;
	}
}

// ------------------------------------------------------------------ the command line

std::vector<std::string> build_args(const Game &g)
{
	std::vector<std::string> a;
	int w = 1920, h = 1080;
#ifdef __SWITCH2__
	nxhal_window_size(&w, &h);
#else
	if (!nxhal_docked()) { w = 1280; h = 720; }
#endif
	a.push_back("-basedir"); a.push_back(editions[S.edition].basedir);
	if (g.flag[0]) a.push_back(g.flag);
	else if (strcmp(g.dir, "id1")) { a.push_back("-game"); a.push_back(g.dir); }
	if (!S.mod.empty()) { a.push_back("-game"); a.push_back(S.mod); }
	a.push_back("-width"); a.push_back(std::to_string(w));
	a.push_back("-height"); a.push_back(std::to_string(h));
	a.push_back("-fullscreen");
	// Sound at audout's own rate (48 kHz, 16-bit stereo), so SDL opens the device without a conversion: at the
	// default 44.1 kHz SDL's resampler failed with "No conversion from source format to float" and there was no sound.
	a.push_back("-mixspeed"); a.push_back("48000");
	// Frame rate: the display's rate (nxhal_set_video_mode) and vkQuake's own cap.
	const bool docked = nxhal_docked();
#ifdef __SWITCH2__
	const int fps = S.fps == 0 ? 60 : S.fps == 1 ? (docked ? 30 : 40) : 30;
#else
	const int fps = S.fps == 0 ? 60 : 30;
	(void)docked;
#endif
	a.push_back("+vid_vsync"); a.push_back("1");
	a.push_back("+host_maxfps"); a.push_back(std::to_string(fps));
#ifdef NXQ_QS
	// Render resolution: QuakeSpasm's r_scale (1, 2 or 3).
	a.push_back("+r_scale"); a.push_back(std::to_string(S.scale + 1));
	a.push_back("+gyro_enable"); a.push_back(S.gyro ? "1" : "0");
	// QuakeSpasm reads only the re-release's English texts.
#else
	// Render resolution (vkQuake's r_width / r_height; -1 = the screen's).
	const int s = kScales[S.scale];
	a.push_back("+r_width"); a.push_back(s == 100 ? "-1" : std::to_string(w * s / 100));
	a.push_back("+r_height"); a.push_back(s == 100 ? "-1" : std::to_string(h * s / 100));
	if (S.gfx == 0)
	{
		a.push_back("+vid_fsaa"); a.push_back("0");
		a.push_back("+r_ssao"); a.push_back("0");
	}
	a.push_back("+gyro_enable"); a.push_back(S.gyro ? "1" : "0");
	// The re-release's texts: English, French, German, Italian or Spanish.
	static const char *const kGameLang[NXL_COUNT] = { "english", "spanish", "french", "english", "german", "italian",
		"english", "english", "english", "english", "english" };
	a.push_back("+language"); a.push_back(kGameLang[nxi18n_lang()]);
#endif
	return a;
}

// ------------------------------------------------------------------ main loop

bool held_repeat(u32 now, u32 prev, u32 bit, int &timer)
{
	if ((now & bit) && !(prev & bit)) { timer = 18; return true; }
	if ((now & bit) && --timer <= 0) { timer = 4; return true; }
	return false;
}

void load_art()
{
	LoadImage(art.row, "row.png"); LoadImage(art.row_sel, "row_sel.png");
	LoadImage(art.tab_on, "tab_on.png"); LoadImage(art.tab_off, "tab_off.png");
	LoadImage(art.check0, "check_0.png"); LoadImage(art.check1, "check_1.png");
	for (const char *b : { "A", "B", "X", "Y", "L", "R", "plus", "minus" })
		LoadImage(art.btn[b], (std::string("btn_") + b + ".png").c_str());
}

} // namespace

extern "C" void NXQ_ApplyEarlySettings(void)
{
	load_settings();
	nxi18n_set(S.lang);
}

extern "C" int NXQ_RunLauncher(nxq_launch_t *out, const char *self)
{
	self_path = self ? self : NX_ROOT NX_NRO;
	find_editions();
	find_games();
	for (size_t i = 0; i < games.size(); i++)
		if (S.game == kGames[games[i]].dir) cursor[TAB_GAMES] = int(i);
	for (size_t i = 0; i < mods.size(); i++)
		if (S.mod == mods[i]) cursor[TAB_MODS] = int(i);
	if (cursor[TAB_MODS] == 0) S.mod.clear();

	nxhal_input_init();
	if (!Init("romfs:/launcher/"))
	{
		nxhal_log("launcher: could not start the screen; starting the game directly\n");
		if (editions.empty() || games.empty()) return 0;
	}
	else
	{
		load_art();
		u32 prev = ~0u;
		int rep_up = 0, rep_down = 0, rep_left = 0, rep_right = 0;
		bool start = false, quit = false;
		while (!start && !quit && nxhal_applet_loop())
		{
			nx_pad pad;
			nxhal_read_pad(&pad);
			u32 b = pad.buttons;
			if (pad.ly < -0.6f) b |= NXB_UP;
			if (pad.ly > 0.6f) b |= NXB_DOWN;
			if (pad.lx < -0.6f) b |= NXB_LEFT;
			if (pad.lx > 0.6f) b |= NXB_RIGHT;
			if (prev == ~0u) prev = b;   // ignore buttons held from the homebrew menu
			const u32 pressed = b & ~prev;
			const bool up = held_repeat(b, prev, NXB_UP, rep_up), down = held_repeat(b, prev, NXB_DOWN, rep_down);
			const bool left = held_repeat(b, prev, NXB_LEFT, rep_left), right = held_repeat(b, prev, NXB_RIGHT, rep_right);
			prev = b;

			if (pressed & (NXB_L | NXB_ZL)) tab = (tab + TAB_COUNT - 1) % TAB_COUNT;
			if (pressed & (NXB_R | NXB_ZR)) tab = (tab + 1) % TAB_COUNT;
			if (pressed & (NXB_B | NXB_MINUS)) quit = true;

			const std::vector<int> opts = option_rows();
			const int count = tab == TAB_GAMES ? int(games.size()) : tab == TAB_MODS ? int(mods.size()) : int(opts.size());
			if (count > 0)
			{
				if (up) cursor[tab] = (cursor[tab] + count - 1) % count;
				if (down) cursor[tab] = (cursor[tab] + 1) % count;
				if (cursor[tab] >= count) cursor[tab] = count - 1;
			}
			if (tab == TAB_GAMES && count > 0 && (pressed & (NXB_A | NXB_PLUS))) start = true;
			if (tab == TAB_MODS && count > 0)
			{
				if (pressed & (NXB_A | NXB_Y)) S.mod = mods[cursor[tab]];
				if (pressed & NXB_PLUS) start = true;
			}
			if (tab == TAB_OPTIONS && count > 0)
			{
				if (left) change_option(opts[cursor[tab]], -1);
				if (right || (pressed & NXB_A)) change_option(opts[cursor[tab]], +1);
				if (pressed & NXB_PLUS) start = true;
			}
			if (start && games.empty()) start = false;

			BeginFrame();
			background();
			tabs();
			if (editions.empty())
			{
				message_lines({ T("No Quake data was found."),
					F("Copy the contents of Quake's \"rerelease\" folder (Steam or GOG) into {0}", { NX_ROOT }),
					T("or the classic id1 folder (pak0.pak and pak1.pak) into the same place."),
					T("README-SD.txt, next to this program, explains it step by step.") });
			}
			else if (tab == TAB_GAMES)
			{
				const int first = first_visible(tab, count);
				for (int i = first; i < count && i < first + kVisible; i++)
				{
					const Game &g = kGames[games[i]];
					list_row(i, first, i == cursor[tab], g.title, "", T(g.blurb), -1);
				}
				std::string info = edition_name(S.edition);
				if (!S.mod.empty()) info += "   " + F("Mod: {0}", { S.mod });
				Text(FONT_BODY, 28, 110, 940, info, kDim);
			}
			else if (tab == TAB_MODS)
			{
				const int first = first_visible(tab, count);
				for (int i = first; i < count && i < first + kVisible; i++)
				{
					const std::string name = mods[i].empty() ? T("No mod") : mods[i];
					list_row(i, first, i == cursor[tab], name, "", mods[i].empty() ? "" : T("A mod runs on top of the chosen game."),
						S.mod == mods[i] ? 1 : 0);
				}
				if (count == 1)
					Text(FONT_BODY, 28, 110, 940, F("Mods go in their own folder inside {0}", { NX_ROOT }), kDim);
			}
			else
			{
				const int first = first_visible(tab, count);
				for (int i = first; i < count && i < first + kVisible; i++)
				{
					std::string label, value, note;
					option_text(opts[i], label, value, note);
					list_row(i, first, i == cursor[tab], label, "< " + value + " >", note, -1);
				}
			}
			std::vector<std::pair<std::string, std::string>> hints;
			if (tab == TAB_GAMES) hints.push_back({ "A", T("Play") });
			else if (tab == TAB_MODS) hints.push_back({ "A", T("Choose") });
			else hints.push_back({ "A", T("Change") });
			if (tab != TAB_GAMES) hints.push_back({ "plus", T("Play") });
			hints.push_back({ "B", T("Exit") });
			footer(hints);
			EndFrame();
		}
		save_settings();
		Shutdown();
		if (!start) return 0;
	}
	if (editions.empty() || games.empty()) return 0;

	const Game &g = kGames[games[cursor[TAB_GAMES] < int(games.size()) ? cursor[TAB_GAMES] : 0]];
	S.game = g.dir;
	save_settings();
	std::vector<std::string> args = build_args(g);

	snprintf(out->basedir, sizeof out->basedir, "%s", editions[S.edition].basedir.c_str());
	out->tv_res = S.tv;
#ifdef __SWITCH2__
	out->fps_mode = S.fps == 0 ? 0 : S.fps == 1 ? 2 : 3;
#else
	out->fps_mode = S.fps == 0 ? 0 : 2;   // nx_hal: swap interval 2 = 30 fps
#endif
	out->argc = 0;
	out->argv[out->argc++] = strdup(self_path.c_str());
	for (auto &s : args)
		if (out->argc < NXQ_MAX_ARGS - 1) out->argv[out->argc++] = strdup(s.c_str());
	out->argv[out->argc] = nullptr;
	std::string line;
	for (int i = 0; i < out->argc; i++) line += std::string(i ? " " : "") + out->argv[i];
	nxhal_log("Launcher: %s\n", line.c_str());
	return 1;
}
