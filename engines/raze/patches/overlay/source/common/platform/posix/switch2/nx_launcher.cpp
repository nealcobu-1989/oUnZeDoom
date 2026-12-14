// Copyright 2026 UZDoom for Switch 2 contributors (oUnZeDoom); adapted for oUnZe Raze
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_launcher.cpp - the Raze launcher for Switch 2 / Switch: oUnZeDoom's launcher (same look, tabs, profiles and
// options) with a library made of Build games instead of IWADs.
//
// The library on the SD card has two kinds of things:
//   games/   one folder per game install: Blood, Duke Nukem 3D, Shadow Warrior, Redneck Rampage, Exhumed, NAM...
//            The launcher identifies what is inside each folder from Raze's own table (grpinfo.txt, by size and
//            CRC), so a folder can hold a game and its add-ons (Blood + Cryptic Passage, Duke + Duke it out in D.C.)
//   mods/    add-ons loaded on top: .zip/.pk3/.grp files or folders (hi-res packs, voxels...), user maps (.map),
//            and episode folders with their own .INI (Blood fan episodes such as Marrow or Death Wish).
// PLAY picks a game, then the add-ons. Every combination that is played is kept in RECENT with its own saves and play
// time; X turns it into a named favorite. Drawn with nx_ui into a framebuffer before the engine starts.
#include <switch.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "nx_hal.h"
#include "nx_i18n.h"
#include "nx_ui.h"
#include "nx_launcher.h"
#include "nx_grpinfo.h"

using std::string;
using std::vector;
using namespace nxui;
using nxi18n::T;
using nxi18n::F;
using nxi18n::N;

