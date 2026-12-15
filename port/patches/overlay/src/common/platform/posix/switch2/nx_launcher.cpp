// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_launcher.cpp - UZDoom launcher for Switch 2: dark, metal-themed menus drawn with nx_ui.
//
// The library on the SD card has three kinds of things:
//   games/   base games (IWADs): Doom, Doom II, Heretic...   (iwads/ still works)
//   levels/  campaigns and megawads: SIGIL, Eviternity, MyHouse...
//   mods/    gameplay: Brutal Doom, weapons, HUDs, music...
// PLAY picks a campaign (the base game is chosen for it), then the gameplay mods.
// Every combination that is played is kept in RECENT with its own saves and play time;
// X turns it into a named favorite. Drawn with nx_ui into a framebuffer before the engine starts.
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
#include "nx_wadinfo.h"
#include "nx_rerelease.h"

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
	int skill = 0;            // 0 = game default, 1..5 = -skill 0..4
	string map;               // +map
	bool fast = false, respawn = false, nomonsters = false;
	string extra;             // free text, passed as is
};

enum Where { W_GAMES, W_LEVELS, W_MODS };
const char *DIRS[] = { "games/", "levels/", "mods/" };

struct Item
{
	string name;              // file or folder name
	string dir;               // "games/", "iwads/", "levels/" or "mods/"
	string path;              // full path
	bool folder = false;
	nxwad::Info info;
	bool on = false;          // gameplay mod ticked in PLAY
	int thumbState = 0;       // 0 not loaded yet, 1 loaded, 2 no picture
	Image thumb;              // card-sized title picture
};

// A combination that was played (RECENT) or saved with a name (favorite).
struct Combo
{
	string name;              // also the name of its save folder
	string iwad;              // file name of the base game
	string campaign;          // levels/ item, empty for the base game alone
	vector<string> mods;      // gameplay mods in load order
	LaunchOptions opt;
	bool favorite = false;
};

struct Stats { long seconds = 0; long last = 0; };
// source: 0 = the launcher applies frame rate, TV resolution and gyro at every start; 1 = the game's own menu keeps them.
struct Global { int fps = 0, tvres = 0, gyro = 1, log = 1, source = 0, lang = NXL_AUTO; };
struct Move { string name, fromDir; Where to; };

vector<Item> g_games, g_levels, g_mods;
vector<Combo> g_combos;
vector<Move> g_moves;                 // suggested folder changes
std::set<string> g_keep;              // suggestions the user turned down ("mods/name")
std::map<string, Stats> g_stats;
Global g_global;
string g_lastGame;                    // base game used last time

