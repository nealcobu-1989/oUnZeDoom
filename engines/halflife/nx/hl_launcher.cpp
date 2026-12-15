// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// hl_launcher.cpp - the Half-Life launcher for Switch 2, drawn with nx_ui (oUnZeDoom's launcher renderer) before the
// engine starts. Two tabs:
//   GAMES    every game folder on the SD card (sdmc:/switch/halflife/<folder> with liblist.gam or gameinfo.txt):
//            Half-Life (valve), Opposing Force (gearbox), Blue Shift (bshift) and mods. A starts the selected one.
//   OPTIONS  renderer, frame limit, gyro aiming, game text language, launcher language, logging.
// Settings live in profiles/_launcher.txt; log= is read by nx_hal.c at the next start.
#include <switch.h>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "nx_hal.h"
#include "nx_i18n.h"
#include "nx_ui.h"
#include "hl_launcher.h"

using std::string;
using std::vector;
using namespace nxui;
using nxi18n::T;
using nxi18n::F;

namespace {

const string ROOT = NX_ROOT;
const string ASSETS = "romfs:/launcher/";
const char *SETTINGS = NX_ROOT "profiles/_launcher.txt";
const char *PLAYTIME = NX_ROOT "profiles/_playtime.txt";

// The engine's names for the three renderers built into the program (-ref ...).
const char *const RENDERERS[3] = { "gl", "gles3compat", "soft" };

struct Settings
{
	int renderer = 0;     // 0 OpenGL (ref_gl through Zink), 1 OpenGL ES 3 (ref_gles3compat), 2 software (ref_soft)
	int fps = 0;          // 0 = 60, 1 = 30
	int gyro = 1;
	int gametext = 0;     // 0 = the launcher's language when the game has it, 1 = English
	int lang = NXL_AUTO;
	int log = 1;
	string last = "valve";
} g_set;

struct Game
{
	string dir, title, code;
	bool ready = false;
};
vector<Game> g_games;
string g_session_game;
time_t g_session_start;

const Color C_BG = { 14, 14, 16, 255 }, C_BAR = { 30, 28, 26, 255 }, C_SEL = { 60, 40, 12, 255 };
const Color C_ORANGE = { 255, 156, 0, 255 }, C_TEXT = { 232, 228, 220, 255 }, C_DIM = { 150, 144, 136, 255 };
const Color C_OK = { 140, 210, 120, 255 }, C_WARN = { 240, 120, 80, 255 };

bool is_dir(const string &p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
bool exists(const string &p) { struct stat st; return stat(p.c_str(), &st) == 0; }

// The value of a key in liblist.gam / gameinfo.txt: key "value"
string read_key(const string &file, const char *key)
{
	FILE *f = fopen(file.c_str(), "r");
	if (!f) return "";
	char line[512];
	string out;
	size_t kl = strlen(key);
	while (fgets(line, sizeof line, f))
	{
		char *p = line;
		while (*p == ' ' || *p == '\t') p++;
		if (strncasecmp(p, key, kl) || (p[kl] != ' ' && p[kl] != '\t')) continue;
		char *q = strchr(p + kl, '"');
		if (!q) continue;
		char *e = strchr(q + 1, '"');
		if (!e) continue;
		out.assign(q + 1, e);
		break;
	}
	fclose(f);
	return out;
}

bool contains_nocase(const string &s, const char *what)
{
	string a = s, b = what;
	for (char &c : a) c = (char)tolower((unsigned char)c);
	for (char &c : b) c = (char)tolower((unsigned char)c);
	return a.find(b) != string::npos;
}

const char *code_name(const string &dir, const string &dll)
{
	if (!strcasecmp(dir.c_str(), "valve")) return "Half-Life";
	if (!strcasecmp(dir.c_str(), "gearbox") || contains_nocase(dll, "opfor")) return "Opposing Force";
	if (!strcasecmp(dir.c_str(), "bshift") || contains_nocase(dll, "bshift")) return "Blue Shift";
	return nullptr;
}

bool skip_dir(const string &n)
{
	static const char *names[] = { "logs", "profiles", "cache", "screenshots", "licenses", "save", nullptr };
	for (int i = 0; names[i]; i++) if (!strcasecmp(n.c_str(), names[i])) return true;
	// The engine's extra folders for a game: valve_hd, valve_addon, valve_downloads, valve_<language>...
	return n.find('_') != string::npos && exists(ROOT + n.substr(0, n.find('_')));
}

void scan_games()
{
	g_games.clear();
	const bool have_valve = exists(ROOT + "valve/liblist.gam") || exists(ROOT + "valve/gameinfo.txt");
	if (DIR *d = opendir(ROOT.c_str()))
	{
		while (dirent *e = readdir(d))
		{
			string n = e->d_name;
			if (n[0] == '.' || !is_dir(ROOT + n) || skip_dir(n)) continue;
			string lib = ROOT + n + "/liblist.gam", gi = ROOT + n + "/gameinfo.txt";
			if (!exists(lib) && !exists(gi)) continue;
			Game g;
			g.dir = n;
			g.title = read_key(gi, "title");
			if (g.title.empty()) g.title = read_key(lib, "game");
			if (g.title.empty()) g.title = n;
			string dll = read_key(lib, "gamedll_linux");
			if (dll.empty()) dll = read_key(lib, "gamedll");
			if (dll.empty()) dll = read_key(gi, "gamedll_linux");
			const char *c = code_name(n, dll);
			g.code = c ? c : T("Half-Life (this mod may need its own code)");
			g.ready = have_valve;
			g_games.push_back(g);
		}
		closedir(d);
	}
	auto rank = [](const string &d) { return d == "valve" ? 0 : d == "gearbox" ? 1 : d == "bshift" ? 2 : 3; };
	std::sort(g_games.begin(), g_games.end(), [&](const Game &a, const Game &b) {
		int ra = rank(a.dir), rb = rank(b.dir);
		return ra != rb ? ra < rb : strcasecmp(a.title.c_str(), b.title.c_str()) < 0;
	});
	nxhal_log("launcher: %d game folder(s)\n", (int)g_games.size());
}

void save_settings()
{
	FILE *f = fopen(SETTINGS, "w");
	if (!f) return;
	fprintf(f, "renderer=%s\nfps=%d\ngyro=%d\ngametext=%d\nlang=%s\nlog=%d\nlast=%s\n", RENDERERS[g_set.renderer],
		g_set.fps ? 30 : 60, g_set.gyro, g_set.gametext, nxi18n_code(g_set.lang), g_set.log, g_set.last.c_str());
	fclose(f);
}

// Steam's names of the languages Half-Life is translated into (its valve_<name> folders).
const char *steam_language(int lang)
{
	static const char *names[NXL_COUNT] = { nullptr, "spanish", "french", "brazilian", "german", "italian", "russian",
		"japanese", "schinese", "koreana", "dutch" };
	return lang >= 0 && lang < NXL_COUNT ? names[lang] : nullptr;
}

struct Input
{
	uint32_t last = 0;
	uint64_t repeatAt = 0;
	uint32_t poll()
	{
		nx_pad p;
		nxhal_read_pad(&p);
		uint32_t b = p.buttons;
		if (p.ly < -0.6f) b |= NXB_UP;
		if (p.ly > 0.6f) b |= NXB_DOWN;
		if (p.lx < -0.6f) b |= NXB_LEFT;
		if (p.lx > 0.6f) b |= NXB_RIGHT;
		uint32_t down = b & ~last;
		uint64_t now = armTicksToNs(armGetSystemTick());
		const uint32_t rep = NXB_UP | NXB_DOWN | NXB_LEFT | NXB_RIGHT;
		if (down & rep) repeatAt = now + 400000000ull;
		else if ((b & rep) && now >= repeatAt) { down |= b & rep; repeatAt = now + 90000000ull; }
		last = b;
		return down;
	}
} input;

struct Icons { Image a, b, l, r, plus; } icons;

void cjk_for_language()
{
	int l = nxi18n_lang();
	SetCjkStyle(l == NXL_JA ? CJK_JA : l == NXL_ZH ? CJK_ZH : l == NXL_KO ? CJK_KO : CJK_NONE);
}

int hint(const Image &img, const string &label, int x, int y)
{
	if (img.ok()) { Blit(img, x, y - img.h / 2 - 4); x += img.w + 10; }
	x += Text(FONT_BODY, 28, x, y + 10, label, C_TEXT);
	return x + 40;
}

void draw_frame(int tab)
{
	FillRect(0, 0, Width(), Height(), C_BG);
	FillRect(0, 0, Width(), 150, C_BAR);
	Text(FONT_TITLE, 64, 110, 100, "HALF-LIFE", C_ORANGE);
	const string sub = "Xash3D FWGS  ·  " NX_SYSTEM_NAME;
	Text(FONT_BODY, 26, Width() - 110 - TextWidth(FONT_BODY, 26, sub), 92, sub, C_DIM);
	const string tabs[2] = { T("Games"), T("Options") };
	int x = 110;
	for (int i = 0; i < 2; i++)
	{
		int w = TextWidth(FONT_BODY, 34, tabs[i]);
		if (i == tab) FillRect(x - 16, 176, w + 32, 54, C_SEL);
		Text(FONT_BODY, 34, x, 216, tabs[i], i == tab ? C_ORANGE : C_DIM);
		x += w + 70;
	}
	Line(110, 240, Width() - 110, 240, 2, C_BAR);
	FillRect(0, Height() - 90, Width(), 90, C_BAR);
	int hx = 110, hy = Height() - 45;
	if (tab == 0 && !g_games.empty()) hx = hint(icons.a, T("Start"), hx, hy);
	if (tab == 1) hx = hint(icons.a, T("Change"), hx, hy);
	hx = hint(icons.l, "", hx, hy) - 30;
	hx = hint(icons.r, T("Tabs"), hx, hy);
	hint(icons.plus, T("Quit"), hx, hy);
}

int g_sel = 0, g_opt = 0;

bool screen_games(uint32_t k, vector<string> &args)
{
	if (g_games.empty())
	{
		Text(FONT_BODY, 44, 110, 330, T("No games found"), C_ORANGE);
		Text(FONT_BODY, FitSize(FONT_BODY, 32, F("Copy the valve folder of your Half-Life installation to {0}", { ROOT }), 1700, 20),
			110, 410, F("Copy the valve folder of your Half-Life installation to {0}", { ROOT }), C_TEXT);
		Text(FONT_BODY, FitSize(FONT_BODY, 30, T("Opposing Force (gearbox) and Blue Shift (bshift) go next to it, if you have them."), 1700, 18),
			110, 470, T("Opposing Force (gearbox) and Blue Shift (bshift) go next to it, if you have them."), C_DIM);
		return false;
	}
	int n = (int)g_games.size();
	if (k & NXB_UP) g_sel = (g_sel + n - 1) % n;
	if (k & NXB_DOWN) g_sel = (g_sel + 1) % n;
	const int rowh = 120, top = 270, visible = 5;
	int first = std::max(0, std::min(g_sel - visible / 2, n - visible));
	for (int i = first; i < n && i < first + visible; i++)
	{
		const Game &g = g_games[i];
		int y = top + (i - first) * rowh;
		if (i == g_sel) FillRect(90, y, Width() - 180, rowh - 12, C_SEL);
		Text(FONT_BODY, 40, 120, y + 50, Ellipsize(FONT_BODY, 40, g.title, 1100), i == g_sel ? C_ORANGE : C_TEXT);
		Text(FONT_MONO, 24, 120, y + 90, g.dir + "/", C_DIM);
		Text(FONT_BODY, 24, 360, y + 90, Ellipsize(FONT_BODY, 24, F("Game code: {0}", { g.code }), 900), C_DIM);
		const string st = g.ready ? T("Ready") : T("Needs the Half-Life folder (valve) next to it");
		Text(FONT_BODY, 26, Width() - 130 - TextWidth(FONT_BODY, 26, st), y + 50, st, g.ready ? C_OK : C_WARN);
	}
	if ((k & NXB_A) && g_games[g_sel].ready)
	{
		g_set.last = g_games[g_sel].dir;
		save_settings();
		args.push_back("-game");
		args.push_back(g_games[g_sel].dir);
		return true;
	}
	return false;
}

void screen_options(uint32_t k)
{
	const int rows = 6;
	if (k & NXB_UP) g_opt = (g_opt + rows - 1) % rows;
	if (k & NXB_DOWN) g_opt = (g_opt + 1) % rows;
	int step = (k & (NXB_RIGHT | NXB_A)) ? 1 : (k & NXB_LEFT) ? -1 : 0;
	if (step)
	{
		switch (g_opt)
		{
		case 0: g_set.renderer = (g_set.renderer + step + 3) % 3; break;
		case 1: g_set.fps ^= 1; break;
		case 2: g_set.gyro ^= 1; break;
		case 3: g_set.gametext ^= 1; break;
		case 4: g_set.lang = (g_set.lang + 1 + step + NXL_COUNT + 1) % (NXL_COUNT + 1) - 1; nxi18n_set(g_set.lang); cjk_for_language(); break;
		case 5: g_set.log = (g_set.log + step + 3) % 3; break;
		}
		save_settings();
	}
	const string keys[rows] = { T("Renderer"), T("Frame limit"), T("Gyro aiming"), T("Game text"), T("Launcher language"), T("Logging") };
	const string logs[3] = { T("Off"), T("Normal"), T("Verbose") };
	const string vals[rows] = {
		g_set.renderer == 2 ? T("Software") : g_set.renderer == 1 ? string("OpenGL ES 3 (gl2_shim)") : T("OpenGL (Zink)"),
		F("{0} fps", { g_set.fps ? "30" : "60" }),
		g_set.gyro ? T("On") : T("Off"),
		g_set.gametext ? T("English") : T("Same as the launcher, when the game has it"),
		g_set.lang == NXL_AUTO ? T("Same as the console") : string(nxi18n_name(g_set.lang)),
		logs[g_set.log],
	};
	for (int i = 0; i < rows; i++)
	{
		int y = 280 + i * 90;
		if (i == g_opt) FillRect(90, y, Width() - 180, 78, C_SEL);
		Text(FONT_BODY, FitSize(FONT_BODY, 34, keys[i], 640, 22), 120, y + 52, keys[i], i == g_opt ? C_ORANGE : C_TEXT);
		Text(FONT_BODY, FitSize(FONT_BODY, 32, "< " + vals[i] + " >", 1000, 20), 800, y + 52, "< " + vals[i] + " >", C_TEXT);
	}
	const string note = g_opt == 0 ? T("Software rendering is slower; use it if OpenGL shows problems.")
		: T("Changes apply the next time a game starts.");
	Text(FONT_BODY, FitSize(FONT_BODY, 28, note, 1700, 18), 110, 860, note, C_DIM);
}

} // namespace

void HL_LoadSettings()
{
	if (FILE *f = fopen(SETTINGS, "r"))
	{
		char line[256];
		while (fgets(line, sizeof line, f))
		{
			char *v = strchr(line, '=');
			if (!v) continue;
			*v++ = 0;
			v[strcspn(v, "\r\n")] = 0;
			if (!strcmp(line, "renderer")) g_set.renderer = !strcmp(v, "soft") ? 2 : !strcmp(v, "gles3compat") ? 1 : 0;
			else if (!strcmp(line, "fps")) g_set.fps = atoi(v) == 30;
			else if (!strcmp(line, "gyro")) g_set.gyro = atoi(v) != 0;
			else if (!strcmp(line, "gametext")) g_set.gametext = atoi(v) != 0;
			else if (!strcmp(line, "lang")) g_set.lang = nxi18n_from_code(v);
			else if (!strcmp(line, "log")) g_set.log = std::max(0, std::min(2, atoi(v)));
			else if (!strcmp(line, "last")) g_set.last = v;
		}
		fclose(f);
	}
	nxi18n_set(g_set.lang);
}

bool HL_RunLauncher(vector<string> &args)
{
	scan_games();
	for (size_t i = 0; i < g_games.size(); i++) if (g_games[i].dir == g_set.last) g_sel = (int)i;
	if (!Init(ASSETS.c_str()))
	{
		// No graphics: start the last game played, or the first one that is ready.
		nxhal_log("launcher: graphics failed, starting %s\n", g_set.last.c_str());
		Shutdown();
		for (const Game &g : g_games)
			if (g.ready && (g.dir == g_set.last || !exists(ROOT + g_set.last)))
			{
				args.push_back("-game");
				args.push_back(g.dir);
				return true;
			}
		return false;
	}
	LoadImage(icons.a, "btn_A.png"); LoadImage(icons.b, "btn_B.png"); LoadImage(icons.l, "btn_L.png");
	LoadImage(icons.r, "btn_R.png"); LoadImage(icons.plus, "btn_plus.png");
	cjk_for_language();
	int tab = 0;
	bool go = false;
	while (nxhal_applet_loop())
	{
		uint32_t k = input.poll();
		if (k & (NXB_L | NXB_R)) { tab ^= 1; k &= ~(NXB_L | NXB_R); }
		if (k & NXB_PLUS) break;
		BeginFrame();
		draw_frame(tab);
		if (tab == 0) go = screen_games(k, args);
		else screen_options(k);
		if (go)
		{
			const string s = F("Starting {0}...", { g_games[g_sel].title });
			FillRect(0, Height() - 90, Width(), 90, C_BAR);
			Text(FONT_BODY, 30, 110, Height() - 35, s, C_ORANGE);
		}
		EndFrame();
		if (go) break;
	}
	Shutdown();
	icons = Icons{};
	return go;
}

void HL_ApplySettings(vector<string> &args)
{
	string game = "valve";
	for (size_t i = 0; i + 1 < args.size(); i++) if (args[i] == "-game") game = args[i + 1];
	bool has = [&](const char *a) { for (auto &s : args) if (s == a) return true; return false; }("-ref");
	if (!has) { args.push_back("-ref"); args.push_back(RENDERERS[g_set.renderer]); }
	args.push_back("+fps_max"); args.push_back(g_set.fps ? "30" : "60");
	args.push_back("+joy_gyro_enable"); args.push_back(g_set.gyro ? "1" : "0");
	// The game's own text in the launcher's language, when the game folder has that translation (valve_spanish...).
	const char *lang = g_set.gametext ? nullptr : steam_language(nxi18n_lang());
	if (lang && is_dir(ROOT + game + "_" + lang)) { args.push_back("-language"); args.push_back(lang); }
	g_session_game = game;
}

void HL_SessionStart()
{
	g_session_start = time(nullptr);
}

void HL_SessionEnd()
{
	if (!g_session_start || g_session_game.empty()) return;
	long secs = (long)(time(nullptr) - g_session_start);
	std::map<string, long> t;
	if (FILE *f = fopen(PLAYTIME, "r"))
	{
		char name[128]; long s;
		while (fscanf(f, "%127s %ld", name, &s) == 2) t[name] = s;
		fclose(f);
	}
	t[g_session_game] += secs > 0 ? secs : 0;
	if (FILE *f = fopen(PLAYTIME, "w"))
	{
		for (auto &e : t) fprintf(f, "%s %ld\n", e.first.c_str(), e.second);
		fclose(f);
	}
	nxhal_log("Session: %s for %ld s\n", g_session_game.c_str(), secs);
}