namespace {

const string ROOT = NX_ROOT;
const string ASSETS = "romfs:/launcher/";

// ----------------------------------------------------------------- data

struct LaunchOptions
{
	string map;               // -map (a map of the game, or empty)
	string extra;             // free text, passed as is
};

// One game in games/: a base game or an add-on found in one folder.
struct Game
{
	nxgrp::Entry e;
	string folderName;        // the folder's name inside games/
	string key;               // "folder|gameid": what profiles store
};

enum ModKind { M_FILES, M_EPISODE, M_MAP };
struct Mod
{
	string name;              // file or folder name in mods/
	string path;              // full path
	bool folder = false;
	ModKind kind = M_FILES;
	string ini;               // M_EPISODE: the .INI that starts it
	bool on = false;          // ticked in PLAY
};

// A combination that was played (RECENT) or saved with a name (favorite).
struct Combo
{
	string name;              // also the name of its save folder
	string game;              // Game::key
	vector<string> mods;      // in load order
	LaunchOptions opt;
	bool favorite = false;
};

struct Stats { long seconds = 0; long last = 0; };
// source: 0 = the launcher applies frame rate, TV resolution and gyro at every start; 1 = the game's own menu keeps them.
struct Global { int fps = 0, tvres = 0, gyro = 1, log = 1, source = 0, lang = NXL_AUTO; };

vector<Game> g_games;
vector<Mod> g_mods;
vector<Combo> g_combos;
std::map<string, Stats> g_stats;
Global g_global;
string g_lastGame;                    // game used last time

bool ends_with(const string &s, const char *ext)
{
	size_t n = strlen(ext);
	return s.size() >= n && strcasecmp(s.c_str() + s.size() - n, ext) == 0;
}
bool loadable(const string &n)
{
	static const char *exts[] = { ".zip", ".pk3", ".pk7", ".7z", ".grp", ".rff", ".ssi", ".map", ".def", ".dat", ".art" };
	for (const char *e : exts) if (ends_with(n, e)) return true;
	return false;
}
bool is_dir(const string &p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
bool exists(const string &p) { struct stat st; return stat(p.c_str(), &st) == 0; }
string trim(string s)
{
	while (!s.empty() && strchr("\r\n \t", s.back())) s.pop_back();
	size_t i = 0; while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
	return s.substr(i);
}
vector<string> list_dir(const string &dir)
{
	vector<string> out;
	if (DIR *d = opendir(dir.c_str()))
	{
		while (dirent *e = readdir(d)) if (e->d_name[0] != '.') out.push_back(e->d_name);
		closedir(d);
	}
	std::sort(out.begin(), out.end(), [](const string &a, const string &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
	return out;
}
string safe_name(const string &s)
{
	string o;
	for (char c : s) o += strchr("/\\:*?\"<>|", c) ? '_' : c;
	return o.empty() ? "profile" : o;
}
string strip_ext(string n) { size_t d = n.rfind('.'); return (d != string::npos && d > 0) ? n.substr(0, d) : n; }
string base_name(const string &p) { size_t s = p.rfind('/'); return s == string::npos ? p : p.substr(s + 1); }

void write_opt(FILE *f, const LaunchOptions &o)
{
	if (!o.map.empty()) fprintf(f, "map=%s\n", o.map.c_str());
	if (!o.extra.empty()) fprintf(f, "args=%s\n", o.extra.c_str());
}

void load_kv(const string &file, std::map<string, string> &kv, vector<string> *mods = nullptr)
{
	FILE *f = fopen(file.c_str(), "r");
	if (!f) return;
	char line[1024];
	while (fgets(line, sizeof line, f))
	{
		string l = trim(line);
		if (l.empty() || l[0] == '#') continue;
		size_t eq = l.find('=');
		if (eq == string::npos) continue;
		string k = trim(l.substr(0, eq)), v = trim(l.substr(eq + 1));
		if (k == "mod" && mods) mods->push_back(v); else kv[k] = v;
	}
	fclose(f);
}

void apply_cjk_style()
{
	int l = nxi18n_lang();
	SetCjkStyle(l == NXL_JA ? CJK_JA : l == NXL_ZH ? CJK_ZH : l == NXL_KO ? CJK_KO : CJK_NONE);
}

void load_global()
{
	std::map<string, string> kv;
	load_kv(ROOT + "profiles/_launcher.txt", kv);
	if (kv.count("fps")) g_global.fps = atoi(kv["fps"].c_str());
	if (kv.count("tvres")) g_global.tvres = atoi(kv["tvres"].c_str());
	if (kv.count("gyro")) g_global.gyro = atoi(kv["gyro"].c_str());
	g_global.source = kv.count("settings") && kv["settings"] == "game" ? 1 : 0;
	g_global.log = nxhal_log_level();
	g_global.lang = nxi18n_from_code(kv.count("lang") ? kv["lang"].c_str() : "auto");
	nxi18n_set(g_global.lang);
	apply_cjk_style();
	g_lastGame = kv["game"];
}
void save_global()
{
	if (FILE *f = fopen((ROOT + "profiles/_launcher.txt").c_str(), "w"))
	{
		fprintf(f, "# " NX_APP_TITLE " launcher settings\n# log: 0 off, 1 normal, 2 verbose\n"
			"# settings: launcher (fps, tvres and gyro below apply at every start) or game (the game's menu keeps them)\n"
			"# lang: auto (the console's language), en, es, fr, pt, de, it, ru, ja, zh, ko or nl\n"
			"settings=%s\nfps=%d\ntvres=%d\ngyro=%d\nlog=%d\nlang=%s\n",
			g_global.source ? "game" : "launcher", g_global.fps, g_global.tvres, g_global.gyro, g_global.log,
			nxi18n_code(g_global.lang));
		if (!g_lastGame.empty()) fprintf(f, "game=%s\n", g_lastGame.c_str());
		fclose(f);
	}
}

void load_stats()
{
	g_stats.clear();
	FILE *f = fopen((ROOT + "profiles/_stats.txt").c_str(), "r");
	if (!f) return;
	char line[512];
	while (fgets(line, sizeof line, f))
	{
		string l = trim(line);
		size_t a = l.rfind('|');
		if (a == string::npos) continue;
		size_t b = l.rfind('|', a - 1);
		if (b == string::npos) continue;
		g_stats[l.substr(0, b)] = { atol(l.substr(b + 1, a - b - 1).c_str()), atol(l.substr(a + 1).c_str()) };
	}
	fclose(f);
}
void save_stats()
{
	if (FILE *f = fopen((ROOT + "profiles/_stats.txt").c_str(), "w"))
	{
		for (auto &s : g_stats) fprintf(f, "%s|%ld|%ld\n", s.first.c_str(), s.second.seconds, s.second.last);
		fclose(f);
	}
}

// ----------------------------------------------------------------- library

Game *find_game(const string &key)
{
	for (auto &g : g_games) if (strcasecmp(g.key.c_str(), key.c_str()) == 0) return &g;
	return nullptr;
}
Mod *find_mod(const string &n)
{
	for (auto &m : g_mods) if (strcasecmp(m.name.c_str(), n.c_str()) == 0) return &m;
	return nullptr;
}

// Every folder in games/ is scanned once per start; CRCs are cached in profiles/_scan.txt.
void scan_library()
{
	static bool tableLoaded = false;
	if (!tableLoaded)
	{
		int n = nxgrp::LoadTable(ASSETS + "grpinfo.txt");
		nxhal_log("launcher: %d known games and add-ons\n", n);
		tableLoaded = true;
	}
	nxgrp::LoadCache(ROOT + "profiles/_scan.txt");
	g_games.clear(); g_mods.clear();
	for (auto &n : list_dir(ROOT + "games"))
	{
		string path = ROOT + "games/" + n;
		if (!is_dir(path)) continue;
		for (auto &e : nxgrp::ScanFolder(path))
		{
			Game g;
			g.e = e;
			g.folderName = n;
			g.key = n + "|" + (e.guessed ? string("*") : !e.episodeIni.empty() ? e.name : e.gameid.empty() ? e.name : e.gameid);
			g_games.push_back(g);
			nxhal_log("launcher: games/%s: %s%s\n", n.c_str(), e.name.c_str(), e.guessed ? " (left to Raze)" : "");
		}
	}
	nxgrp::SaveCache(ROOT + "profiles/_scan.txt");
	std::stable_sort(g_games.begin(), g_games.end(), [](const Game &a, const Game &b) {
		if (a.e.family != b.e.family) return a.e.family < b.e.family;
		if (a.e.addon != b.e.addon) return !a.e.addon;
		return strcasecmp(a.e.name.c_str(), b.e.name.c_str()) < 0;
	});
	for (auto &n : list_dir(ROOT + "mods"))
	{
		Mod m;
		m.name = n; m.path = ROOT + "mods/" + n;
		m.folder = is_dir(m.path);
		if (!m.folder && !loadable(n)) continue;
		if (!m.folder && ends_with(n, ".map")) m.kind = M_MAP;
		if (m.folder)
			for (auto &f : list_dir(m.path))
				if (ends_with(f, ".ini")) { m.kind = M_EPISODE; m.ini = f; break; }
		g_mods.push_back(m);
	}
}

// ----------------------------------------------------------------- names

string game_title(const Game &g) { return g.e.name; }
Color family_color(nxgrp::Family f, int dim = 0)
{
	uint8_t r, gr, b;
	nxgrp::FamilyColor(f, r, gr, b);
	if (dim) { r = uint8_t(r * 0.6f); gr = uint8_t(gr * 0.6f); b = uint8_t(b * 0.6f); }
	return Color{ r, gr, b, 255 };
}
nxgrp::Family family_of(const string &key) { Game *g = find_game(key); return g ? g->e.family : nxgrp::F_UNKNOWN; }

// An episode (.INI) is for Blood; a warning when it is ticked for another game.
string mismatch_text(const vector<string> &mods, const string &game)
{
	if (family_of(game) == nxgrp::F_BLOOD) return "";
	for (auto &n : mods)
		if (Mod *m = find_mod(n); m && m->kind == M_EPISODE)
			return F("{0} is made for {1}, not for {2}", { m->name, "Blood", nxgrp::FamilyName(family_of(game)) });
	return "";
}

// ----------------------------------------------------------------- combinations

bool same_combo(const Combo &a, const Combo &b)
{
	if (strcasecmp(a.game.c_str(), b.game.c_str()) || a.mods.size() != b.mods.size()) return false;
	for (size_t i = 0; i < a.mods.size(); i++) if (strcasecmp(a.mods[i].c_str(), b.mods[i].c_str())) return false;
	return true;
}

long last_played(const Combo &c) { auto it = g_stats.find(c.name); return it == g_stats.end() ? 0 : it->second.last; }
long play_time(const Combo &c) { auto it = g_stats.find(c.name); return it == g_stats.end() ? 0 : it->second.seconds; }

void save_combo(const Combo &c)
{
	FILE *f = fopen((ROOT + "profiles/" + safe_name(c.name) + ".txt").c_str(), "w");
	if (!f) return;
	fprintf(f, "# " NX_APP_TITLE ": one combination, its saves are in saves/%s/\n", safe_name(c.name).c_str());
	fprintf(f, "game=%s\n", c.game.c_str());
	for (auto &m : c.mods) fprintf(f, "mod=%s\n", m.c_str());
	fprintf(f, "favorite=%d\n", c.favorite ? 1 : 0);
	write_opt(f, c.opt);
	fclose(f);
}

void load_combos()
{
	g_combos.clear();
	for (auto &n : list_dir(ROOT + "profiles"))
	{
		if (!ends_with(n, ".txt") || n[0] == '_') continue;
		Combo c;
		c.name = n.substr(0, n.size() - 4);
		std::map<string, string> kv;
		load_kv(ROOT + "profiles/" + n, kv, &c.mods);
		c.game = kv["game"];
		c.favorite = kv["favorite"] == "1";
		c.opt.map = kv["map"];
		c.opt.extra = kv["args"];
		if (!c.game.empty()) g_combos.push_back(c);
	}
	load_stats();
	std::stable_sort(g_combos.begin(), g_combos.end(), [](const Combo &a, const Combo &b) {
		if (a.favorite != b.favorite) return a.favorite;
		return last_played(a) > last_played(b);
	});
	int recent = 0;
	g_combos.erase(std::remove_if(g_combos.begin(), g_combos.end(), [&](const Combo &c) {
		return !c.favorite && ++recent > 30;
	}), g_combos.end());
}

string combo_title(const Combo &c)
{
	Game *g = find_game(c.game);
	if (g) return game_title(*g);
	size_t bar = c.game.find('|');
	return bar == string::npos ? c.game : c.game.substr(0, bar);
}

string auto_name(const Combo &c)
{
	string n = combo_title(c);
	// "BLOOD: Cryptic Passage" -> "Blood - Cryptic Passage"; colons are not allowed in folder names.
	for (auto &m : c.mods) n += " + " + strip_ext(m);
	if (n.size() > 70) n = n.substr(0, 67) + "...";
	string clean;
	for (size_t i = 0; i < n.size(); i++)
	{
		char ch = n[i];
		if (ch == ':') { clean += " -"; continue; }
		if (!strchr("*?\"<>|/\\", ch)) clean += ch;
	}
	string base = safe_name(trim(clean)), name = base;
	for (int i = 2; ; i++)
	{
		bool taken = exists(ROOT + "profiles/" + name + ".txt") || exists(ROOT + "saves/" + name);
		for (auto &o : g_combos) if (strcasecmp(o.name.c_str(), name.c_str()) == 0) taken = true;
		if (!taken) return name;
		name = base + " (" + std::to_string(i) + ")";
	}
}

bool rename_combo(Combo &c, const string &newName)
{
	string nn = safe_name(trim(newName));
	if (nn.empty() || nn == c.name) return false;
	if (exists(ROOT + "profiles/" + nn + ".txt") || exists(ROOT + "saves/" + nn)) return false;
	rename((ROOT + "profiles/" + safe_name(c.name) + ".txt").c_str(), (ROOT + "profiles/" + nn + ".txt").c_str());
	if (exists(ROOT + "saves/" + safe_name(c.name)))
		rename((ROOT + "saves/" + safe_name(c.name)).c_str(), (ROOT + "saves/" + nn).c_str());
	load_stats();
	if (g_stats.count(c.name)) { g_stats[nn] = g_stats[c.name]; g_stats.erase(c.name); save_stats(); }
	c.name = nn;
	return true;
}

Combo &remember(const Combo &want, int editing)
{
	if (editing >= 0 && editing < int(g_combos.size()) && g_combos[editing].favorite)
	{
		Combo &f = g_combos[editing];
		f.game = want.game; f.mods = want.mods; f.opt = want.opt;
		save_combo(f);
		return f;
	}
	for (auto &c : g_combos)
		if (same_combo(c, want)) { c.opt = want.opt; save_combo(c); return c; }
	Combo c = want;
	c.favorite = false;
	c.name = auto_name(c);
	save_combo(c);
	g_combos.push_back(c);
	return g_combos.back();
}

int count_saves(const string &combo)
{
	int n = 0;
	for (auto &f : list_dir(ROOT + "saves/" + safe_name(combo)))
	{
		if (ends_with(f, ".dsave")) n++;
		else if (is_dir(ROOT + "saves/" + safe_name(combo) + "/" + f))
			for (auto &g : list_dir(ROOT + "saves/" + safe_name(combo) + "/" + f)) if (ends_with(g, ".dsave")) n++;
	}
	return n;
}

void split_args(const string &s, vector<string> &out)
{
	string cur; bool q = false;
	for (char c : s)
	{
		if (c == '"') { q = !q; continue; }
		if (c == ' ' && !q) { if (!cur.empty()) out.push_back(cur); cur.clear(); continue; }
		cur += c;
	}
	if (!cur.empty()) out.push_back(cur);
}

string g_session;      // combination whose play time is being measured
time_t g_sessionStart;

// Returns an error message, or "" when args is ready.
string build_args(const Combo &c, vector<string> &args)
{
	Game *g = find_game(c.game);
	if (!g) return F("Missing base game: {0}", { combo_title(c) });
	vector<Mod *> mods;
	string missing;
	for (auto &m : c.mods) { Mod *it = find_mod(m); if (it) mods.push_back(it); else missing += m + "  "; }
	if (!missing.empty()) return F("Missing mods: {0}", { missing });

	args.clear();
	// Raze scans only this folder (and the folders below it) and picks the game by its id (patched searchpaths.cpp
	// and gamecontrol.cpp). A folder nothing was recognised in is left to Raze's own detection.
	args.push_back("-nxgamedir"); args.push_back(g->e.folder);
	if (!g->e.guessed) { args.push_back("-nxgame"); args.push_back(g->e.gameid.empty() ? g->e.name : g->e.gameid); }
	if (!g->e.episodeIni.empty())
	{
		// A Blood episode from addons/: its folder on top of Blood, started by its own .INI.
		args.push_back("-file"); args.push_back(g->e.episodeDir);
		args.push_back("-ini"); args.push_back(g->e.episodeIni);
	}
	string map = c.opt.map;
	for (auto *m : mods)
	{
		args.push_back("-file"); args.push_back(m->path);
		if (m->kind == M_EPISODE) { args.push_back("-ini"); args.push_back(m->ini); }
		if (m->kind == M_MAP && map.empty()) map = m->name;
	}
	string sd = ROOT + "saves/" + safe_name(c.name) + "/";
	mkdir(sd.c_str(), 0777);
	args.push_back("-savedir"); args.push_back(sd);
	if (!exists(ROOT + "config/" NX_APP ".ini"))
	{
		const char *first[] = { "+vid_preferbackend", "1", "+vid_vsync", "1" };
		for (const char *a : first) args.push_back(a);
	}
	char buf[16];
	if (g_global.source == 0)
	{
		snprintf(buf, sizeof buf, "%d", g_global.fps); args.push_back("+nx_fps"); args.push_back(buf);
		snprintf(buf, sizeof buf, "%d", g_global.tvres); args.push_back("+nx_tv_res"); args.push_back(buf);
		snprintf(buf, sizeof buf, "%d", g_global.gyro); args.push_back("+nx_gyro"); args.push_back(buf);
	}
	args.push_back("+developer"); args.push_back(g_global.log >= 2 ? "1" : "0");
	if (!map.empty()) { args.push_back("-map"); args.push_back(map); }
	split_args(c.opt.extra, args);
	g_session = c.name;
	g_sessionStart = time(nullptr);
	g_lastGame = c.game;
	save_global();
	return "";
}

bool ask_text(string &out, const char *header, const char *guide)
{
	SwkbdConfig kbd;
	char buf[256] = {};
	if (R_FAILED(swkbdCreate(&kbd, 0))) return false;
	swkbdConfigMakePresetDefault(&kbd);
	swkbdConfigSetHeaderText(&kbd, T(header));
	swkbdConfigSetGuideText(&kbd, T(guide));
	swkbdConfigSetInitialText(&kbd, out.c_str());
	swkbdConfigSetStringLenMax(&kbd, 200);
	Result rc = swkbdShow(&kbd, buf, sizeof buf);
	swkbdClose(&kbd);
	if (R_FAILED(rc)) return false;
	out = buf;
	return true;
}

string fmt_time(long s)
{
	if (s <= 0) return T("never played");
	char b[32];
	if (s < 3600) snprintf(b, sizeof b, T("%ld min"), (s + 59) / 60);
	else snprintf(b, sizeof b, T("%ld h %02ld min"), s / 3600, (s % 3600) / 60);
	return b;
}

const char *FPS[] = { "60 fps", "120 fps (console screen)", "40 / 30 fps (battery)" };
const char *TVRES[] = { "TV native (up to 4K)", "1440p", "1080p" };
const char *GYRO[] = { "Off", "Always", "While holding ZL" };
const char *SOURCES[] = { "From the launcher", "From the game" };
const char *LOGS[] = { "Off", "Normal", "Verbose (for bug reports)" };

// ----------------------------------------------------------------- art

struct Art
{
	Image bg, sigil, title, card, card_sel, row, row_sel, panel, play, play_sel, tab_on, tab_off, check0, check1;
	std::map<string, Image> btn;
} art;

void load_art()
{
	LoadImage(art.bg, "bg.jpg"); LoadImage(art.sigil, "sigil.png"); LoadImage(art.title, "title.png");
	LoadImage(art.card, "card.png"); LoadImage(art.card_sel, "card_sel.png");
	LoadImage(art.row, "row.png"); LoadImage(art.row_sel, "row_sel.png");
	LoadImage(art.panel, "panel.png"); LoadImage(art.play, "play.png"); LoadImage(art.play_sel, "play_sel.png");
	LoadImage(art.tab_on, "tab_on.png"); LoadImage(art.tab_off, "tab_off.png");
	LoadImage(art.check0, "check_0.png"); LoadImage(art.check1, "check_1.png");
	for (const char *b : { "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "plus", "minus" })
		LoadImage(art.btn[b], (string("btn_") + b + ".png").c_str());
}

const Color C_TITLE{255, 232, 200, 255}, C_TEXT{235, 225, 215, 255}, C_DIM{170, 160, 150, 255},
	C_EMBER{255, 140, 70, 255}, C_LABEL{200, 120, 70, 255}, C_VALUE{255, 210, 170, 255},
	C_CHIP_SEL{240, 210, 180, 255}, C_CHIP{190, 180, 170, 255}, C_LINE{120, 60, 30, 255}, C_ERR{255, 70, 70, 255};

const char *TABS[] = { "RECENT", "PLAY", "OPTIONS" };
enum { TAB_RECENT, TAB_PLAY, TAB_OPTIONS };

string g_status, g_mode;

void draw_frame(int tab)
{
	Blit(art.bg, 0, 0);
	Blit(art.sigil, 40, 10);
	Blit(art.title, 170, 14);
#ifdef __SWITCH2__
	Text(FONT_TITLE, 26, 190, 150, T("F O R   S W I T C H   2"), C_EMBER);
#endif
	int x = 1010;
	Blit(art.btn["L"], x - 70, 72);
	for (int i = 0; i < 3; i++)
	{
		Blit(i == tab ? art.tab_on : art.tab_off, x, 70);
		const char *name = T(TABS[i]);
		int size = FitSize(FONT_TITLE, 26, name, 214, 18);
		int tw = TextWidth(FONT_TITLE, size, name);
		Text(FONT_TITLE, size, x + 115 - tw / 2, 80 + (26 - size) / 2, name, i == tab ? Color{255, 235, 210, 255} : Color{150, 140, 135, 255});
		x += 250;
	}
	Blit(art.btn["R"], x - 6, 72);
	Line(70, 968, 1850, 968, 2, Color{90, 40, 24, 255});
	g_mode = T(nxhal_docked() ? "DOCKED" : "HANDHELD");
	g_status = g_mode + "  .  " + T(g_global.source ? "video set in game" : FPS[g_global.fps]);
}

void footer(const vector<std::pair<const char *, const char *>> &items)
{
	auto width = [&](int size, int gap) {
		int w = 70;
		for (auto &it : items) w += art.btn[it.first].w + 12 + TextWidth(FONT_BODY, size, T(it.second)) + gap;
		return w - gap;
	};
	int size = 28, gap = 50;
	string status;
	const string *tries[] = { &g_status, &g_mode, nullptr };
	for (const string *st : tries)
	{
		int room = st ? 1850 - TextWidth(FONT_MONO, 22, *st) - 40 : 1850;
		for (size = 28, gap = 50; width(size, gap) > room && size > 20; size -= 2) gap = gap > 30 ? gap - 10 : gap;
		if (width(size, gap) <= room || !st) { status = st ? *st : ""; break; }
	}
	if (!status.empty())
		Text(FONT_MONO, 22, 1850 - TextWidth(FONT_MONO, 22, status), 996, status, Color{150, 120, 100, 255});
	int x = 70;
	for (auto &it : items)
	{
		Blit(art.btn[it.first], x, 986);
		x += art.btn[it.first].w + 12;
		x += Text(FONT_BODY, size, x, 990 + (28 - size) / 2, T(it.second), C_TEXT) + gap;
	}
}

// Game tag such as "BLOOD", right-aligned at xr.
void tag_chip(int xr, int y, nxgrp::Family f, bool warn)
{
	string t = string(warn ? "! " : "") + nxgrp::FamilyTag(f);
	int w = TextWidth(FONT_TITLE, 18, t) + 24, x = xr - w;
	Color c = warn ? C_ERR : family_color(f);
	FillRect(x, y, w, 32, Color{24, 16, 14, 235});
	Line(x, y, x + w, y, 2, c);
	Line(x, y + 31, x + w, y + 31, 2, c);
	Line(x, y, x, y + 32, 2, c);
	Line(x + w - 1, y, x + w - 1, y + 32, 2, c);
	Text(FONT_TITLE, 18, x + 12, y + 5, t, c);
}

void label_chip(int xr, int y, const string &t, Color c)
{
	int w = TextWidth(FONT_TITLE, 18, t) + 24, x = xr - w;
	FillRect(x, y, w, 32, Color{24, 16, 14, 235});
	Line(x, y, x + w, y, 2, c);
	Line(x, y + 31, x + w, y + 31, 2, c);
	Line(x, y, x, y + 32, 2, c);
	Line(x + w - 1, y, x + w - 1, y + 32, 2, c);
	Text(FONT_TITLE, 18, x + 12, y + 5, t, c);
}

const int THUMB_W = 165, THUMB_H = 124;
const int BIG_W = 400, BIG_H = 300;

// A frame in the game's colour with its name (Build games have no title picture the launcher could read cheaply).
void draw_thumb(nxgrp::Family f, bool addon, int x, int y, bool big)
{
	int w = big ? BIG_W : THUMB_W, h = big ? BIG_H : THUMB_H;
	Color c = family_color(f);
	FillRect(x - 3, y - 3, w + 6, h + 6, c);
	FillRect(x, y, w, h, Color{18, 12, 10, 255});
	const char *t = nxgrp::FamilyTag(f);
	int size = FitSize(FONT_TITLE, big ? 40 : 22, t, w - 16, 12);
	Text(FONT_TITLE, size, x + (w - TextWidth(FONT_TITLE, size, t)) / 2, y + h / 2 - size * 2 / 3, t, c);
	if (addon)
	{
		const char *a = "+";
		int s2 = big ? 48 : 26;
		Text(FONT_TITLE, s2, x + w - s2, y + 4, a, c);
	}
}

int chips(int x, int y, const string &game, const vector<string> &mods, bool sel, int maxx)
{
	if (mods.empty())
		return Text(FONT_BODY, 22, x, y + 4, T("no mods"), C_DIM);
	int x0 = x;
	bool blood = family_of(game) == nxgrp::F_BLOOD;
	for (size_t i = 0; i < mods.size(); i++)
	{
		Mod *md = find_mod(mods[i]);
		bool warn = !md || (md->kind == M_EPISODE && !blood);
		string m = (warn ? "! " : "") + strip_ext(mods[i]);
		int w = TextWidth(FONT_MONO, 22, m);
		if (x + w + 26 > maxx)
		{
			char more[16]; snprintf(more, sizeof more, "+%d", int(mods.size() - i));
			Text(FONT_MONO, 22, x, y + 3, more, sel ? C_CHIP_SEL : C_CHIP);
			return x - x0;
		}
		Color frame = warn ? C_ERR : family_color(family_of(game), !sel);
		FillRect(x, y, w + 26, 34, Color{30, 22, 20, 230});
		FillRect(x, y, 5, 34, frame);
		Line(x, y, x + w + 26, y, 2, frame);
		Line(x, y + 33, x + w + 26, y + 33, 2, frame);
		Text(FONT_MONO, 22, x + 13, y + 3, m, warn ? C_ERR : sel ? C_CHIP_SEL : C_CHIP);
		x += w + 40;
	}
	return x - x0;
}

void card_back(int y, bool sel)
{
	if (sel) Blit(art.card_sel, 30, y - 40); else Blit(art.card, 70, y);
}

void play_slab(int px, int py, const char *label)
{
	Blit(art.play_sel, px, py + 540);
	label = T(label);
	int size = FitSize(FONT_TITLE, 44, label, 620, 28);
	Text(FONT_TITLE, size, px + 345 - TextWidth(FONT_TITLE, size, label) / 2, py + 592 + (44 - size) / 2, label, Color{255, 240, 220, 255});
}

// Lines break at spaces, and between any two Chinese or Japanese letters, but not before closing punctuation.
int wrap_text(FontId f, int size, int x, int y, int maxw, int lineh, const string &text, Color c, int maxLines = 4, bool draw = true)
{
	struct Word { string s; bool space; };
	vector<Word> words;
	auto closing = [](uint32_t cp) {
		return cp == 0x3001 || cp == 0x3002 || cp == 0xFF0C || cp == 0xFF0E || cp == 0xFF01 || cp == 0xFF1F ||
			cp == 0xFF1A || cp == 0xFF1B || cp == 0xFF09 || cp == 0x300D || cp == 0x300F || cp == 0x30FC;
	};
	bool space = false, prevCjk = false;
	for (size_t i = 0; i < text.size();)
	{
		size_t start = i;
		unsigned char b = text[i];
		int len = b < 0x80 ? 1 : b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : 2;
		if (i + len > text.size()) len = int(text.size() - i);
		uint32_t cp = len == 1 ? b : b & (0x3F >> (len - 1));
		for (int j = 1; j < len; j++) cp = (cp << 6) | (text[i + j] & 0x3F);
		i += len;
		if (b == ' ') { space = true; continue; }
		bool cjk = cp >= 0x2E80 && !closing(cp);
		bool brk = words.empty() || space || (closing(cp) ? false : cjk || prevCjk);
		if (brk) words.push_back({ "", space });
		words.back().s.append(text, start, len);
		prevCjk = cjk || closing(cp);
		space = false;
	}
	string cur;
	int lines = 0;
	for (auto &wd : words)
	{
		string t = cur.empty() ? wd.s : cur + (wd.space ? " " : "") + wd.s;
		if (TextWidth(f, size, t) > maxw && !cur.empty())
		{
			if (++lines >= maxLines) { if (draw) Text(f, size, x, y, Ellipsize(f, size, cur + (wd.space ? " " : "") + wd.s, maxw), c); return lines + 1; }
			if (draw) Text(f, size, x, y, cur, c);
			y += lineh; cur = wd.s;
		}
		else cur = t;
	}
	if (!cur.empty()) { if (draw) Text(f, size, x, y, cur, c); lines++; }
	return lines;
}

void wrap_fit(FontId f, int size, int x, int y, int maxw, int maxh, const string &text, Color c)
{
	for (; size > 20; size -= 2)
		if (wrap_text(f, size, x, y, maxw, size * 10 / 7, text, c, 99, false) * (size * 10 / 7) <= maxh) break;
	wrap_text(f, size, x, y, maxw, size * 10 / 7, text, c, std::max(1, maxh / (size * 10 / 7)));
}

void panel_options(int px, int py, const LaunchOptions &o, int edit_row)
{
	auto label = [&](int y, const char *t) { Text(FONT_TITLE, 20, px + 44, y, T(t), C_LABEL); };
	label(py, "LAUNCH OPTIONS");
	struct Row { const char *k; string v; };
	vector<Row> rows = {
		{ T("Start map"), o.map.empty() ? string(T("first map")) : o.map },
		{ T("Extra arguments"), o.extra.empty() ? string(T("none")) : o.extra },
	};
	for (int i = 0; i < int(rows.size()); i++)
	{
		int y = py + (edit_row < 0 ? 30 + i * 38 : 34 + i * 46);
		if (i == edit_row) FillRect(px + 30, y - 4, 630, 42, Color{120, 40, 20, 160});
		Text(FONT_BODY, FitSize(FONT_BODY, 26, rows[i].k, 226, 20), px + 44, y, rows[i].k, i == edit_row ? C_TITLE : C_DIM);
		Text(FONT_MONO, 26, px + 280, y, Ellipsize(FONT_MONO, 26, rows[i].v, 370), C_VALUE);
	}
}

// ----------------------------------------------------------------- input

struct Input
{
	uint32_t held = 0, last = 0;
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

const int OPT_ROWS = 2;
void edit_options(LaunchOptions &o, int row, uint32_t k)
{
	switch (row)
	{
	case 0: if (k & NXB_A) ask_text(o.map, "Start map", "E1M1.MAP, or empty for the first map"); if (k & NXB_Y) o.map.clear(); break;
	case 1: if (k & NXB_A) ask_text(o.extra, "Extra arguments", "For example: -nomusic +cl_autoaim 0"); if (k & NXB_Y) o.extra.clear(); break;
	}
}

// ----------------------------------------------------------------- screens

struct State
{
	int tab = TAB_PLAY;
	int rcur = 0, rtop = 0, redit = -1;            // RECENT
	int step = 0;                                  // PLAY: 0 games, 1 add-ons
	int pcur = 0, ptop = 0;
	int scur = 0, stop = 0, sedit = -1;
	int game = 0;                                  // index in g_games
	LaunchOptions opt;
	int editing = -1;                              // combination being changed (RECENT, ZR)
	int orow = 0;                                  // OPTIONS
	string message;
	bool msgErr = false;
	bool armed = false;
} S;

const int PX = 1160, PY = 190;                     // side panel

const Combo *last_combo(const string &key)
{
	const Combo *best = nullptr;
	for (auto &c : g_combos)
		if (strcasecmp(c.game.c_str(), key.c_str()) == 0 && (!best || last_played(c) > last_played(*best))) best = &c;
	return best;
}
int game_index(const string &key)
{
	for (int i = 0; i < int(g_games.size()); i++) if (strcasecmp(g_games[i].key.c_str(), key.c_str()) == 0) return i;
	return -1;
}

void open_setup(int gi, const Combo *from, int editing)
{
	S.game = gi; S.step = 1; S.scur = S.stop = 0; S.sedit = -1; S.editing = editing;
	const Combo *src = from ? from : last_combo(g_games[gi].key);
	S.opt = src ? src->opt : LaunchOptions{};
	vector<Mod> ordered;
	for (auto &m : g_mods) m.on = false;
	if (src)
		for (auto &name : src->mods)
			for (auto &m : g_mods)
				if (!m.on && strcasecmp(m.name.c_str(), name.c_str()) == 0) { m.on = true; ordered.push_back(m); }
	for (auto &m : g_mods) if (!m.on) ordered.push_back(m);
	g_mods = ordered;
}

Combo setup_combo()
{
	Combo c;
	c.game = g_games[S.game].key;
	for (auto &m : g_mods) if (m.on) c.mods.push_back(m.name);
	c.opt = S.opt;
	return c;
}

string check_combo(const Combo &c)
{
	if (!find_game(c.game)) return F("Missing base game: {0}", { combo_title(c) });
	string missing;
	for (auto &m : c.mods) if (!find_mod(m)) missing += m + "  ";
	return missing.empty() ? "" : F("Missing mods: {0}", { missing });
}

bool play(const Combo &want, int editing, vector<string> &args, const char *again)
{
	string err = check_combo(want);
	if (!err.empty()) { S.message = err; S.msgErr = true; return false; }
	if (!mismatch_text(want.mods, want.game).empty() && !S.armed)
	{
		S.armed = true;
		S.message = F("Some parts are made for another game. Press {0} again to play anyway.", { again });
		S.msgErr = true;
		return false;
	}
	Combo &c = remember(want, editing);
	err = build_args(c, args);
	if (!err.empty()) { S.message = err; S.msgErr = true; return false; }
	return true;
}

void bottom_warning(const string &w)
{
	if (S.message.empty() && !w.empty()) Text(FONT_BODY, 26, 110, 900, Ellipsize(FONT_BODY, 26, "! " + w, 960), C_ERR);
}

void list_position(int cur, int n, int y)
{
	if (n <= 4) return;
	char pos[32]; snprintf(pos, sizeof pos, "%d / %d", cur + 1, n);
	Text(FONT_MONO, 22, 1060 - TextWidth(FONT_MONO, 22, pos), y, pos, C_DIM);
}

// What a game card says under its name.
string game_line(const Game &g)
{
	string line = F("Folder: {0}", { g.folderName });
	if (g.e.guessed) line += "  \xC2\xB7  " + string(T("Not recognized: Raze will decide"));
	else if (g.e.addon) line += "  \xC2\xB7  " + (g.e.missingBase ? F("Needs {0} in the same folder", { nxgrp::FamilyName(g.e.family) })
		: F("Add-on for {0}", { nxgrp::FamilyName(g.e.family) }));
	return line;
}

void screen_no_games(uint32_t k)
{
	Blit(art.panel, 615, 220);
	Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 54, T("No game found"), 600, 34), 660, 256, T("No game found"), C_TITLE);
	int y = 350;
	for (const char *l : { "Copy each game into its own folder in", NX_ROOT "games/", "",
		"Blood, Duke Nukem 3D, Shadow Warrior,", "Redneck Rampage, Exhumed / PowerSlave, NAM...", "",
		"Add-ons, maps and episodes go in mods/." })
	{ Text(FONT_BODY, FitSize(FONT_BODY, 28, T(l), 600, 20), 660, y, T(l), C_TEXT); y += 40; }
	footer({ { "Y", "Scan again" }, { "minus", "Exit" } });
	if (k & NXB_Y) { scan_library(); load_combos(); }
}

// ----------------------------------------------------------------- RECENT

bool screen_recent(uint32_t k, vector<string> &args)
{
	int n = int(g_combos.size());
	if (n == 0)
	{
		Text(FONT_GOTHIC, 46, 110, 230, T("Nothing played yet"), C_TITLE);
		Text(FONT_BODY, 28, 110, 300, F("Press R to pick a campaign in {0}.", { T("PLAY") }), C_TEXT);
		wrap_text(FONT_BODY, 26, 110, 345, 980, 36, T("Everything you play shows up here, with its saves and play time."), C_DIM, 2);
		footer({ { "R", "Play" }, { "minus", "Exit" } });
		return false;
	}
	if (S.rcur >= n) S.rcur = n - 1;
	Combo &c = g_combos[S.rcur];
	if (S.redit >= 0)
	{
		if (k & NXB_UP) S.redit = (S.redit + OPT_ROWS - 1) % OPT_ROWS;
		if (k & NXB_DOWN) S.redit = (S.redit + 1) % OPT_ROWS;
		edit_options(c.opt, S.redit, k);
		if (k & NXB_B) { save_combo(c); S.redit = -1; S.message = T("Launch options saved"); }
	}
	else
	{
		if (k & NXB_UP) S.rcur = (S.rcur + n - 1) % n;
		if (k & NXB_DOWN) S.rcur = (S.rcur + 1) % n;
		if (k & NXB_Y) S.redit = 0;
		if (k & (NXB_A | NXB_PLUS)) { if (play(c, S.rcur, args, "A")) return true; }
		if (k & NXB_X)
		{
			if (c.favorite) { c.favorite = false; save_combo(c); S.message = F("Removed from favorites (it stays in {0})", { T("RECENT") }); }
			else
			{
				string name = c.name;
				if (ask_text(name, "Favorite name", "Its saves keep working under the new name"))
				{
					if (trim(name) != c.name && !rename_combo(c, name)) S.message = T("That name is taken");
					c.favorite = true;
					save_combo(c);
					if (S.message.empty()) S.message = F("Added to favorites: {0}", { c.name });
				}
			}
			string keep = c.name;
			load_combos();
			for (int i = 0; i < int(g_combos.size()); i++) if (g_combos[i].name == keep) S.rcur = i;
			return false;
		}
		if ((k & NXB_ZR) && game_index(c.game) >= 0)
		{
			open_setup(game_index(c.game), &c, S.rcur);
			S.tab = TAB_PLAY;
			return false;
		}
	}
	if (S.rcur < S.rtop) S.rtop = S.rcur;
	if (S.rcur >= S.rtop + 4) S.rtop = S.rcur - 3;

	int y = 200;
	for (int i = S.rtop; i < n && i < S.rtop + 4; i++)
	{
		Combo &q = g_combos[i];
		bool sel = i == S.rcur;
		card_back(y, sel);
		Game *g = find_game(q.game);
		nxgrp::Family fam = g ? g->e.family : nxgrp::F_UNKNOWN;
		draw_thumb(fam, g && g->e.addon, 92, y + 8, false);
		int right = 1060;
		string t = fmt_time(play_time(q));
		Text(FONT_MONO, 22, right - TextWidth(FONT_MONO, 22, t), y + 18, t, Color{150, 130, 115, 255});
		int nameMax = 1060 - 280 - TextWidth(FONT_MONO, 22, t) - 20;
		if (q.favorite) label_chip(right, y + 48, T("FAVORITE"), Color{240, 200, 90, 255});
		Text(FONT_GOTHIC, 42, 280, y + 12, Ellipsize(FONT_GOTHIC, 42, q.name, nameMax), sel ? C_TITLE : Color{220, 210, 200, 255});
		int w = Text(FONT_BODY, 24, 282, y + 86, Ellipsize(FONT_BODY, 24, (g ? "" : "! ") + combo_title(q), 300),
			g ? family_color(fam, !sel) : C_ERR);
		chips(282 + w + 20, y + 84, q.game, q.mods, sel, 1060);
		y += 168;
	}
	list_position(S.rcur, n, 878);

	Blit(art.panel, PX, PY);
	Text(FONT_GOTHIC, 54, PX + 44, PY + 30, Ellipsize(FONT_GOTHIC, 54, c.name, 600), C_TITLE);
	Line(PX + 44, PY + 112, PX + 646, PY + 112, 2, C_LINE);
	if (S.redit < 0)
	{
		Game *g = find_game(c.game);
		Text(FONT_TITLE, 20, PX + 44, PY + 128, T("BASE GAME"), C_LABEL);
		Text(FONT_BODY, 26, PX + 44, PY + 152, Ellipsize(FONT_BODY, 26, g ? game_title(*g) : F("{0} (missing)", { combo_title(c) }), 600),
			g ? family_color(g->e.family) : C_ERR);
		if (g) Text(FONT_BODY, 22, PX + 44, PY + 188, Ellipsize(FONT_BODY, 22, game_line(*g), 600), C_DIM);
		Text(FONT_TITLE, 20, PX + 44, PY + 260, T("GAMEPLAY MODS"), C_LABEL);
		if (c.mods.empty()) Text(FONT_BODY, 26, PX + 44, PY + 286, Ellipsize(FONT_BODY, 26, T("None: the game as it was made"), 600), C_DIM);
		for (int j = 0; j < int(c.mods.size()) && j < 3; j++)
		{
			bool warn = !find_mod(c.mods[j]);
			string t = (j == 2 && c.mods.size() > 3) ? F("+ {0} more", { std::to_string(c.mods.size() - 2) }) : c.mods[j];
			Text(FONT_TITLE, 24, PX + 44, PY + 286 + j * 36, std::to_string(j + 1), warn ? C_ERR : C_EMBER);
			Text(FONT_BODY, 26, PX + 80, PY + 286 + j * 36, Ellipsize(FONT_BODY, 26, t, 560), warn ? C_ERR : C_TEXT);
		}
		panel_options(PX, PY + 410, c.opt, -1);
		string sv = N("{0} saved game|{0} saved games", count_saves(c.name));
		Text(FONT_BODY, 22, PX + 646 - TextWidth(FONT_BODY, 22, sv), PY + 410, sv, C_DIM);
		play_slab(PX, PY, "PLAY");
		footer({ { "A", "Play" }, { "X", c.favorite ? "Unfavorite" : "Favorite" }, { "Y", "Launch options" },
			{ "ZR", "Change mods" }, { "minus", "Exit" } });
		bottom_warning(mismatch_text(c.mods, c.game));
	}
	else
	{
		panel_options(PX, PY + 140, c.opt, S.redit);
		Text(FONT_BODY, 24, PX + 44, PY + 470, Ellipsize(FONT_BODY, 24, T("Left / right or A to change."), 600), C_DIM);
		wrap_text(FONT_BODY, 24, PX + 44, PY + 504, 600, 32, T("Y clears the start map or extra arguments."), C_DIM, 2);
		footer({ { "A", "Change" }, { "Y", "Clear" }, { "B", "Done" } });
	}
	return false;
}

// ----------------------------------------------------------------- PLAY, step 1: game

bool screen_games(uint32_t k, vector<string> &args)
{
	int n = int(g_games.size());
	if (S.pcur >= n) S.pcur = n - 1;
	if (k & NXB_UP) S.pcur = (S.pcur + n - 1) % n;
	if (k & NXB_DOWN) S.pcur = (S.pcur + 1) % n;
	const Game &cg = g_games[S.pcur];
	if (k & NXB_A) { open_setup(S.pcur, nullptr, -1); return false; }
	if (k & NXB_PLUS)
	{
		const Combo *last = last_combo(cg.key);
		Combo c;
		if (last) c = *last; else c.game = cg.key;
		if (play(c, -1, args, "+")) return true;
	}
	if (S.pcur < S.ptop) S.ptop = S.pcur;
	if (S.pcur >= S.ptop + 4) S.ptop = S.pcur - 3;

	int y = 200;
	for (int i = S.ptop; i < n && i < S.ptop + 4; i++)
	{
		const Game &g = g_games[i];
		bool sel = i == S.pcur;
		card_back(y, sel);
		draw_thumb(g.e.family, g.e.addon, 92, y + 8, false);
		tag_chip(1060, y + 14, g.e.family, g.e.missingBase);
		Text(FONT_GOTHIC, 42, 280, y + 12, Ellipsize(FONT_GOTHIC, 42, game_title(g), 600), sel ? C_TITLE : Color{220, 210, 200, 255});
		Text(FONT_BODY, 24, 282, y + 66, Ellipsize(FONT_BODY, 24, game_line(g), 770), g.e.missingBase ? C_ERR : family_color(g.e.family, !sel));
		const Combo *last = last_combo(g.key);
		string l2 = T("Not played yet");
		if (last)
		{
			if (last->mods.empty()) l2 = T("Last time: no mods");
			else if (last->mods.size() == 1) l2 = F("Last time: with {0}", { strip_ext(last->mods[0]) });
			else l2 = N("Last time: with {1} and {0} more|Last time: with {1} and {0} more", long(last->mods.size() - 1), { strip_ext(last->mods[0]) });
			if (play_time(*last) > 0) l2 += "  \xC2\xB7  " + fmt_time(play_time(*last));
		}
		Text(FONT_BODY, 22, 282, y + 100, Ellipsize(FONT_BODY, 22, l2, 770), C_DIM);
		y += 168;
	}
	list_position(S.pcur, n, 878);

	Blit(art.panel, PX, PY);
	Text(FONT_GOTHIC, 50, PX + 44, PY + 30, Ellipsize(FONT_GOTHIC, 50, game_title(cg), 600), C_TITLE);
	Line(PX + 44, PY + 104, PX + 646, PY + 104, 2, C_LINE);
	draw_thumb(cg.e.family, cg.e.addon, PX + 145, PY + 124, true);
	Text(FONT_BODY, 24, PX + 44, PY + 440, Ellipsize(FONT_BODY, 24, game_line(cg), 600), cg.e.missingBase ? C_ERR : family_color(cg.e.family));
	if (const Combo *last = last_combo(cg.key); last && play_time(*last) > 0)
		Text(FONT_BODY, 22, PX + 44, PY + 476, Ellipsize(FONT_BODY, 22, F("Played {0} with the last setup", { fmt_time(play_time(*last)) }), 600), C_DIM);
	play_slab(PX, PY, "CHOOSE MODS");
	footer({ { "A", "Choose mods" }, { "plus", "Play now" }, { "minus", "Exit" } });
	return false;
}

// ----------------------------------------------------------------- PLAY, step 2: add-ons

bool screen_setup(uint32_t k, vector<string> &args)
{
	int n = int(g_mods.size());
	if (S.sedit >= 0)
	{
		if (k & NXB_UP) S.sedit = (S.sedit + OPT_ROWS - 1) % OPT_ROWS;
		if (k & NXB_DOWN) S.sedit = (S.sedit + 1) % OPT_ROWS;
		edit_options(S.opt, S.sedit, k);
		if (k & NXB_B) S.sedit = -1;
	}
	else
	{
		if (k & NXB_B) { S.step = 0; return false; }
		if (n && (k & NXB_UP)) S.scur = (S.scur + n - 1) % n;
		if (n && (k & NXB_DOWN)) S.scur = (S.scur + 1) % n;
		if (n && (k & NXB_A)) g_mods[S.scur].on = !g_mods[S.scur].on;
		if (S.scur > 0 && (k & NXB_Y)) { std::swap(g_mods[S.scur], g_mods[S.scur - 1]); S.scur--; }
		if (k & NXB_ZR) S.sedit = 0;
	}
	if (S.scur >= n) S.scur = n > 0 ? n - 1 : 0;

	Combo want = setup_combo();
	if (S.sedit < 0 && (k & NXB_PLUS) && play(want, S.editing, args, "+")) return true;
	if (S.sedit < 0 && (k & NXB_X))
	{
		Combo *existing = nullptr;
		if (S.editing >= 0 && S.editing < int(g_combos.size()) && g_combos[S.editing].favorite) existing = &g_combos[S.editing];
		for (auto &c : g_combos) if (!existing && same_combo(c, want)) existing = &c;
		string name = existing ? existing->name : auto_name(want);
		if (ask_text(name, "Favorite name", "Its saves keep their own folder"))
		{
			if (!existing)
			{
				Combo c = want;
				c.name = safe_name(trim(name));
				if (c.name.empty() || exists(ROOT + "profiles/" + c.name + ".txt")) c.name = auto_name(want);
				c.favorite = true;
				save_combo(c);
				S.message = F("Added to favorites: {0}", { c.name });
			}
			else
			{
				existing->game = want.game; existing->mods = want.mods; existing->opt = want.opt;
				if (trim(name) != existing->name) rename_combo(*existing, name);
				existing->favorite = true;
				save_combo(*existing);
				S.message = F("Added to favorites: {0}", { existing->name });
			}
			load_combos();
			S.editing = -1;
		}
	}

	const int ROWS = 10;
	if (S.scur < S.stop) S.stop = S.scur;
	if (S.scur >= S.stop + ROWS) S.stop = S.scur - ROWS + 1;
	Game &g = g_games[S.game];
	bool blood = g.e.family == nxgrp::F_BLOOD;

	{
		string pos = N("{0} mod|{0} mods", long(n));
		Text(FONT_MONO, 22, 1080 - TextWidth(FONT_MONO, 22, pos), 150, pos, C_DIM);
	}
	int y = 196;
	if (g_mods.empty()) Text(FONT_BODY, 28, 110, y + 10, Ellipsize(FONT_BODY, 28, F("No gameplay mods in {0}", { NX_ROOT "mods/" }), 960), C_DIM);
	int shown = 0;
	for (int i = S.stop; i < n && shown < ROWS; i++, shown++)
	{
		const Mod &m = g_mods[i];
		bool sel = i == S.scur && S.sedit < 0;
		bool warn = m.kind == M_EPISODE && !blood;
		if (sel) Blit(art.row_sel, 30, y - 40); else Blit(art.row, 70, y);
		FillRect(72, y + 2, 6, 58, warn ? C_ERR : family_color(g.e.family, !sel));
		Blit(m.on ? art.check1 : art.check0, 96, y + 11);
		Text(FONT_BODY, 30, 156, y + 10, Ellipsize(FONT_BODY, 30, m.name, 600), warn && !sel ? C_DIM : sel ? C_TITLE : C_TEXT);
		const char *kind = m.kind == M_EPISODE ? "episode" : m.kind == M_MAP ? "map file" : m.folder ? "folder" : "";
		if (*kind)
		{
			string kt = m.kind == M_EPISODE ? F("Episode ({0})", { m.ini }) : string(T(kind));
			Text(FONT_MONO, 20, 1080 - TextWidth(FONT_MONO, 20, kt), y + 18, kt, warn ? C_ERR : C_DIM);
		}
		y += 68;
	}

	Blit(art.panel, PX, PY);
	Text(FONT_GOTHIC, 54, PX + 44, PY + 30, Ellipsize(FONT_GOTHIC, 54, game_title(g), 600), C_TITLE);
	Line(PX + 44, PY + 112, PX + 646, PY + 112, 2, C_LINE);
	if (S.sedit < 0)
	{
		Text(FONT_TITLE, 20, PX + 44, PY + 132, T("LOAD ORDER"), C_LABEL);
		struct Row { string num, text; Color c; };
		vector<Row> rows;
		rows.push_back({ "", game_title(g), family_color(g.e.family) });
		int num = 1;
		for (auto &m : g_mods)
			if (m.on) rows.push_back({ std::to_string(num++), m.name, (m.kind == M_EPISODE && !blood) ? C_ERR : C_TEXT });
		for (int j = 0; j < int(rows.size()) && j < 7; j++)
		{
			int yy = PY + 160 + j * 34;
			if (j == 6 && rows.size() > 7) { Text(FONT_BODY, 24, PX + 84, yy, F("+ {0} more", { std::to_string(rows.size() - 6) }), C_DIM); break; }
			if (!rows[j].num.empty()) Text(FONT_TITLE, 24, PX + 44, yy, rows[j].num, C_EMBER);
			Text(FONT_BODY, 26, rows[j].num.empty() ? PX + 44 : PX + 84, yy, Ellipsize(FONT_BODY, 26, rows[j].text, 560), rows[j].c);
		}
		panel_options(PX, PY + 410, S.opt, -1);
		play_slab(PX, PY, "PLAY");
		footer({ { "A", "Toggle" }, { "Y", "Move up" }, { "ZR", "Options" }, { "X", "Favorite" }, { "plus", "Play" }, { "B", "Back" } });
		bottom_warning(mismatch_text(want.mods, want.game));
	}
	else
	{
		panel_options(PX, PY + 140, S.opt, S.sedit);
		footer({ { "A", "Change" }, { "Y", "Clear" }, { "B", "Done" } });
	}
	return false;
}

// ----------------------------------------------------------------- OPTIONS

void screen_options(uint32_t k)
{
	const int N = 6, SHOWN = 5;
	if (k & NXB_UP) S.orow = (S.orow + N - 1) % N;
	if (k & NXB_DOWN) S.orow = (S.orow + 1) % N;
	int d = (k & (NXB_RIGHT | NXB_A)) ? 1 : (k & NXB_LEFT) ? -1 : 0;
	const bool fromGame = g_global.source == 1;
	if (d)
	{
		if (S.orow == 0)
		{
			g_global.lang = (g_global.lang + 1 + NXL_COUNT + 1 + d) % (NXL_COUNT + 1) - 1;
			nxi18n_set(g_global.lang);
			apply_cjk_style();
		}
		if (S.orow == 1) g_global.source = 1 - g_global.source;
		if (S.orow == 2 && !fromGame) g_global.fps = (g_global.fps + 3 + d) % 3;
		if (S.orow == 3 && !fromGame) g_global.tvres = (g_global.tvres + 3 + d) % 3;
		if (S.orow == 4 && !fromGame) g_global.gyro = (g_global.gyro + 3 + d) % 3;
		if (S.orow == 5) { g_global.log = (g_global.log + 3 + d) % 3; nxhal_log_setup(g_global.log); }
		save_global();
	}
	const bool game = g_global.source == 1;
	const char *IN_GAME = T("Set in the game");
	string lang = g_global.lang == NXL_AUTO ? F("Auto ({0})", { nxi18n_name(nxi18n_console()) }) : string(nxi18n_name(g_global.lang));
	struct Opt { string name; string value; string help; bool off; };
	Opt opts[N] = {
		{ nxi18n_lang() == NXL_EN ? string("Language") : string(T("Language")) + " / Language", lang,
			T("Auto follows the console's language. The game's own menus follow it too, unless you pick a language in the game's menu (Options > Miscellaneous > Language)."), false },
		{ T("Video and gyro"), T(SOURCES[g_global.source]), T(game
			? "The game keeps its own frame rate, TV resolution and gyro: change them in the game's menu (Options > Switch) and they stay. The launcher leaves them alone."
			: "The launcher sets the frame rate, TV resolution and gyro below at every start. A change in the game's menu lasts until you quit."), false },
		{ T("Frame rate"), game ? IN_GAME : T(FPS[g_global.fps]), T("120 fps uses the console screen's 120 Hz with VRR. 40/30 saves battery."), game },
		{ T("TV resolution"), game ? IN_GAME : T(TVRES[g_global.tvres]), T("Used when docked. 4K looks sharpest; 1440p or 1080p leaves room for heavy mods."), game },
		{ T("Gyro aiming"), game ? IN_GAME : T(GYRO[g_global.gyro]), T("Fine tune sensitivity in game: Options > Switch."), game },
		{ T("Logging"), T(LOGS[g_global.log]), T("Normal keeps raze.log and raze-err.log, plus the last three sessions in logs/. Verbose adds audio and engine detail for bug reports. Off writes nothing except a crash report, and takes effect the next time you open the program."), false },
	};
	static int top = 0;
	if (S.orow < top) top = S.orow;
	if (S.orow >= top + SHOWN) top = S.orow - SHOWN + 1;
	int y = 190;
	for (int i = top; i < N && i < top + SHOWN; i++)
	{
		bool sel = i == S.orow;
		card_back(y, sel);
		Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 44, opts[i].name, 920, 30), 110, y + 16, opts[i].name, opts[i].off ? C_DIM : sel ? C_TITLE : C_TEXT);
		string v = opts[i].off ? opts[i].value : "< " + opts[i].value + " >";
		Text(FONT_MONO, 26, 110, y + 84, Ellipsize(FONT_MONO, 26, v, 920), opts[i].off ? C_DIM : sel ? C_EMBER : C_VALUE);
		y += 152;
	}
	list_position(S.orow, N, 150);
	Blit(art.panel, PX, PY);
	Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 54, opts[S.orow].name, 600, 30), PX + 44, PY + 30, opts[S.orow].name, C_TITLE);
	Line(PX + 44, PY + 112, PX + 646, PY + 112, 2, C_LINE);
	string help = opts[S.orow].off
		? T("Change it in the game's menu: Options > Switch. To set it here, turn Video and gyro to From the launcher.")
		: opts[S.orow].help;
	wrap_fit(FONT_BODY, 28, PX + 44, PY + 140, 600, 320, help, C_TEXT);
	Text(FONT_TITLE, 20, PX + 44, PY + 470, T("CREDITS"), C_LABEL);
	Text(FONT_BODY, 22, PX + 44, PY + 500, Ellipsize(FONT_BODY, 22, T("Raze by Christoph Oelckers and the ZDoom team (GPL v2 and BUILD licence)."), 600), C_DIM);
	Text(FONT_BODY, 22, PX + 44, PY + 530, Ellipsize(FONT_BODY, 22, T("Fonts: Cinzel, New Rocker, Noto Sans, M PLUS 1 Code (OFL)."), 600), C_DIM);
	Text(FONT_BODY, 22, PX + 44, PY + 560, Ellipsize(FONT_BODY, 22, F("{0} port built on {1}.", { NX_SYSTEM_NAME, T(NX_PORT_LIBS) }), 600), C_DIM);
	if (opts[S.orow].off) footer({ { "L", "Tabs" }, { "minus", "Exit" } });
	else footer({ { "A", "Change" }, { "L", "Tabs" }, { "minus", "Exit" } });
}

} // namespace