bool ends_with(const string &s, const char *ext)
{
	size_t n = strlen(ext);
	return s.size() >= n && strcasecmp(s.c_str() + s.size() - n, ext) == 0;
}
bool loadable(const string &n)
{
	static const char *exts[] = { ".wad", ".pk3", ".pk7", ".zip", ".7z", ".deh", ".bex", ".ipk3", ".ipk7", ".iwad", ".pke", ".lmp" };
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

bool parse_opt(LaunchOptions &o, const string &k, const string &v)
{
	if (k == "skill") o.skill = atoi(v.c_str());
	else if (k == "map") o.map = v;
	else if (k == "fast") o.fast = v == "1";
	else if (k == "respawn") o.respawn = v == "1";
	else if (k == "nomonsters") o.nomonsters = v == "1";
	else if (k == "args") o.extra = v;
	else return false;
	return true;
}
void write_opt(FILE *f, const LaunchOptions &o)
{
	if (o.skill) fprintf(f, "skill=%d\n", o.skill);
	if (!o.map.empty()) fprintf(f, "map=%s\n", o.map.c_str());
	if (o.fast) fprintf(f, "fast=1\n");
	if (o.respawn) fprintf(f, "respawn=1\n");
	if (o.nomonsters) fprintf(f, "nomonsters=1\n");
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
	g_keep.clear();
	if (FILE *f = fopen((ROOT + "profiles/_launcher.txt").c_str(), "r"))
	{
		char line[1024];
		while (fgets(line, sizeof line, f))
		{
			string l = trim(line);
			if (l.compare(0, 5, "keep=") == 0) g_keep.insert(l.substr(5));
			else if (size_t eq = l.find('='); eq != string::npos && l[0] != '#') kv[l.substr(0, eq)] = l.substr(eq + 1);
		}
		fclose(f);
	}
	if (kv.count("fps")) g_global.fps = atoi(kv["fps"].c_str());
	if (kv.count("tvres")) g_global.tvres = atoi(kv["tvres"].c_str());
	if (kv.count("gyro")) g_global.gyro = atoi(kv["gyro"].c_str());
	g_global.source = kv.count("settings") && kv["settings"] == "game" ? 1 : 0;
	g_global.log = nxhal_log_level();
	g_global.lang = nxi18n_from_code(kv.count("lang") ? kv["lang"].c_str() : "auto");
	nxi18n_set(g_global.lang);
	apply_cjk_style();
	g_lastGame = kv["iwad"];
}
void save_global()
{
	if (FILE *f = fopen((ROOT + "profiles/_launcher.txt").c_str(), "w"))
	{
		fprintf(f, "# oUnZeDoom launcher settings\n# log: 0 off, 1 normal, 2 verbose\n"
			"# settings: launcher (fps, tvres and gyro below apply at every start) or game (the game's menu keeps them)\n"
			"# lang: auto (the console's language), en, es, fr, pt, de, it, ru, ja or zh\n"
			"settings=%s\nfps=%d\ntvres=%d\ngyro=%d\nlog=%d\nlang=%s\n",
			g_global.source ? "game" : "launcher", g_global.fps, g_global.tvres, g_global.gyro, g_global.log,
			nxi18n_code(g_global.lang));
		if (!g_lastGame.empty()) fprintf(f, "iwad=%s\n", g_lastGame.c_str());
		fprintf(f, "# files the launcher will not offer to move again\n");
		for (auto &k : g_keep) fprintf(f, "keep=%s\n", k.c_str());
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

Item *find_in(vector<Item> &v, const string &name)
{
	for (auto &i : v) if (strcasecmp(i.name.c_str(), name.c_str()) == 0) return &i;
	return nullptr;
}
Item *find_game(const string &n) { return find_in(g_games, n); }
Item *find_level(const string &n) { return find_in(g_levels, n); }
Item *find_mod(const string &n) { return find_in(g_mods, n); }

// The library is read once per start; every file is identified only once (profiles/_scan.txt).
void scan_library()
{
	nxwad::LoadCache(ROOT + "profiles/_scan.txt");
	mkdir((ROOT + "profiles/_thumbs").c_str(), 0777);
	nxwad::SetThumbDir(ROOT + "profiles/_thumbs/");
	g_games.clear(); g_levels.clear(); g_mods.clear(); g_moves.clear();
	nxrr::ClearPatches();

	struct Found { Item item; string from; };
	vector<Found> found;
	for (const char *dir : { "games/", "iwads/", "levels/", "mods/" })
		for (auto &n : list_dir(ROOT + dir))
		{
			Item it;
			it.name = n; it.dir = dir; it.path = ROOT + dir + n;
			it.folder = is_dir(it.path);
			if (!it.folder && !loadable(n)) continue;
			// Re-release support files: test maps and DOOM64.WAD are not listed; the community patches are added by
			// the launcher to the level packs that need them, so they are not in the mods list either.
			if (nxrr::IsHidden(n)) continue;
			if (!it.folder && nxrr::IsPatch(n)) { nxrr::AddPatch(n, it.path); continue; }
			// Files a base game loads by itself from its own folder: not a game, not a mod.
			if (!strcmp(dir, "games/") || !strcmp(dir, "iwads/"))
			{
				string low = n;
				for (auto &ch : low) ch = (char)tolower((unsigned char)ch);
				// voices.wad: Strife's voices. extras.wad, id24res.wad: what the 2024 re-release's games load beside them.
				if (low == "voices.wad" || low == "extras.wad" || low == "id24res.wad") continue;
			}
			found.push_back({ it, dir });
		}
	// Base games first: level packs borrow their palette for title pictures.
	std::stable_sort(found.begin(), found.end(), [](const Found &a, const Found &b) {
		auto rank = [](const string &d) { return d == "games/" || d == "iwads/" ? 0 : 1; };
		return rank(a.from) < rank(b.from);
	});
	for (auto &f : found)
	{
		Item &it = f.item;
		it.info = nxwad::Scan(it.path, it.folder);
		// The 2025 Heretic + Hexen files: level packs for their own base game, whatever their lumps suggest.
		if (const nxrr::Companion *cp = nxrr::Find(it.name))
		{
			it.info.kind = nxwad::K_MOD;
			it.info.game = cp->game;
			it.info.tc = false;
			if (!it.info.maps) it.info.maps = 1;
		}
		bool gamesDir = f.from == "games/" || f.from == "iwads/";
		Where where;
		if (it.info.kind == nxwad::K_IWAD) where = W_GAMES;
		else if (gamesDir) where = it.info.kind == nxwad::K_MOD ? (it.info.maps ? W_LEVELS : W_MODS) : W_GAMES;
		else where = f.from == "levels/" ? W_LEVELS : W_MODS;

		// Suggest the right folder, unless the user said no before.
		Where should = where;
		if (it.info.kind == nxwad::K_IWAD) should = W_GAMES;
		else if (it.info.kind == nxwad::K_MOD) should = it.info.maps ? W_LEVELS : W_MODS;
		bool inRight = (should == W_GAMES && gamesDir) || (should != W_GAMES && f.from == DIRS[should]);
		if (!inRight && !g_keep.count(f.from + it.name)) g_moves.push_back({ it.name, f.from, should });

		if (where == W_GAMES)
		{
			nxwad::RegisterIwad(it.path, it.info.game);
			g_games.push_back(it);
		}
		else (where == W_LEVELS ? g_levels : g_mods).push_back(it);
	}
	nxwad::SaveCache(ROOT + "profiles/_scan.txt");
}

string move_files(bool *err)
{
	int moved = 0;
	string failed;
	for (auto &m : g_moves)
	{
		string from = ROOT + m.fromDir + m.name, to = ROOT + DIRS[m.to] + m.name;
		if (exists(to) || rename(from.c_str(), to.c_str()) != 0) failed += m.name + "  ";
		else moved++;
	}
	*err = !failed.empty();
	if (!failed.empty()) return F("Could not move (a file with that name exists?): {0}", { failed });
	return N("Moved {0} file|Moved {0} files", moved);
}

// ----------------------------------------------------------------- names and compatibility

// The game something needs, by name ("Doom" for one made for any Doom game).
string need_name(nxwad::Game g) { return g == nxwad::G_DOOM_ANY ? "Doom" : nxwad::Needs(g); }
string game_short(const Item &g) { return g.info.title.empty() ? strip_ext(g.name) : g.info.title; }
string game_full(const Item &g) { return g.info.title.empty() ? g.name : g.info.title + " (" + g.name + ")"; }
string level_title(const Item &l)
{
	if (const nxrr::Companion *cp = nxrr::Find(l.name)) return T(cp->title);
	return strip_ext(l.name);
}
nxwad::Game game_of_iwad(const string &file) { Item *g = find_game(file); return g ? g->info.game : nxwad::G_UNKNOWN; }
nxwad::Game game_of_mod(const string &name) { Item *m = find_mod(name); return m ? m->info.game : nxwad::G_UNKNOWN; }
bool mismatch(nxwad::Game what, const string &iwad) { return nxwad::Compat(what, game_of_iwad(iwad)) == 1; }

string combo_campaign_title(const Combo &c)
{
	if (!c.campaign.empty()) return strip_ext(c.campaign);
	Item *g = find_game(c.iwad);
	return g ? game_short(*g) : strip_ext(c.iwad);
}

// "SIGIL is made for The Ultimate Doom, not for Doom II" (+ how many more)
string mismatch_text(const Combo &c)
{
	vector<std::pair<string, nxwad::Game>> parts;
	if (Item *l = find_level(c.campaign)) parts.push_back({ level_title(*l), l->info.game });
	for (auto &m : c.mods) parts.push_back({ strip_ext(m), game_of_mod(m) });
	string first;
	int count = 0;
	nxwad::Game need = nxwad::G_UNKNOWN;
	for (auto &p : parts)
		if (mismatch(p.second, c.iwad) && !count++) { first = p.first; need = p.second; }
	if (!count) return "";
	Item *g = find_game(c.iwad);
	string game = g ? game_short(*g) : c.iwad;
	if (count == 1) return F("{0} is made for {1}, not for {2}", { first, need_name(need), game });
	return N("{1} and {0} other are made for {2}, not for {3}|{1} and {0} others are made for {2}, not for {3}", count - 1,
		{ first, need_name(need), game });
}

// Total conversions bring their own weapons and monsters: gameplay mods tend to break them.
string tc_text(const Combo &c)
{
	Item *l = find_level(c.campaign);
	if (!l || !l->info.tc || c.mods.empty()) return "";
	return F("{0} has its own weapons and monsters: gameplay mods may break it", { level_title(*l) });
}

// Best base game for a level pack: the one used last with it, else the original game.
int preference(const Item &g)
{
	const string &t = g.info.title;
	if (t.compare(0, 8, "Freedoom") == 0 || t == "FreeDM") return 2;
	if (t.compare(0, 10, "Final Doom") == 0) return 1;
	return t.empty() ? 3 : 0;
}

// ----------------------------------------------------------------- store editions (nx_rerelease)

// A file in the folder of the base game (games/ or the older iwads/), whatever its letter case.
bool beside_game(const Combo &c, const char *file)
{
	Item *g = find_game(c.iwad);
	string dir = g ? g->path.substr(0, g->path.rfind('/') + 1) : ROOT + "games/";
	for (auto &n : list_dir(dir)) if (strcasecmp(n.c_str(), file) == 0) return true;
	return false;
}

// What a re-release still needs before it can start, or "".
string rerelease_check(const Combo &c)
{
	if (Item *l = find_level(c.campaign))
		if (const nxrr::Companion *cp = nxrr::Find(l->name))
		{
			string miss;
			nxrr::PatchFiles(*cp, &miss);
			for (size_t p; (p = miss.find(" | ")) != string::npos;) miss.replace(p, 3, " / ");
			if (!miss.empty()) return F("{0} needs the community patch {1} in mods/ (see SD-GUIDE.txt)", { T(cp->title), miss });
		}
	if (nxrr::IsDoom64CE(c.iwad) && !beside_game(c, "doom64.iwad") && !beside_game(c, "doom64.wad"))
		return T("Doom 64 CE needs DOOM64.WAD in games/, patched by the Doom 64 CE installer on a PC (see SD-GUIDE.txt)");
	Item *g = find_game(c.iwad);
	if (g && g->info.title == "Strife: Veteran Edition" && !beside_game(c, "strife1.wad"))
		return T("Strife: Veteran Edition also needs strife1.wad and voices.wad in games/");
	return "";
}

// ----------------------------------------------------------------- combinations

bool same_combo(const Combo &a, const Combo &b)
{
	if (strcasecmp(a.iwad.c_str(), b.iwad.c_str()) || strcasecmp(a.campaign.c_str(), b.campaign.c_str()) || a.mods.size() != b.mods.size())
		return false;
	for (size_t i = 0; i < a.mods.size(); i++) if (strcasecmp(a.mods[i].c_str(), b.mods[i].c_str())) return false;
	return true;
}

long last_played(const Combo &c) { auto it = g_stats.find(c.name); return it == g_stats.end() ? 0 : it->second.last; }
long play_time(const Combo &c) { auto it = g_stats.find(c.name); return it == g_stats.end() ? 0 : it->second.seconds; }

void save_combo(const Combo &c)
{
	FILE *f = fopen((ROOT + "profiles/" + safe_name(c.name) + ".txt").c_str(), "w");
	if (!f) return;
	fprintf(f, "# oUnZeDoom: one combination, its saves are in saves/%s/\n", safe_name(c.name).c_str());
	fprintf(f, "iwad=%s\n", c.iwad.c_str());
	if (!c.campaign.empty()) fprintf(f, "campaign=%s\n", c.campaign.c_str());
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
		vector<string> mods;
		load_kv(ROOT + "profiles/" + n, kv, &mods);
		c.iwad = kv["iwad"];
		c.campaign = kv["campaign"];
		// Profiles from earlier versions had no favorite flag: they were named by hand.
		c.favorite = kv.count("favorite") ? kv["favorite"] == "1" : true;
		for (auto &e : kv) parse_opt(c.opt, e.first, e.second);
		for (auto &m : mods)
		{
			// Earlier versions listed level packs as mods: the first one becomes the campaign.
			if (c.campaign.empty() && find_level(m) && !find_mod(m)) c.campaign = m;
			else c.mods.push_back(m);
		}
		g_combos.push_back(c);
	}
	load_stats();
	// Favorites first, then the most recently played.
	std::stable_sort(g_combos.begin(), g_combos.end(), [](const Combo &a, const Combo &b) {
		if (a.favorite != b.favorite) return a.favorite;
		return last_played(a) > last_played(b);
	});
	// Keep the list short: 30 recent combinations besides the favorites (the files stay).
	int recent = 0;
	g_combos.erase(std::remove_if(g_combos.begin(), g_combos.end(), [&](const Combo &c) {
		return !c.favorite && ++recent > 30;
	}), g_combos.end());
}

string auto_name(const Combo &c)
{
	string n = combo_campaign_title(c);
	for (auto &m : c.mods) n += " + " + strip_ext(m);
	if (n.size() > 70) n = n.substr(0, 67) + "...";
	string clean;
	for (char ch : n) if (!strchr(":*?\"<>|/\\", ch)) clean += ch;   // "Freedoom: Phase 1" -> "Freedoom Phase 1"
	string base = safe_name(trim(clean)), name = base;
	for (int i = 2; ; i++)
	{
		bool taken = exists(ROOT + "profiles/" + name + ".txt") || exists(ROOT + "saves/" + name);
		for (auto &o : g_combos) if (strcasecmp(o.name.c_str(), name.c_str()) == 0) taken = true;
		if (!taken) return name;
		name = base + " (" + std::to_string(i) + ")";
	}
}

// Renames a combination together with its save folder and play time.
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

// Finds or creates the combination that is about to be played.
Combo &remember(const Combo &want, int editing)
{
	if (editing >= 0 && editing < int(g_combos.size()) && g_combos[editing].favorite)
	{
		Combo &f = g_combos[editing];
		f.iwad = want.iwad; f.campaign = want.campaign; f.mods = want.mods; f.opt = want.opt;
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
	for (auto &f : list_dir(ROOT + "saves/" + safe_name(combo))) if (ends_with(f, ".zds")) n++;
	return n;
}

vector<string> item_files(const Item &m)
{
	vector<string> files;
	if (!m.folder) { files.push_back(m.path); return files; }
	vector<string> order;
	if (FILE *f = fopen((m.path + "/load_order.txt").c_str(), "r"))
	{
		char line[1024];
		while (fgets(line, sizeof line, f)) { string l = trim(line); if (!l.empty() && l[0] != '#') order.push_back(l); }
		fclose(f);
	}
	else for (auto &n : list_dir(m.path)) if (loadable(n)) order.push_back(n);
	for (auto &n : order) files.push_back(m.path + "/" + n);
	return files;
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
	Item *g = find_game(c.iwad);
	if (!g) return F("Missing base game: {0}", { c.iwad });
	Item *l = nullptr;
	if (!c.campaign.empty() && !(l = find_level(c.campaign))) return F("Missing levels: {0}", { c.campaign });
	vector<Item *> mods;
	string missing;
	for (auto &m : c.mods) { Item *it = find_mod(m); if (it) mods.push_back(it); else missing += m + "  "; }
	if (!missing.empty()) return F("Missing mods: {0}", { missing });
	string rr = rerelease_check(c);
	if (!rr.empty()) return rr;
	// Base games that need another one beside them (Strife: Veteran Edition, Doom 64 CE, Deathkings) and the files
	// a base game loads by itself (voices.wad): the engine looks for them in DOOMWADDIR, the base game's folder.
	setenv("DOOMWADDIR", g->path.substr(0, g->path.rfind('/')).c_str(), 1);

	args.clear();
	args.push_back("-iwad"); args.push_back(g->path);
	// The levels load first and the gameplay mods after them, so the mods' changes win.
	if (l) for (auto &f : item_files(*l)) { args.push_back("-file"); args.push_back(f); }
	// The community patch a 2025 Heretic + Hexen level pack needs, right after it.
	if (l)
		if (const nxrr::Companion *cp = nxrr::Find(l->name))
			for (auto &p : nxrr::PatchFiles(*cp, nullptr)) { args.push_back("-file"); args.push_back(p); }
	for (auto *m : mods) for (auto &f : item_files(*m)) { args.push_back("-file"); args.push_back(f); }
	string sd = ROOT + "saves/" + safe_name(c.name) + "/";
	mkdir(sd.c_str(), 0777);
	args.push_back("-savedir"); args.push_back(sd);
	if (!exists(ROOT + "config/uzdoom.ini"))
	{
		const char *first[] = { "+freelook", "1", "+vid_preferbackend", "1", "+vid_vsync", "1",
			"+gl_texture_filter", "4", "+gl_texture_filter_anisotropic", "16" };
		for (const char *a : first) args.push_back(a);
	}
	char buf[16];
	// From the launcher: its values win at every start (a change in the game's menu lasts that session). From the
	// game: nothing is passed and the game's saved settings stand.
	if (g_global.source == 0)
	{
		snprintf(buf, sizeof buf, "%d", g_global.fps); args.push_back("+nx_fps"); args.push_back(buf);
		snprintf(buf, sizeof buf, "%d", g_global.tvres); args.push_back("+nx_tv_res"); args.push_back(buf);
		snprintf(buf, sizeof buf, "%d", g_global.gyro); args.push_back("+nx_gyro"); args.push_back(buf);
	}
	// Verbose logging also turns on the engine's developer messages (and back off otherwise).
	args.push_back("+developer"); args.push_back(g_global.log >= 2 ? "1" : "0");
	const LaunchOptions &o = c.opt;
	if (o.skill > 0) { snprintf(buf, sizeof buf, "%d", o.skill - 1); args.push_back("-skill"); args.push_back(buf); }
	if (!o.map.empty()) { args.push_back("+map"); args.push_back(o.map); }
	if (o.fast) args.push_back("-fast");
	if (o.respawn) args.push_back("-respawn");
	if (o.nomonsters) args.push_back("-nomonsters");
	split_args(o.extra, args);
	g_session = c.name;
	g_sessionStart = time(nullptr);
	g_lastGame = c.iwad;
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

const char *SKILLS[] = { "Game default", "I'm too young to die", "Hey, not too rough", "Hurt me plenty", "Ultra-Violence", "Nightmare!" };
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

string g_status, g_mode;   // "HANDHELD  .  60 fps", set by draw_frame

void draw_frame(int tab)
{
	Blit(art.bg, 0, 0);
	Blit(art.sigil, 40, 10);
	Blit(art.title, 170, 14);
	Text(FONT_TITLE, 26, 190, 150, T("F O R   S W I T C H   2"), C_EMBER);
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
	// The status goes at the right of the footer line; footer() draws it, as room allows.
	g_mode = T(nxhal_docked() ? "DOCKED" : "HANDHELD");
	g_status = g_mode + "  .  " + T(g_global.source ? "video set in game" : FPS[g_global.fps]);
}

void footer(const vector<std::pair<const char *, const char *>> &items)
{
	// Longer languages get a smaller font and tighter gaps, so that the hints stay on one line; when even that is not
	// enough, the status at the right gets shorter (only the console mode), then goes.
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

Color game_color(nxwad::Game g, int dim = 0)
{
	uint8_t r, gr, b;
	nxwad::GameColor(g, r, gr, b);
	if (dim) { r = uint8_t(r * 0.6f); gr = uint8_t(gr * 0.6f); b = uint8_t(b * 0.6f); }
	return Color{ r, gr, b, 255 };
}

// Game tag such as "DOOM II", right-aligned at xr. A mod made for another game gets "!" and a red frame.
void tag_chip(int xr, int y, nxwad::Game g, bool warn)
{
	string t = string(warn ? "! " : "") + T(nxwad::Tag(g));
	int w = TextWidth(FONT_TITLE, 18, t) + 24, x = xr - w;
	Color c = warn ? C_ERR : game_color(g);
	FillRect(x, y, w, 32, Color{24, 16, 14, 235});
	Line(x, y, x + w, y, 2, c);
	Line(x, y + 31, x + w, y + 31, 2, c);
	Line(x, y, x, y + 32, 2, c);
	Line(x + w - 1, y, x + w - 1, y + 32, 2, c);
	Text(FONT_TITLE, 18, x + 12, y + 5, t, c);
}

// A small framed label, right-aligned at xr.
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

// ----------------------------------------------------------------- title pictures

const int THUMB_W = 165, THUMB_H = 124;      // on cards (4:3)
const int BIG_W = 400, BIG_H = 300;          // in the side panel

// Scales a title picture into a 4:3 box: 320x200 Doom pictures fill it (as on a CRT),
// others keep their shape with dark bars.
Image scale_into(const vector<uint8_t> &src, int sw, int sh, bool doomAspect, int bw, int bh)
{
	Image im;
	im.w = bw; im.h = bh;
	im.px.assign(size_t(bw) * bh, 0xff0a0d10u);
	int dw = bw, dh = bh, ox = 0, oy = 0;
	if (!doomAspect)
	{
		float s = std::min(float(bw) / sw, float(bh) / sh);
		dw = std::max(1, int(sw * s)); dh = std::max(1, int(sh * s));
		ox = (bw - dw) / 2; oy = (bh - dh) / 2;
	}
	for (int y = 0; y < dh; y++)
	{
		float fy = (y + 0.5f) * sh / dh - 0.5f;
		int y0 = std::max(0, std::min(sh - 1, int(fy))), y1 = std::min(sh - 1, y0 + 1);
		float wy = std::max(0.f, std::min(1.f, fy - y0));
		for (int x = 0; x < dw; x++)
		{
			float fx = (x + 0.5f) * sw / dw - 0.5f;
			int x0 = std::max(0, std::min(sw - 1, int(fx))), x1 = std::min(sw - 1, x0 + 1);
			float wx = std::max(0.f, std::min(1.f, fx - x0));
			uint32_t out = 0xff000000u;
			for (int c = 0; c < 3; c++)
			{
				auto at = [&](int xx, int yy) { return float(src[(size_t(yy) * sw + xx) * 4 + c]); };
				float v = (at(x0, y0) * (1 - wx) + at(x1, y0) * wx) * (1 - wy) + (at(x0, y1) * (1 - wx) + at(x1, y1) * wx) * wy;
				out |= uint32_t(std::max(0.f, std::min(255.f, v + 0.5f))) << (c * 8);
			}
			im.px[size_t(oy + y) * bw + ox + x] = out;
		}
	}
	return im;
}

bool load_thumb(Item &it, int bw, int bh, Image &out)
{
	vector<uint8_t> rgba;
	int w, h;
	bool doomAspect;
	if (!it.info.thumb || !nxwad::LoadThumb(it.path, rgba, w, h, doomAspect)) return false;
	out = scale_into(rgba, w, h, doomAspect, bw, bh);
	return true;
}

// A frame in the game's colour with the picture, or the game's tag when there is none.
void draw_thumb(Item *it, int x, int y, bool big)
{
	int w = big ? BIG_W : THUMB_W, h = big ? BIG_H : THUMB_H;
	nxwad::Game g = it ? it->info.game : nxwad::G_UNKNOWN;
	Color c = game_color(g);
	static Image s_big;
	static string s_bigKey;
	const Image *img = nullptr;
	if (it && big)
	{
		if (s_bigKey != it->path) { s_bigKey = it->path; if (!load_thumb(*it, BIG_W, BIG_H, s_big)) s_big = Image{}; }
		if (s_big.ok()) img = &s_big;
	}
	else if (it)
	{
		if (it->thumbState == 0) it->thumbState = load_thumb(*it, THUMB_W, THUMB_H, it->thumb) ? 1 : 2;
		if (it->thumbState == 1) img = &it->thumb;
	}
	FillRect(x - 3, y - 3, w + 6, h + 6, c);
	if (img) Blit(*img, x, y);
	else
	{
		FillRect(x, y, w, h, Color{18, 12, 10, 255});
		const char *t = T(nxwad::Tag(g));
		int size = big ? 40 : 22;
		Text(FONT_TITLE, size, x + (w - TextWidth(FONT_TITLE, size, t)) / 2, y + h / 2 - size * 2 / 3, t, c);
	}
}

// Gameplay mods as small chips, framed in the colour of the game each one is made for.
int chips(int x, int y, const string &iwad, const vector<string> &mods, bool sel, int maxx)
{
	if (mods.empty())
		return Text(FONT_BODY, 22, x, y + 4, T("no mods"), C_DIM);
	int x0 = x;
	for (size_t i = 0; i < mods.size(); i++)
	{
		bool warn = mismatch(game_of_mod(mods[i]), iwad);
		string m = (warn ? "! " : "") + strip_ext(mods[i]);
		int w = TextWidth(FONT_MONO, 22, m);
		if (x + w + 26 > maxx)
		{
			char more[16]; snprintf(more, sizeof more, "+%d", int(mods.size() - i));
			Text(FONT_MONO, 22, x, y + 3, more, sel ? C_CHIP_SEL : C_CHIP);
			return x - x0;
		}
		Color frame = warn ? C_ERR : game_color(game_of_mod(mods[i]), !sel);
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

// Lines break at spaces, and between any two Chinese or Japanese letters (they have no spaces), but not before the
// punctuation that must stay with the letter before it. Returns how many lines the text needs; draw = false only counts.
int wrap_text(FontId f, int size, int x, int y, int maxw, int lineh, const string &text, Color c, int maxLines = 4, bool draw = true)
{
	struct Word { string s; bool space; };   // space: a space comes before it
	vector<Word> words;
	auto closing = [](uint32_t cp) {   // 、。，．！？：；）」』ー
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

// The help texts: the biggest size at which the whole text fits in maxh.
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
	string flags;
	if (o.fast) flags += "-fast ";
	if (o.respawn) flags += "-respawn ";
	if (o.nomonsters) flags += "-nomonsters ";
	vector<Row> rows = {
		{ T("Skill"), T(SKILLS[o.skill]) },
		{ T("Start map"), o.map.empty() ? string(T("first map")) : o.map },
		{ T("Fast monsters"), T(o.fast ? "On" : "Off") },
		{ T("Respawn"), T(o.respawn ? "On" : "Off") },
		{ T("No monsters"), T(o.nomonsters ? "On" : "Off") },
		{ T("Extra arguments"), o.extra.empty() ? string(T("none")) : o.extra },
	};
	if (edit_row < 0)
	{
		// compact summary
		Text(FONT_BODY, FitSize(FONT_BODY, 26, rows[0].k, 206, 20), px + 44, py + 30, rows[0].k, C_DIM);
		Text(FONT_MONO, 26, px + 260, py + 30, Ellipsize(FONT_MONO, 26, rows[0].v, 380), C_VALUE);
		Text(FONT_BODY, FitSize(FONT_BODY, 26, rows[1].k, 206, 20), px + 44, py + 68, rows[1].k, C_DIM);
		Text(FONT_MONO, 26, px + 260, py + 68, Ellipsize(FONT_MONO, 26, rows[1].v, 380), C_VALUE);
		Text(FONT_BODY, FitSize(FONT_BODY, 26, T("Extra"), 206, 20), px + 44, py + 106, T("Extra"), C_DIM);
		string ex = trim(flags + o.extra);
		Text(FONT_MONO, 26, px + 260, py + 106, Ellipsize(FONT_MONO, 26, ex.empty() ? T("none") : ex, 380), C_VALUE);
		return;
	}
	for (int i = 0; i < int(rows.size()); i++)
	{
		int y = py + 34 + i * 46;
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

void edit_options(LaunchOptions &o, int row, uint32_t k)
{
	bool next = k & (NXB_RIGHT | NXB_A), prev = k & NXB_LEFT;
	switch (row)
	{
	case 0: if (next) o.skill = (o.skill + 1) % 6; if (prev) o.skill = (o.skill + 5) % 6; break;
	case 1: if (k & NXB_A) ask_text(o.map, "Start map", "E1M1, MAP01, or empty for the first map"); if (k & NXB_Y) o.map.clear(); break;
	case 2: if (next || prev) o.fast = !o.fast; break;
	case 3: if (next || prev) o.respawn = !o.respawn; break;
	case 4: if (next || prev) o.nomonsters = !o.nomonsters; break;
	case 5: if (k & NXB_A) ask_text(o.extra, "Extra arguments", "For example: +sv_cheats 1 -nomusic +set dmflags 4"); if (k & NXB_Y) o.extra.clear(); break;
	}
}



// ----------------------------------------------------------------- screens

struct Camp { bool base; int idx; };   // a campaign: a base game alone, or a level pack

struct State
{
	int tab = TAB_PLAY;
	int rcur = 0, rtop = 0, redit = -1;            // RECENT
	int step = 0;                                  // PLAY: 0 campaigns, 1 gameplay mods
	int pcur = 0, ptop = 0;
	int scur = 0, stop = 0, sedit = -1;
	vector<Camp> camps;
	Camp camp{ true, 0 };
	int game = 0;                                  // index in g_games
	LaunchOptions opt;
	bool filter = true;                            // only mods for the chosen base game
	int editing = -1;                              // combination being changed (RECENT, ZR)
	int orow = 0;                                  // OPTIONS
	string message;
	bool msgErr = false;                           // message in red
	bool armed = false;                            // warnings need a second press to play
	bool askMove = false;
} S;

const int PX = 1160, PY = 190;                     // side panel

Item &camp_item(const Camp &c) { return c.base ? g_games[c.idx] : g_levels[c.idx]; }
string camp_title(const Camp &c) { return c.base ? game_short(g_games[c.idx]) : level_title(g_levels[c.idx]); }

int group(nxwad::Game g)
{
	switch (g)
	{
	case nxwad::G_DOOM1: case nxwad::G_DOOM1_ULT: return 0;
	case nxwad::G_DOOM2: return 1;
	case nxwad::G_DOOM_ANY: return 2;
	case nxwad::G_HERETIC: return 3;
	case nxwad::G_HEXEN: return 4;
	case nxwad::G_STRIFE: return 5;
	case nxwad::G_CHEX: return 6;
	case nxwad::G_OTHER: return 7;
	default: return 8;
	}
}

// Campaigns grouped by game: each base game first, then its level packs.
void build_camps()
{
	S.camps.clear();
	for (int i = 0; i < int(g_games.size()); i++) S.camps.push_back({ true, i });
	for (int i = 0; i < int(g_levels.size()); i++) S.camps.push_back({ false, i });
	std::stable_sort(S.camps.begin(), S.camps.end(), [](const Camp &a, const Camp &b) {
		int ga = group(camp_item(a).info.game), gb = group(camp_item(b).info.game);
		if (ga != gb) return ga < gb;
		if (a.base != b.base) return a.base;
		if (a.base && preference(camp_item(a)) != preference(camp_item(b))) return preference(camp_item(a)) < preference(camp_item(b));
		return strcasecmp(camp_title(a).c_str(), camp_title(b).c_str()) < 0;
	});
}

bool combo_is_camp(const Combo &c, const Camp &k)
{
	if (k.base) return c.campaign.empty() && strcasecmp(c.iwad.c_str(), g_games[k.idx].name.c_str()) == 0;
	return strcasecmp(c.campaign.c_str(), g_levels[k.idx].name.c_str()) == 0;
}
const Combo *last_combo(const Camp &k)
{
	const Combo *best = nullptr;
	for (auto &c : g_combos)
		if (combo_is_camp(c, k) && (!best || last_played(c) > last_played(*best))) best = &c;
	return best;
}
int game_index(const string &file)
{
	for (int i = 0; i < int(g_games.size()); i++) if (strcasecmp(g_games[i].name.c_str(), file.c_str()) == 0) return i;
	return -1;
}

// The base game a level pack runs on: the one used with it before, else the best match.
int pick_game(const Camp &k, bool *found = nullptr)
{
	if (found) *found = true;
	if (k.base) return k.idx;
	if (const nxrr::Companion *cp = nxrr::Find(g_levels[k.idx].name))
	{
		int i = game_index(cp->base);
		if (i >= 0) return i;
	}
	nxwad::Game want = g_levels[k.idx].info.game;
	if (const Combo *c = last_combo(k))
	{
		int i = game_index(c->iwad);
		if (i >= 0 && nxwad::Compat(want, g_games[i].info.game) != 1) return i;
	}
	int best = -1, bestScore = 1000;
	for (int i = 0; i < int(g_games.size()); i++)
	{
		int cp = nxwad::Compat(want, g_games[i].info.game);
		if (cp == 1) continue;
		int score = (cp == 2 ? 10 : 0) + preference(g_games[i]) - (g_games[i].name == g_lastGame ? 1 : 0);
		if (score < bestScore) { bestScore = score; best = i; }
	}
	if (found) *found = best >= 0;
	return best >= 0 ? best : std::max(0, game_index(g_lastGame));
}

// Opens the gameplay step for a campaign, with the mods used with it last time.
void open_setup(const Camp &k, const Combo *from, int editing)
{
	S.camp = k; S.step = 1; S.scur = S.stop = 0; S.sedit = -1; S.editing = editing;
	const Combo *src = from ? from : last_combo(k);
	S.opt = src ? src->opt : LaunchOptions{};
	S.game = pick_game(k);
	if (from) { int gi = game_index(from->iwad); if (gi >= 0) S.game = gi; }
	vector<Item> ordered;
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
	c.iwad = g_games[S.game].name;
	if (!S.camp.base) c.campaign = g_levels[S.camp.idx].name;
	for (auto &m : g_mods) if (m.on) c.mods.push_back(m.name);
	c.opt = S.opt;
	return c;
}

string check_combo(const Combo &c)
{
	if (!find_game(c.iwad)) return F("Missing base game: {0}", { c.iwad });
	if (!c.campaign.empty() && !find_level(c.campaign)) return F("Missing levels: {0}", { c.campaign });
	string missing;
	for (auto &m : c.mods) if (!find_mod(m)) missing += m + "  ";
	if (!missing.empty()) return F("Missing mods: {0}", { missing });
	return rerelease_check(c);
}

// Plays a combination. A combination with warnings needs a second press.
bool play(const Combo &want, int editing, vector<string> &args, const char *again)
{
	string err = check_combo(want);
	if (!err.empty()) { S.message = err; S.msgErr = true; return false; }
	if (!mismatch_text(want).empty() && !S.armed)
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

// ----------------------------------------------------------------- folders screen

void screen_moves(uint32_t k)
{
	Blit(art.panel, 615, 190);
	Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 46, T("Let's tidy up your library"), 600, 30), 660, 222, T("Let's tidy up your library"), C_TITLE);
	Line(660, 300, 1260, 300, 2, C_LINE);
	static const char *why[] = { "is a base game: goes to games/", "has levels: goes to levels/", "is a gameplay mod: goes to mods/" };
	int y = 320;
	for (size_t i = 0; i < g_moves.size() && i < 8; i++)
	{
		const Move &m = g_moves[i];
		Text(FONT_MONO, 24, 660, y, Ellipsize(FONT_MONO, 24, m.fromDir + m.name, 600), C_VALUE);
		Text(FONT_BODY, 22, 680, y + 30, Ellipsize(FONT_BODY, 22, T(why[m.to]), 580), C_DIM);
		y += 62;
	}
	if (g_moves.size() > 8) Text(FONT_BODY, 22, 660, y, F("+ {0} more", { std::to_string(g_moves.size() - 8) }), C_DIM);
	Text(FONT_BODY, 22, 660, 806, Ellipsize(FONT_BODY, 22, T("B keeps them where they are; it won't ask again."), 600), C_DIM);
	Text(FONT_BODY, 24, 660, 836, Ellipsize(FONT_BODY, 24, T("A moves each one to its folder."), 600), C_TEXT);
	footer({ { "A", "Move them" }, { "B", "Leave them" } });
	if (k & NXB_A)
	{
		S.message = move_files(&S.msgErr);
		scan_library(); load_combos(); build_camps();
		S.askMove = false; S.step = 0; S.pcur = S.ptop = 0;
	}
	else if (k & NXB_B)
	{
		for (auto &m : g_moves) g_keep.insert(m.fromDir + m.name);
		save_global();
		S.askMove = false;
	}
}

void screen_no_games(uint32_t k)
{
	Blit(art.panel, 615, 220);
	Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 54, T("No base game found"), 600, 34), 660, 256, T("No base game found"), C_TITLE);
	int y = 350;
	for (const char *l : { "Copy your base games (IWADs) to", "sdmc:/switch/uzdoom/games/", "",
		"DOOM.WAD, DOOM2.WAD, PLUTONIA.WAD, TNT.WAD,", "HERETIC.WAD, HEXEN.WAD, freedoom1.wad...", "",
		"Level packs go in levels/, gameplay mods in mods/." })
	{ Text(FONT_BODY, FitSize(FONT_BODY, 28, T(l), 600, 20), 660, y, T(l), C_TEXT); y += 40; }
	footer({ { "Y", "Scan again" }, { "minus", "Exit" } });
	if (k & NXB_Y) { scan_library(); load_combos(); build_camps(); S.askMove = !g_moves.empty(); }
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
		if (k & NXB_UP) S.redit = (S.redit + 5) % 6;
		if (k & NXB_DOWN) S.redit = (S.redit + 1) % 6;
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
		if (k & NXB_ZR)
		{
			Camp kc{ true, std::max(0, game_index(c.iwad)) };
			if (!c.campaign.empty())
				for (int i = 0; i < int(g_levels.size()); i++) if (strcasecmp(g_levels[i].name.c_str(), c.campaign.c_str()) == 0) kc = { false, i };
			open_setup(kc, &c, S.rcur);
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
		Item *thumb = q.campaign.empty() ? find_game(q.iwad) : find_level(q.campaign);
		draw_thumb(thumb, 92, y + 8, false);
		int right = 1060;
		string t = fmt_time(play_time(q));
		Text(FONT_MONO, 22, right - TextWidth(FONT_MONO, 22, t), y + 18, t, Color{150, 130, 115, 255});
		int nameMax = 1060 - 280 - TextWidth(FONT_MONO, 22, t) - 20;
		if (q.favorite) label_chip(right, y + 48, T("FAVORITE"), Color{240, 200, 90, 255});
		Text(FONT_GOTHIC, 42, 280, y + 12, Ellipsize(FONT_GOTHIC, 42, q.name, nameMax), sel ? C_TITLE : Color{220, 210, 200, 255});
		nxwad::Game cg = thumb ? thumb->info.game : nxwad::G_UNKNOWN;
		bool cw = !q.campaign.empty() && thumb && mismatch(cg, q.iwad);
		int w = Text(FONT_BODY, 24, 282, y + 86, Ellipsize(FONT_BODY, 24, (cw ? "! " : "") + combo_campaign_title(q), 260),
			cw ? C_ERR : game_color(cg, !sel));
		chips(282 + w + 20, y + 84, q.iwad, q.mods, sel, 1060);
		y += 168;
	}
	list_position(S.rcur, n, 878);

	Blit(art.panel, PX, PY);
	Text(FONT_GOTHIC, 54, PX + 44, PY + 30, Ellipsize(FONT_GOTHIC, 54, c.name, 600), C_TITLE);
	Line(PX + 44, PY + 112, PX + 646, PY + 112, 2, C_LINE);
	if (S.redit < 0)
	{
		Item *g = find_game(c.iwad);
		Text(FONT_TITLE, 20, PX + 44, PY + 128, T("BASE GAME"), C_LABEL);
		Text(FONT_BODY, 26, PX + 44, PY + 152, Ellipsize(FONT_BODY, 26, g ? game_full(*g) : F("{0} (missing)", { c.iwad }), 600),
			g ? game_color(g->info.game) : C_ERR);
		Text(FONT_TITLE, 20, PX + 44, PY + 194, T("LEVELS"), C_LABEL);
		if (c.campaign.empty()) Text(FONT_BODY, 26, PX + 44, PY + 218, T("The base game's own"), C_DIM);
		else
		{
			Item *l = find_level(c.campaign);
			string t = !l ? F("{0} (missing)", { c.campaign }) : l->info.maps ? N("{1}  ({0} map)|{1}  ({0} maps)", l->info.maps, { level_title(*l) }) : level_title(*l);
			bool warn = !l || mismatch(l->info.game, c.iwad);
			Text(FONT_BODY, 26, PX + 44, PY + 218, Ellipsize(FONT_BODY, 26, t, 600), warn ? C_ERR : game_color(l->info.game));
		}
		Text(FONT_TITLE, 20, PX + 44, PY + 260, T("GAMEPLAY MODS"), C_LABEL);
		if (c.mods.empty()) Text(FONT_BODY, 26, PX + 44, PY + 286, Ellipsize(FONT_BODY, 26, T("None: the game as it was made"), 600), C_DIM);
		for (int j = 0; j < int(c.mods.size()) && j < 3; j++)
		{
			bool warn = mismatch(game_of_mod(c.mods[j]), c.iwad) || !find_mod(c.mods[j]);
			string t = (j == 2 && c.mods.size() > 3) ? F("+ {0} more", { std::to_string(c.mods.size() - 2) }) : c.mods[j];
			Text(FONT_TITLE, 24, PX + 44, PY + 286 + j * 36, std::to_string(j + 1), warn ? C_ERR : game_color(game_of_mod(c.mods[j])));
			Text(FONT_BODY, 26, PX + 80, PY + 286 + j * 36, Ellipsize(FONT_BODY, 26, t, 560), warn ? C_ERR : C_TEXT);
		}
		panel_options(PX, PY + 410, c.opt, -1);
		string sv = N("{0} saved game|{0} saved games", count_saves(c.name));
		Text(FONT_BODY, 22, PX + 646 - TextWidth(FONT_BODY, 22, sv), PY + 410, sv, C_DIM);
		play_slab(PX, PY, "PLAY");
		footer({ { "A", "Play" }, { "X", c.favorite ? "Unfavorite" : "Favorite" }, { "Y", "Launch options" },
			{ "ZR", "Change mods" }, { "minus", "Exit" } });
		bottom_warning(mismatch_text(c).empty() ? tc_text(c) : mismatch_text(c));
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

// ----------------------------------------------------------------- PLAY, step 1: campaign

bool screen_campaigns(uint32_t k, vector<string> &args)
{
	int n = int(S.camps.size());
	if (S.pcur >= n) S.pcur = n - 1;
	const Camp &cc = S.camps[S.pcur];
	if (k & NXB_UP) S.pcur = (S.pcur + n - 1) % n;
	if (k & NXB_DOWN) S.pcur = (S.pcur + 1) % n;
	if (k & NXB_A) { open_setup(S.camps[S.pcur], nullptr, -1); return false; }
	if (k & NXB_PLUS)
	{
		const Combo *last = last_combo(cc);
		Combo c;
		if (last) c = *last;
		else
		{
			c.iwad = g_games[pick_game(cc)].name;
			if (!cc.base) c.campaign = g_levels[cc.idx].name;
		}
		if (play(c, -1, args, "+")) return true;
	}
	if (S.pcur < S.ptop) S.ptop = S.pcur;
	if (S.pcur >= S.ptop + 4) S.ptop = S.pcur - 3;

	int y = 200;
	for (int i = S.ptop; i < n && i < S.ptop + 4; i++)
	{
		const Camp &c = S.camps[i];
		Item &it = camp_item(c);
		bool sel = i == S.pcur;
		card_back(y, sel);
		draw_thumb(&it, 92, y + 8, false);
		tag_chip(1060, y + 14, it.info.game, false);
		Text(FONT_GOTHIC, 42, 280, y + 12, Ellipsize(FONT_GOTHIC, 42, camp_title(c), 600), sel ? C_TITLE : Color{220, 210, 200, 255});
		string line = c.base ? T("Base game") : it.info.game == nxwad::G_UNKNOWN ? T("For any game") : F("For {0}", { need_name(it.info.game) });
		if (it.info.maps) line += "  \xC2\xB7  " + N("{0} map|{0} maps", it.info.maps);
		if (it.info.tc) line += string("  \xC2\xB7  ") + T("total conversion");
		Text(FONT_BODY, 24, 282, y + 66, Ellipsize(FONT_BODY, 24, line, 770), game_color(it.info.game, !sel));
		const Combo *last = last_combo(c);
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

	Item &it = camp_item(cc);
	bool found;
	int gi = pick_game(cc, &found);
	Blit(art.panel, PX, PY);
	Text(FONT_GOTHIC, 50, PX + 44, PY + 30, Ellipsize(FONT_GOTHIC, 50, camp_title(cc), 600), C_TITLE);
	Line(PX + 44, PY + 104, PX + 646, PY + 104, 2, C_LINE);
	draw_thumb(&it, PX + 145, PY + 124, true);
	if (cc.base) Text(FONT_BODY, 24, PX + 44, PY + 440, Ellipsize(FONT_BODY, 24, F("Base game: {0}", { it.name }), 600), game_color(it.info.game));
	else if (found) Text(FONT_BODY, 24, PX + 44, PY + 440, Ellipsize(FONT_BODY, 24, F("Runs on {0}", { game_full(g_games[gi]) }), 600), game_color(g_games[gi].info.game));
	else Text(FONT_BODY, 24, PX + 44, PY + 440, Ellipsize(FONT_BODY, 24, F("Needs {0}: copy it to games/", { need_name(it.info.game) }), 600), C_ERR);
	if (it.info.tc)
		wrap_text(FONT_BODY, 22, PX + 44, PY + 476, 600, 28, T("Has its own weapons and monsters: gameplay mods may break it."), C_VALUE, 2);
	else if (const Combo *last = last_combo(cc); last && play_time(*last) > 0)
		Text(FONT_BODY, 22, PX + 44, PY + 476, Ellipsize(FONT_BODY, 22, F("Played {0} with the last setup", { fmt_time(play_time(*last)) }), 600), C_DIM);
	play_slab(PX, PY, "CHOOSE MODS");
	footer({ { "A", "Choose mods" }, { "plus", "Play now" }, { "minus", "Exit" } });
	return false;
}

// ----------------------------------------------------------------- PLAY, step 2: gameplay mods

bool screen_setup(uint32_t k, vector<string> &args)
{
	auto visible = [&]() {
		vector<int> v;
		nxwad::Game ig = g_games[S.game].info.game;
		for (int i = 0; i < int(g_mods.size()); i++)
			if (!S.filter || g_mods[i].on || nxwad::Compat(g_mods[i].info.game, ig) != 1) v.push_back(i);
		return v;
	};
	vector<int> vis = visible();
	int n = 1 + int(vis.size());
	if (S.sedit >= 0)
	{
		if (k & NXB_UP) S.sedit = (S.sedit + 5) % 6;
		if (k & NXB_DOWN) S.sedit = (S.sedit + 1) % 6;
		edit_options(S.opt, S.sedit, k);
		if (k & NXB_B) S.sedit = -1;
	}
	else
	{
		if (k & NXB_B) { S.step = 0; return false; }
		if (k & NXB_UP) S.scur = (S.scur + n - 1) % n;
		if (k & NXB_DOWN) S.scur = (S.scur + 1) % n;
		if (S.scur == 0 && (k & (NXB_LEFT | NXB_RIGHT | NXB_A)))
			S.game = (S.game + ((k & NXB_LEFT) ? int(g_games.size()) - 1 : 1)) % int(g_games.size());
		if (S.scur > 0 && (k & NXB_A)) g_mods[vis[S.scur - 1]].on = !g_mods[vis[S.scur - 1]].on;
		if (S.scur > 1 && (k & NXB_Y)) { std::swap(g_mods[vis[S.scur - 1]], g_mods[vis[S.scur - 2]]); S.scur--; }
		if (k & NXB_ZL) S.filter = !S.filter;
		if (k & NXB_ZR) S.sedit = 0;
	}
	vis = visible();
	n = 1 + int(vis.size());
	if (S.scur >= n) S.scur = n - 1;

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
				existing->iwad = want.iwad; existing->campaign = want.campaign; existing->mods = want.mods; existing->opt = want.opt;
				if (trim(name) != existing->name) rename_combo(*existing, name);
				existing->favorite = true;
				save_combo(*existing);
				S.message = F("Added to favorites: {0}", { existing->name });
			}
			load_combos();
			S.editing = -1;
		}
	}

	const int ROWS = 9;
	if (S.scur < S.stop) S.stop = S.scur;
	if (S.scur >= std::max(S.stop, 1) + ROWS) S.stop = S.scur - ROWS + 1;
	Item &g = g_games[S.game];
	nxwad::Game ig = g.info.game;
	Item *lvl = S.camp.base ? nullptr : &g_levels[S.camp.idx];

	{
		string pos = S.filter ? N("{1} of {0} mod|{1} of {0} mods", long(g_mods.size()), { std::to_string(vis.size()) })
			: N("{0} mod|{0} mods", long(vis.size()));
		Text(FONT_MONO, 22, 1080 - TextWidth(FONT_MONO, 22, pos), 150, pos, C_DIM);
	}
	int y = 196;
	if (S.scur == 0) Blit(art.row_sel, 30, y - 40); else Blit(art.row, 70, y);
	FillRect(72, y + 2, 6, 58, game_color(ig));
	Text(FONT_TITLE, FitSize(FONT_TITLE, 24, T("BASE GAME"), 190, 16), 100, y + 16, T("BASE GAME"), C_LABEL);
	Text(FONT_GOTHIC, 34, 300, y + 10, Ellipsize(FONT_GOTHIC, 34, "< " + game_full(g) + " >", 620), S.scur == 0 ? C_TITLE : C_TEXT);
	tag_chip(1080, y + 15, ig, lvl && mismatch(lvl->info.game, g.name));
	y += 82;
	if (g_mods.empty()) Text(FONT_BODY, 28, 110, y + 10, Ellipsize(FONT_BODY, 28, F("No gameplay mods in {0}", { "sdmc:/switch/uzdoom/mods/" }), 960), C_DIM);
	else if (vis.empty()) Text(FONT_BODY, 28, 110, y + 10, Ellipsize(FONT_BODY, 28, T("No mods for this game. ZL shows all of them."), 960), C_DIM);
	int shown = 0;
	for (int i = std::max(S.stop, 1); i < n && shown < ROWS; i++, shown++)
	{
		const Item &m = g_mods[vis[i - 1]];
		bool sel = i == S.scur;
		bool warn = nxwad::Compat(m.info.game, ig) == 1;
		if (sel) Blit(art.row_sel, 30, y - 40); else Blit(art.row, 70, y);
		FillRect(72, y + 2, 6, 58, warn ? C_ERR : game_color(m.info.game, !sel));
		Blit(m.on ? art.check1 : art.check0, 96, y + 11);
		Text(FONT_BODY, 30, 156, y + 10, Ellipsize(FONT_BODY, 30, m.name, 600), warn && !sel ? C_DIM : sel ? C_TITLE : C_TEXT);
		if (m.folder) Text(FONT_MONO, 20, 770, y + 18, T("folder"), C_DIM);
		tag_chip(1080, y + 15, m.info.game, warn);
		y += 68;
	}

	Blit(art.panel, PX, PY);
	Text(FONT_GOTHIC, 54, PX + 44, PY + 30, Ellipsize(FONT_GOTHIC, 54, lvl ? level_title(*lvl) : game_short(g), 600), C_TITLE);
	Line(PX + 44, PY + 112, PX + 646, PY + 112, 2, C_LINE);
	if (S.sedit < 0)
	{
		Text(FONT_TITLE, 20, PX + 44, PY + 132, T("LOAD ORDER"), C_LABEL);
		struct Row { string num, text; Color c; };
		vector<Row> rows;
		rows.push_back({ "", game_full(g), game_color(ig) });
		if (lvl) rows.push_back({ "", lvl->info.maps ? N("{1}  ({0} map)|{1}  ({0} maps)", lvl->info.maps, { level_title(*lvl) }) : level_title(*lvl),
			mismatch(lvl->info.game, g.name) ? C_ERR : game_color(lvl->info.game) });
		int num = 1;
		for (auto &m : g_mods)
			if (m.on) rows.push_back({ std::to_string(num++), m.name, nxwad::Compat(m.info.game, ig) == 1 ? C_ERR : C_TEXT });
		for (int j = 0; j < int(rows.size()) && j < 7; j++)
		{
			int yy = PY + 160 + j * 34;
			if (j == 6 && rows.size() > 7) { Text(FONT_BODY, 24, PX + 84, yy, F("+ {0} more", { std::to_string(rows.size() - 6) }), C_DIM); break; }
			if (!rows[j].num.empty()) Text(FONT_TITLE, 24, PX + 44, yy, rows[j].num, C_EMBER);
			Text(FONT_BODY, 26, rows[j].num.empty() ? PX + 44 : PX + 84, yy, Ellipsize(FONT_BODY, 26, rows[j].text, 560), rows[j].c);
		}
		panel_options(PX, PY + 410, S.opt, -1);
		play_slab(PX, PY, "PLAY");
		footer({ { "A", "Toggle" }, { "Y", "Move up" }, { "ZL", S.filter ? "Show all" : "This game only" },
			{ "ZR", "Options" }, { "X", "Favorite" }, { "plus", "Play" }, { "B", "Back" } });
		string w = mismatch_text(want);
		bottom_warning(w.empty() ? tc_text(want) : w);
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
			// Auto, then each language: the screens change at once, the game follows at its next start.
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
		// "Language" also in English, so that someone who picked a language they can't read finds the way back.
		{ nxi18n_lang() == NXL_EN ? string("Language") : string(T("Language")) + " / Language", lang,
			T("Auto follows the console's language. The game's own menus follow it too, unless you pick a language in the game's menu (Options > Miscellaneous > Language)."), false },
		{ T("Video and gyro"), T(SOURCES[g_global.source]), T(game
			? "The game keeps its own frame rate, TV resolution and gyro: change them in the game's menu (Options > Switch) and they stay. The launcher leaves them alone."
			: "The launcher sets the frame rate, TV resolution and gyro below at every start. A change in the game's menu lasts until you quit."), false },
		{ T("Frame rate"), game ? IN_GAME : T(FPS[g_global.fps]), T("120 fps uses the console screen's 120 Hz with VRR. 40/30 saves battery."), game },
		{ T("TV resolution"), game ? IN_GAME : T(TVRES[g_global.tvres]), T("Used when docked. 4K looks sharpest; 1440p or 1080p leaves room for heavy mods."), game },
		{ T("Gyro aiming"), game ? IN_GAME : T(GYRO[g_global.gyro]), T("Fine tune sensitivity in game: Options > Switch."), game },
		{ T("Logging"), T(LOGS[g_global.log]), T("Normal keeps uzdoom.log and uzdoom-err.log, plus the last three sessions in logs/. Verbose adds audio and engine detail for bug reports. Off writes nothing except a crash report, and takes effect the next time you open UZDoom."), false },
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
	Text(FONT_BODY, 22, PX + 44, PY + 500, Ellipsize(FONT_BODY, 22, T("UZDoom by the UZDoom Team (GPLv3). Logo CC BY-SA 4.0."), 600), C_DIM);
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
		// No graphics: play the most recent combination, or the first base game.
		nxhal_log("launcher: graphics failed, using the last combination\n");
		Shutdown();
		load_global(); scan_library(); load_combos();
		if (g_games.empty()) return false;
		Combo c;
		long best = -1;
		for (auto &o : g_combos) if (last_played(o) > best && check_combo(o).empty()) { best = last_played(o); c = o; }
		if (best < 0) { c = Combo{}; c.iwad = g_games[0].name; Combo &r = remember(c, -1); c = r; }
		return build_args(c, args).empty();
	}
	load_art();
	load_global();   // the language first
	// The first look at big files can take a moment; later starts use the cache.
	BeginFrame();
	draw_frame(TAB_PLAY);
	Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 46, T("Reading your games, levels and mods..."), 1700, 30), 110, 230, T("Reading your games, levels and mods..."), C_TITLE);
	EndFrame();
	S = State{};
	load_global();
	scan_library();
	load_combos();
	build_camps();
	S.tab = g_combos.empty() ? TAB_PLAY : TAB_RECENT;
	S.askMove = !g_moves.empty();

	bool result = false;
	while (nxhal_applet_loop())
	{
		uint32_t k = input.poll();
		BeginFrame();
		draw_frame(S.tab);
		if (k & (NXB_UP | NXB_DOWN | NXB_LEFT | NXB_RIGHT | NXB_L | NXB_R | NXB_X | NXB_Y | NXB_B | NXB_ZL | NXB_ZR))
			S.armed = false;
		if (k) { S.message.clear(); S.msgErr = false; }

		if (S.askMove) { screen_moves(k); EndFrame(); continue; }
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
		else if (S.tab == TAB_PLAY) go = S.step == 0 ? screen_campaigns(k, args) : screen_setup(k, args);
		else screen_options(k);

		if (!S.message.empty())
			Text(FONT_BODY, 26, 110, 900, Ellipsize(FONT_BODY, 26, S.message, 960), S.msgErr ? C_ERR : C_EMBER);
		EndFrame();
		if (go) { result = true; break; }
	}

	Shutdown();
	art = Art{};
	g_games.clear(); g_levels.clear(); g_mods.clear();
	return result;
}