void NX_LauncherEndSession()
{
	if (g_session.empty()) return;
	load_stats();
	Stats &s = g_stats[g_session];
	s.seconds += long(time(nullptr) - g_sessionStart);
	s.last = long(time(nullptr));
	save_stats();
	g_session.clear();
}

bool NX_RunLauncher(vector<string> &args)
{
	nxhal_input_init();
	if (!Init(ASSETS.c_str()))
	{
		// No graphics: play the most recent combination, or the first game.
		nxhal_log("launcher: graphics failed, using the last combination\n");
		Shutdown();
		load_global(); scan_library(); load_combos();
		if (g_games.empty()) return false;
		Combo c;
		long best = -1;
		for (auto &o : g_combos) if (last_played(o) > best && check_combo(o).empty()) { best = last_played(o); c = o; }
		if (best < 0) { c = Combo{}; c.game = g_games[0].key; Combo &r = remember(c, -1); c = r; }
		return build_args(c, args).empty();
	}
	load_art();
	load_global();
	BeginFrame();
	draw_frame(TAB_PLAY);
	Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 46, T("Reading your games and mods..."), 1700, 30), 110, 230, T("Reading your games and mods..."), C_TITLE);
	EndFrame();
	S = State{};
	load_global();
	scan_library();
	load_combos();
	S.tab = g_combos.empty() ? TAB_PLAY : TAB_RECENT;

	bool result = false;
	while (nxhal_applet_loop())
	{
		uint32_t k = input.poll();
		BeginFrame();
		draw_frame(S.tab);
		if (k & (NXB_UP | NXB_DOWN | NXB_LEFT | NXB_RIGHT | NXB_L | NXB_R | NXB_X | NXB_Y | NXB_B | NXB_ZL | NXB_ZR))
			S.armed = false;
		if (k) { S.message.clear(); S.msgErr = false; }

		if (g_games.empty())
		{
			screen_no_games(k);
			EndFrame();
			if (k & NXB_MINUS) break;
			continue;
		}
		bool editing = S.redit >= 0 || S.sedit >= 0;
		if (!editing && (k & (NXB_L | NXB_R))) { S.tab = (S.tab + ((k & NXB_L) ? 2 : 1)) % 3; k = 0; }
		if (!editing && (k & NXB_MINUS)) { EndFrame(); break; }

		bool go = false;
		if (S.tab == TAB_RECENT) go = screen_recent(k, args);
		else if (S.tab == TAB_PLAY) go = S.step == 0 ? screen_games(k, args) : screen_setup(k, args);
		else screen_options(k);

		if (!S.message.empty())
			Text(FONT_BODY, 26, 110, 900, Ellipsize(FONT_BODY, 26, S.message, 960), S.msgErr ? C_ERR : C_EMBER);
		EndFrame();
		if (go) { result = true; break; }
	}

	Shutdown();
	art = Art{};
	g_games.clear(); g_mods.clear();
	return result;
}
