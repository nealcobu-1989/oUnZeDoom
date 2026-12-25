// libounze - the generic launcher. See ounze_launcher.h.
// Copyright (c) 2026 oUnZe contributors
// SPDX-License-Identifier: Zlib
#include <switch.h>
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
#include "ounze/ounze.h"
#include "ounze/ounze_i18n.h"
#include "ounze/ounze_launcher.h"
#include "ounze/ounze_registry.h"
#include "ounze/ounze_ui.h"

using std::string;
using std::vector;
using ounze::F;
using ounze::T;

namespace {

// ------------------------------------------------------------------ colours and layout

const ounze_color C_BG_TOP = { 26, 26, 34, 255 }, C_BG_BOTTOM = { 10, 10, 14, 255 };
const ounze_color C_TEXT = { 236, 236, 240, 255 }, C_DIM = { 150, 150, 160, 255 }, C_FAINT = { 95, 95, 105, 255 };
const ounze_color C_PANEL = { 255, 255, 255, 14 }, C_ROW = { 255, 255, 255, 8 }, C_ERR = { 255, 90, 80, 255 };
const int LIST_X = 80, LIST_W = 1100, LIST_Y = 200, ROW_H = 100, ROWS = 7;
const int PANEL_X = 1220, PANEL_W = 620, PANEL_Y = 200, PANEL_H = 730;

ounze_color g_accent = { 230, 120, 60, 255 };

ounze_color with_alpha(ounze_color c, uint8_t a) { c.a = a; return c; }
ounze_color from_rgb(uint32_t rgb) { return ounze_color{ uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb), 255 }; }

string ell(int font, int size, const string &s, int w)
{
	char buf[1024];
	return ounze_ui_ellipsize(font, size, s.c_str(), w, buf, sizeof buf);
}

// ------------------------------------------------------------------ small file helpers

string trim(string s)
{
	while (!s.empty() && strchr("\r\n \t", s.back())) s.pop_back();
	size_t i = 0;
	while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
	return s.substr(i);
}

bool is_dir(const string &p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }

string root_file(const char *rel) { char b[256]; return ounze_path(b, sizeof b, rel); }

string safe_name(const string &s)
{
	string o;
	for (char c : s) o += strchr("/\\:*?\"<>|\t", c) ? '_' : c;
	return o.empty() ? string("profile") : o;
}

// _launcher.txt as an ordered key=value list.
vector<std::pair<string, string>> load_kv(const string &file)
{
	vector<std::pair<string, string>> kv;
	FILE *f = fopen(file.c_str(), "r");
	if (!f) return kv;
	char line[1024];
	while (fgets(line, sizeof line, f))
	{
		string l = trim(line);
		size_t eq = l.find('=');
		if (l.empty() || l[0] == '#' || eq == string::npos) continue;
		kv.push_back({ trim(l.substr(0, eq)), trim(l.substr(eq + 1)) });
	}
	fclose(f);
	return kv;
}

string setting_str(const char *key, const string &def)
{
	for (auto &p : load_kv(root_file("profiles/_launcher.txt")))
		if (p.first == key) return p.second;
	return def;
}

void setting_put(const char *key, const string &value)
{
	auto kv = load_kv(root_file("profiles/_launcher.txt"));
	bool found = false;
	for (auto &p : kv)
		if (p.first == key) { p.second = value; found = true; }
	if (!found) kv.push_back({ key, value });
	FILE *f = fopen(root_file("profiles/_launcher.txt").c_str(), "w");
	if (!f) return;
	for (auto &p : kv) fprintf(f, "%s=%s\n", p.first.c_str(), p.second.c_str());
	fclose(f);
}

// ------------------------------------------------------------------ profiles

vector<ounze_profile> g_profiles;
string g_session;
time_t g_session_start;

void load_stats()
{
	auto kv = load_kv(root_file("profiles/_stats.txt"));
	for (auto &p : g_profiles)
		for (auto &s : kv)
			if (s.first == p.name)
			{
				p.seconds = atol(s.second.c_str());
				const char *comma = strchr(s.second.c_str(), ',');
				p.last = comma ? atol(comma + 1) : 0;
			}
}

void save_stat(const string &name, long add_seconds, long last)
{
	auto kv = load_kv(root_file("profiles/_stats.txt"));
	long secs = 0;
	for (auto &s : kv)
		if (s.first == name) secs = atol(s.second.c_str());
	string v = std::to_string(secs + add_seconds) + "," + std::to_string(last);
	bool found = false;
	for (auto &s : kv)
		if (s.first == name) { s.second = v; found = true; }
	if (!found) kv.push_back({ name, v });
	FILE *f = fopen(root_file("profiles/_stats.txt").c_str(), "w");
	if (!f) return;
	for (auto &s : kv) fprintf(f, "%s=%s\n", s.first.c_str(), s.second.c_str());
	fclose(f);
}

void load_profiles()
{
	g_profiles.clear();
	string dir = root_file("profiles/");
	DIR *d = opendir(dir.c_str());
	if (!d) return;
	while (dirent *e = readdir(d))
	{
		string n = e->d_name;
		if (n.size() < 5 || n[0] == '_' || n[0] == '.' || strcasecmp(n.c_str() + n.size() - 4, ".txt")) continue;
		ounze_profile p{};
		snprintf(p.name, sizeof p.name, "%s", n.substr(0, n.size() - 4).c_str());
		for (auto &kv : load_kv(dir + n))
		{
			if (kv.first == "game") snprintf(p.game, sizeof p.game, "%s", kv.second.c_str());
			else if (kv.first == "mod" && p.nmods < OUNZE_MAX_MODS) snprintf(p.mods[p.nmods++], sizeof p.mods[0], "%s", kv.second.c_str());
			else if (kv.first == "args") snprintf(p.args, sizeof p.args, "%s", kv.second.c_str());
			else if (kv.first == "favorite") p.favorite = kv.second == "1";
		}
		if (p.game[0]) g_profiles.push_back(p);
	}
	closedir(d);
	load_stats();
	std::stable_sort(g_profiles.begin(), g_profiles.end(), [](const ounze_profile &a, const ounze_profile &b) {
		if (a.favorite != b.favorite) return a.favorite;
		return a.last > b.last;
	});
}

void save_profile(const ounze_profile &p)
{
	FILE *f = fopen((root_file("profiles/") + safe_name(p.name) + ".txt").c_str(), "w");
	if (!f) return;
	fprintf(f, "game=%s\n", p.game);
	for (int i = 0; i < p.nmods; i++) fprintf(f, "mod=%s\n", p.mods[i]);
	if (p.args[0]) fprintf(f, "args=%s\n", p.args);
	if (p.favorite) fprintf(f, "favorite=1\n");
	fclose(f);
}

bool same_setup(const ounze_profile &a, const ounze_profile &b)
{
	if (strcmp(a.game, b.game) || a.nmods != b.nmods || strcmp(a.args, b.args)) return false;
	for (int i = 0; i < a.nmods; i++)
		if (strcmp(a.mods[i], b.mods[i])) return false;
	return true;
}

// ------------------------------------------------------------------ launcher state

const ounze_launcher *L;
vector<ounze_game> g_games;
vector<ounze_registry_entry> g_others;
vector<ounze_mod> g_mods;
vector<int> g_mod_order;     // indices into g_mods of the mods turned on, in load order

enum { TAB_RECENT, TAB_PLAY, TAB_OTHERS, TAB_OPTIONS, TAB_COUNT };
const char *const TAB_NAMES[TAB_COUNT] = { "RECENT", "PLAY", "OTHER GAMES", "OPTIONS" };

struct State
{
	int tab = TAB_PLAY;
	int cur[TAB_COUNT] = {}, top[TAB_COUNT] = {};
	bool in_mods = false;
	int game = -1;               // the game whose mods are shown
	int mcur = 0, mtop = 0;
	int confirm_delete = -1;
	string message;
	bool message_err = false;
} S;

const ounze_game *find_game(const char *id)
{
	for (auto &g : g_games)
		if (!strcmp(g.id, id)) return &g;
	return nullptr;
}

// ------------------------------------------------------------------ settings rows

struct Row { string key; string label, help; vector<string> values; int value; bool lang = false; };

const char *const FPS[] = { "60 fps", "120 fps (console screen)", "40 / 30 fps (battery)" };
const char *const TVRES[] = { "TV native (up to 4K)", "1440p", "1080p" };
const char *const GYRO[] = { "Off", "Always", "While holding ZL" };
const char *const LOGS[] = { "Off", "Normal", "Verbose (for bug reports)" };

vector<Row> option_rows()
{
	vector<Row> rows;
	Row lang;
	lang.key = "lang";
	lang.lang = true;
	lang.label = ounze_i18n_lang() == OUNZE_LANG_EN ? string("Language") : T("Language") + string(" / Language");
	lang.help = T("Auto follows the console's language.");
	lang.value = ounze_i18n_choice();
	rows.push_back(lang);
	auto add = [&](const char *key, const char *label, const char *help, const char *const *vals, int n, int def) {
		Row r;
		r.key = key;
		r.label = T(label);
		r.help = T(help);
		for (int i = 0; i < n; i++) r.values.push_back(T(vals[i]));
		r.value = ounze_setting(key, def);
		if (r.value < 0 || r.value >= n) r.value = def;
		rows.push_back(r);
	};
	if (!(L->flags & OUNZE_LAUNCHER_NO_VIDEO))
	{
		add("fps", "Frame rate", "120 fps uses the console screen's 120 Hz. 40/30 saves battery.", FPS, 3, 0);
#ifdef __SWITCH2__
		add("tvres", "TV resolution", "Used when docked. 1440p or 1080p leave room for heavy scenes.", TVRES, 3, 0);
#endif
	}
	if (!(L->flags & OUNZE_LAUNCHER_NO_GYRO))
		add("gyro", "Gyro aiming", "Aim by moving the console or the right Joy-Con.", GYRO, 3, 1);
	add("log", "Logging",
		"Normal keeps a log of this session and of the three before it. Verbose adds detail for bug reports. "
		"Off writes nothing except a crash report; it takes effect the next time you start.", LOGS, 3, 1);
	for (int i = 0; i < L->option_count; i++)
	{
		const ounze_option &o = L->options[i];
		add(o.key, o.label, o.help ? o.help : "", o.values, o.count, o.def);
	}
	return rows;
}

// ------------------------------------------------------------------ drawing

string g_status;

void draw_frame(bool tabs_active)
{
	ounze_ui_vgradient(0, 0, 1920, 1080, C_BG_TOP, C_BG_BOTTOM);
	ounze_ui_rect(0, 0, 1920, 6, g_accent);
	int size = ounze_ui_fit_size(OUNZE_FONT_TITLE, 64, L->title, 640, 36);
	ounze_ui_text(OUNZE_FONT_TITLE, size, 80, 40, L->title, C_TEXT);
	if (L->tagline) ounze_ui_text(OUNZE_FONT_BODY, 28, 82, 118, ounze_tr(L->tagline), g_accent);
	// Tabs, right-aligned, L and R badges around them.
	int widths[TAB_COUNT], total = 0, ts = 28;
	for (;; ts -= 2)
	{
		total = 0;
		for (int i = 0; i < TAB_COUNT; i++) total += (widths[i] = ounze_ui_text_width(OUNZE_FONT_TITLE, ts, T(TAB_NAMES[i])) + 48);
		if (total <= 1020 || ts <= 18) break;
	}
	int x = 1840 - total - 60;
	ounze_ui_button(OUNZE_B_L, x - 10 - 44, 68, 44);
	for (int i = 0; i < TAB_COUNT; i++)
	{
		bool on = i == S.tab;
		if (on) ounze_ui_rect(x, 60, widths[i], 60, with_alpha(g_accent, 60));
		if (on) ounze_ui_rect(x, 116, widths[i], 4, g_accent);
		ounze_ui_text(OUNZE_FONT_TITLE, ts, x + 24, 60 + (60 - ts) / 2 - 2, T(TAB_NAMES[i]),
			on ? C_TEXT : tabs_active ? C_DIM : C_FAINT);
		x += widths[i];
	}
	ounze_ui_button(OUNZE_B_R, x + 10, 68, 44);
	ounze_ui_rect(80, 168, 1760, 2, with_alpha(C_TEXT, 30));
	char fps[64];
	snprintf(fps, sizeof fps, "%s", T(FPS[std::max(0, std::min(2, ounze_setting("fps", 0)))]));
	g_status = string(T(ounze_docked() ? "DOCKED" : "HANDHELD")) +
		((L->flags & OUNZE_LAUNCHER_NO_VIDEO) ? string() : string("  \xC2\xB7  ") + fps);
}

void footer(const vector<std::pair<uint32_t, const char *>> &hints)
{
	ounze_ui_rect(80, 968, 1760, 2, with_alpha(C_TEXT, 30));
	int status_w = ounze_ui_text_width(OUNZE_FONT_MONO, 22, g_status.c_str());
	int size = 28, gap = 44;
	auto width = [&](int s, int g) {
		int w = 0;
		for (auto &h : hints) w += 40 + 10 + ounze_ui_text_width(OUNZE_FONT_BODY, s, T(h.second)) + g;
		return w;
	};
	bool show_status = true;
	while (width(size, gap) > 1760 - status_w - 40 && size > 20) { size -= 2; gap = std::max(24, gap - 6); }
	if (width(size, gap) > 1760 - status_w - 40) show_status = false;
	int x = 80;
	for (auto &h : hints)
	{
		x += ounze_ui_button(h.first, x, 990, 40) + 10;
		x += ounze_ui_text(OUNZE_FONT_BODY, size, x, 994 + (28 - size) / 2, T(h.second), C_TEXT) + gap;
	}
	if (show_status) ounze_ui_text(OUNZE_FONT_MONO, 22, 1840 - status_w, 998, g_status.c_str(), C_DIM);
}

void panel(const string &title, const string &body, const string &extra = string(), bool extra_err = false)
{
	ounze_ui_rect(PANEL_X, PANEL_Y, PANEL_W, PANEL_H, C_PANEL);
	ounze_ui_rect(PANEL_X, PANEL_Y, 4, PANEL_H, g_accent);
	int y = PANEL_Y + 30;
	if (!title.empty())
	{
		int lines = ounze_ui_wrap(OUNZE_FONT_TITLE, 40, PANEL_X + 40, y, PANEL_W - 80, 50, title.c_str(), C_TEXT, 3, true);
		y += lines * 50 + 20;
	}
	if (!extra.empty())
	{
		int lines = ounze_ui_wrap(OUNZE_FONT_BODY, 26, PANEL_X + 40, y, PANEL_W - 80, 36, extra.c_str(),
			extra_err ? C_ERR : g_accent, 4, true);
		y += lines * 36 + 20;
	}
	if (!body.empty())
	{
		int room = PANEL_Y + PANEL_H - 30 - y, size = 28;
		for (; size > 20; size -= 2)
			if (ounze_ui_wrap(OUNZE_FONT_BODY, size, 0, 0, PANEL_W - 80, size * 10 / 7, body.c_str(), C_TEXT, 99, false) *
					(size * 10 / 7) <= room) break;
		ounze_ui_wrap(OUNZE_FONT_BODY, size, PANEL_X + 40, y, PANEL_W - 80, size * 10 / 7, body.c_str(), C_DIM,
			std::max(1, room / (size * 10 / 7)), true);
	}
}

void list_row(int i, int top, bool sel, const string &title, const string &sub, ounze_color mark, bool err = false,
	const char *right = nullptr)
{
	int y = LIST_Y + (i - top) * ROW_H;
	ounze_ui_rect(LIST_X, y + 4, LIST_W, ROW_H - 8, sel ? with_alpha(g_accent, 70) : C_ROW);
	if (sel) ounze_ui_frame(LIST_X, y + 4, LIST_W, ROW_H - 8, 2, g_accent);
	ounze_ui_rect(LIST_X, y + 4, 6, ROW_H - 8, mark);
	int rw = right ? ounze_ui_text_width(OUNZE_FONT_BODY, 24, right) + 30 : 0;
	ounze_ui_text(OUNZE_FONT_TITLE, 36, LIST_X + 30, y + 12, ell(OUNZE_FONT_TITLE, 36, title, LIST_W - 60 - rw).c_str(),
		err ? C_ERR : C_TEXT);
	if (!sub.empty())
		ounze_ui_text(OUNZE_FONT_BODY, 24, LIST_X + 32, y + 58, ell(OUNZE_FONT_BODY, 24, sub, LIST_W - 64).c_str(),
			err ? C_ERR : C_DIM);
	if (right) ounze_ui_text(OUNZE_FONT_BODY, 24, LIST_X + LIST_W - rw, y + 18, right, C_DIM);
}

void scroll_marks(int cur, int top, int n)
{
	if (n <= ROWS) return;
	char b[32];
	snprintf(b, sizeof b, "%d / %d", cur + 1, n);
	ounze_ui_text(OUNZE_FONT_MONO, 22, LIST_X + LIST_W - ounze_ui_text_width(OUNZE_FONT_MONO, 22, b), LIST_Y - 32, b, C_DIM);
	(void)top;
}

void move_cursor(uint32_t k, int n, int &cur, int &top)
{
	if (n <= 0) { cur = top = 0; return; }
	if (k & OUNZE_B_UP) cur = (cur + n - 1) % n;
	if (k & OUNZE_B_DOWN) cur = (cur + 1) % n;
	if (k & OUNZE_B_ZL) cur = std::max(0, cur - ROWS);
	if (k & OUNZE_B_ZR) cur = std::min(n - 1, cur + ROWS);
	if (cur >= n) cur = n - 1;
	if (cur < top) top = cur;
	if (cur >= top + ROWS) top = cur - ROWS + 1;
}

string fmt_time(long s)
{
	if (s <= 0) return T("never played");
	if (s < 3600) return F("{0} min", { std::to_string((s + 59) / 60) });
	char m[8];
	snprintf(m, sizeof m, "%02ld", (s % 3600) / 60);
	return F("{0} h {1} min", { std::to_string(s / 3600), m });
}

string mods_text(const ounze_profile &p)
{
	string s;
	for (int i = 0; i < p.nmods; i++)
	{
		const char *m = strrchr(p.mods[i], '/');
		s += (i ? ", " : "") + string(m ? m + 1 : p.mods[i]);
	}
	return s;
}

// ------------------------------------------------------------------ starting

bool g_go;
ounze_launch *g_out;

bool start_profile(ounze_profile p)
{
	const ounze_game *g = find_game(p.game);
	if (!g) { S.message = F("Missing game: {0}", { p.game }); S.message_err = true; return false; }
	if (g->missing[0]) { S.message = g->missing; S.message_err = true; return false; }
	char args[2048] = "";
	const char *err = L->build_args ? L->build_args(L->user, &p, args, sizeof args) : nullptr;
	if (err) { S.message = err; S.message_err = true; return false; }
	// The same setup as a profile already there keeps that profile (its name, stats and favourite mark).
	bool found = false;
	for (auto &q : g_profiles)
		if (same_setup(q, p)) { p = q; found = true; break; }
	if (!found)
	{
		string name = g->title;
		for (int i = 0; i < p.nmods && i < 2; i++)
		{
			const char *m = strrchr(p.mods[i], '/');
			string base = m ? m + 1 : p.mods[i];
			size_t dot = base.rfind('.');
			name += " + " + (dot != string::npos && dot > 0 ? base.substr(0, dot) : base);
		}
		if (p.nmods > 2) name += " +" + std::to_string(p.nmods - 2);
		string unique = name;
		for (int n = 2; std::any_of(g_profiles.begin(), g_profiles.end(), [&](const ounze_profile &q) { return unique == q.name; }); n++)
			unique = name + " (" + std::to_string(n) + ")";
		snprintf(p.name, sizeof p.name, "%s", unique.c_str());
		save_profile(p);
	}
	g_out->action = OUNZE_LAUNCH_PLAY;
	g_out->profile = p;
	snprintf(g_out->args, sizeof g_out->args, "%s", args);
	g_session = p.name;
	g_session_start = time(nullptr);
	save_stat(p.name, 0, long(g_session_start));
	ounze_log("Launcher: %s (%s) %s\n", p.name, p.game, args);
	g_go = true;
	return true;
}

ounze_profile default_profile(const ounze_game &g)
{
	// The newest profile of this game, else the game with its required and default mods.
	for (auto &p : g_profiles)
		if (!strcmp(p.game, g.id)) return p;
	ounze_profile p{};
	snprintf(p.game, sizeof p.game, "%s", g.id);
	if (L->scan_mods)
	{
		vector<ounze_mod> mods(64);
		int n = L->scan_mods(L->user, &g, mods.data(), int(mods.size()));
		for (int i = 0; i < n && p.nmods < OUNZE_MAX_MODS; i++)
			if (mods[i].required || mods[i].on_by_default) snprintf(p.mods[p.nmods++], sizeof p.mods[0], "%s", mods[i].id);
	}
	return p;
}

// ------------------------------------------------------------------ screens

void screen_recent(uint32_t k)
{
	int n = int(g_profiles.size());
	int &cur = S.cur[TAB_RECENT], &top = S.top[TAB_RECENT];
	move_cursor(k, n, cur, top);
	if (!n)
	{
		ounze_ui_wrap(OUNZE_FONT_BODY, 34, LIST_X, LIST_Y + 20, LIST_W, 48,
			T("Nothing played yet. Pick a game in PLAY: every setup you start is kept here."), C_DIM, 6, true);
		footer({ { OUNZE_B_L, "Tabs" }, { OUNZE_B_MINUS, "Exit" } });
		return;
	}
	if (S.confirm_delete >= 0 && S.confirm_delete != cur) S.confirm_delete = -1;
	ounze_profile &p = g_profiles[size_t(cur)];
	if (k & OUNZE_B_A) { start_profile(p); return; }
	if (k & OUNZE_B_X)
	{
		char name[64];
		snprintf(name, sizeof name, "%s", p.name);
		if (ounze_ask_text(T("Name of this setup"), T("A favourite stays at the top of the list"), name, sizeof name) && name[0])
		{
			string old = root_file("profiles/") + safe_name(p.name) + ".txt";
			ounze_profile q = p;
			snprintf(q.name, sizeof q.name, "%s", safe_name(name).c_str());
			q.favorite = true;
			if (strcmp(q.name, p.name)) remove(old.c_str());
			save_profile(q);
			save_stat(q.name, p.seconds, p.last);
			load_profiles();
			return;
		}
	}
	if (k & OUNZE_B_PLUS)
	{
		char args[256];
		snprintf(args, sizeof args, "%s", p.args);
		if (ounze_ask_text(T("Extra arguments"), T("Passed to the engine as they are"), args, sizeof args))
		{
			snprintf(p.args, sizeof p.args, "%s", args);
			save_profile(p);
		}
	}
	if (k & OUNZE_B_Y)
	{
		if (S.confirm_delete == cur)
		{
			remove((root_file("profiles/") + safe_name(p.name) + ".txt").c_str());
			S.confirm_delete = -1;
			load_profiles();
			return;
		}
		S.confirm_delete = cur;
		S.message = T("Press Y again to delete this setup (its saves stay).");
	}
	for (int i = top; i < n && i < top + ROWS; i++)
	{
		const ounze_profile &q = g_profiles[size_t(i)];
		const ounze_game *g = find_game(q.game);
		string sub = (g ? string(g->title) : string(q.game)) + (q.nmods ? "  +  " + mods_text(q) : string());
		string right = fmt_time(q.seconds);
		list_row(i, top, i == cur, string(q.favorite ? "\xE2\x98\x85 " : "") + q.name, sub,
			g && g->color ? from_rgb(g->color) : g_accent, !g || g->missing[0], right.c_str());
	}
	scroll_marks(cur, top, n);
	const ounze_game *g = find_game(p.game);
	string body;
	if (p.nmods) body += T("Mods, in load order:") + string("\n") + mods_text(p) + "\n";
	if (p.args[0]) body += T("Extra arguments") + string(": ") + p.args + "\n";
	body += T("Play time") + string(": ") + fmt_time(p.seconds);
	string extra = !g ? F("Missing game: {0}", { p.game }) : string(g->missing);
	panel(p.name, body, extra, !extra.empty());
	footer({ { OUNZE_B_A, "Play" }, { OUNZE_B_X, "Name as favourite" }, { OUNZE_B_PLUS, "Arguments" },
		{ OUNZE_B_Y, "Delete" }, { OUNZE_B_L, "Tabs" }, { OUNZE_B_MINUS, "Exit" } });
}

void open_mods(int game)
{
	S.in_mods = true;
	S.game = game;
	S.mcur = S.mtop = 0;
	g_mods.assign(128, ounze_mod{});
	int n = L->scan_mods ? L->scan_mods(L->user, &g_games[size_t(game)], g_mods.data(), int(g_mods.size())) : 0;
	g_mods.resize(size_t(std::max(0, n)));
	g_mod_order.clear();
	// Start from the newest profile of this game, else the required and default mods.
	const ounze_profile *last = nullptr;
	for (auto &p : g_profiles)
		if (!strcmp(p.game, g_games[size_t(game)].id)) { last = &p; break; }
	for (size_t i = 0; i < g_mods.size(); i++)
	{
		bool on = g_mods[i].required || (!last && g_mods[i].on_by_default);
		for (int j = 0; last && j < last->nmods; j++)
			if (!strcmp(last->mods[j], g_mods[i].id)) on = true;
		if (on) g_mod_order.push_back(int(i));
	}
	if (last)   // keep the profile's order
		std::stable_sort(g_mod_order.begin(), g_mod_order.end(), [&](int a, int b) {
			auto pos = [&](int m) {
				for (int j = 0; j < last->nmods; j++)
					if (!strcmp(last->mods[j], g_mods[size_t(m)].id)) return j;
				return -1;
			};
			return pos(a) < pos(b);
		});
}

int order_of(int mod)
{
	for (size_t i = 0; i < g_mod_order.size(); i++)
		if (g_mod_order[i] == mod) return int(i);
	return -1;
}

void screen_mods(uint32_t k)
{
	const ounze_game &g = g_games[size_t(S.game)];
	int n = int(g_mods.size()) + 1;   // row 0: play
	move_cursor(k, n, S.mcur, S.mtop);
	if (k & OUNZE_B_B) { S.in_mods = false; return; }
	if (k & OUNZE_B_X)
	{
		char path[sizeof(ounze_mod::id)];
		string start = root_file(L->mods_folder ? L->mods_folder : "");
		if (ounze_browse(T("Add a mod from the SD card"), start.c_str(), L->mod_extensions, false, path, sizeof path))
		{
			ounze_mod m{};
			snprintf(m.id, sizeof m.id, "%s", path);
			const char *b = strrchr(path, '/');
			snprintf(m.title, sizeof m.title, "%.95s", b ? b + 1 : path);
			g_mods.push_back(m);
			g_mod_order.push_back(int(g_mods.size()) - 1);
		}
		return;
	}
	if (S.mcur == 0 && (k & OUNZE_B_A))
	{
		ounze_profile p{};
		snprintf(p.game, sizeof p.game, "%s", g.id);
		for (int m : g_mod_order)
			if (p.nmods < OUNZE_MAX_MODS) snprintf(p.mods[p.nmods++], sizeof p.mods[0], "%s", g_mods[size_t(m)].id);
		start_profile(p);
		return;
	}
	if (S.mcur > 0)
	{
		int m = S.mcur - 1;
		int at = order_of(m);
		if ((k & OUNZE_B_A) && !g_mods[size_t(m)].required)
		{
			if (at >= 0) g_mod_order.erase(g_mod_order.begin() + at);
			else g_mod_order.push_back(m);
		}
		if ((k & OUNZE_B_Y) && at > 0) std::swap(g_mod_order[size_t(at)], g_mod_order[size_t(at - 1)]);
	}
	for (int i = S.mtop; i < n && i < S.mtop + ROWS; i++)
	{
		if (i == 0)
		{
			string sub = g_mod_order.empty() ? string(T("No mods")) :
				ounze::N("{0} mod on|{0} mods on", long(g_mod_order.size()));
			list_row(0, S.mtop, S.mcur == 0, F("Play {0}", { g.title }), sub, g_accent, g.missing[0] != 0);
			continue;
		}
		const ounze_mod &m = g_mods[size_t(i - 1)];
		int at = order_of(i - 1);
		string mark = at >= 0 ? "[" + std::to_string(at + 1) + "] " : "[  ] ";
		list_row(i, S.mtop, i == S.mcur, mark + m.title, m.required ? string(T("Required by this game")) : string(m.detail),
			at >= 0 ? g_accent : C_FAINT, false);
	}
	scroll_marks(S.mcur, S.mtop, n);
	if (S.mcur == 0)
		panel(g.title, g.detail, g.missing[0] ? string(g.missing) : string(g.subtitle), g.missing[0] != 0);
	else
	{
		const ounze_mod &m = g_mods[size_t(S.mcur - 1)];
		panel(m.title, m.detail, m.required ? string(T("Required by this game")) : string(), false);
	}
	if (S.mcur == 0)
		footer({ { OUNZE_B_A, "Play" }, { OUNZE_B_X, "Add from SD" }, { OUNZE_B_B, "Back" } });
	else
		footer({ { OUNZE_B_A, "On / off" }, { OUNZE_B_Y, "Load earlier" }, { OUNZE_B_X, "Add from SD" }, { OUNZE_B_B, "Back" } });
}

void screen_play(uint32_t k)
{
	if (S.in_mods) { screen_mods(k); return; }
	int n = int(g_games.size());
	int &cur = S.cur[TAB_PLAY], &top = S.top[TAB_PLAY];
	move_cursor(k, n, cur, top);
	if (!n)
	{
		string where = ounze_root();
		ounze_ui_wrap(OUNZE_FONT_BODY, 34, LIST_X, LIST_Y + 20, LIST_W, 48,
			F("No games found. Copy your game files into {0} (see the README on the SD card).", { where }).c_str(), C_DIM, 8, true);
		footer({ { OUNZE_B_L, "Tabs" }, { OUNZE_B_MINUS, "Exit" } });
		return;
	}
	const ounze_game &g = g_games[size_t(cur)];
	if (k & OUNZE_B_A)
	{
		if (g.has_mods && L->scan_mods) { open_mods(cur); return; }
		start_profile(default_profile(g));
		return;
	}
	if ((k & OUNZE_B_Y) && !g.missing[0]) { start_profile(default_profile(g)); return; }
	for (int i = top; i < n && i < top + ROWS; i++)
	{
		const ounze_game &q = g_games[size_t(i)];
		list_row(i, top, i == cur, q.title, q.missing[0] ? string(q.missing) : string(q.subtitle),
			q.color ? from_rgb(q.color) : g_accent, q.missing[0] != 0);
	}
	scroll_marks(cur, top, n);
	panel(g.title, g.detail, g.missing[0] ? string(g.missing) : string(g.subtitle), g.missing[0] != 0);
	if (g.has_mods && L->scan_mods)
		footer({ { OUNZE_B_A, "Choose mods" }, { OUNZE_B_Y, "Play as last time" }, { OUNZE_B_L, "Tabs" }, { OUNZE_B_MINUS, "Exit" } });
	else
		footer({ { OUNZE_B_A, "Play" }, { OUNZE_B_L, "Tabs" }, { OUNZE_B_MINUS, "Exit" } });
}

void screen_others(uint32_t k)
{
	int n = int(g_others.size());
	int &cur = S.cur[TAB_OTHERS], &top = S.top[TAB_OTHERS];
	move_cursor(k, n, cur, top);
	if (!n)
	{
		ounze_ui_wrap(OUNZE_FONT_BODY, 34, LIST_X, LIST_Y + 20, LIST_W, 48,
			T("Games of the other oUnZe ports appear here once each port has been opened once."), C_DIM, 6, true);
		footer({ { OUNZE_B_L, "Tabs" }, { OUNZE_B_MINUS, "Exit" } });
		return;
	}
	const ounze_registry_entry &e = g_others[size_t(cur)];
	if (k & OUNZE_B_A)
	{
		char msg[512];
		int r = ounze_registry_start(&e, msg, sizeof msg);
		S.message = msg;
		S.message_err = r == OUNZE_REG_FAILED;
		if (r == OUNZE_REG_CHAINED) { g_out->action = OUNZE_LAUNCH_CHAINED; g_go = true; return; }
	}
	for (int i = top; i < n && i < top + ROWS; i++)
		list_row(i, top, i == cur, g_others[size_t(i)].game_title, g_others[size_t(i)].engine_title, C_DIM);
	scroll_marks(cur, top, n);
	string how = ounze_can_chain()
		? F("A starts {0}, which opens {1}. When you quit it, you come back here.", { e.engine_title, e.game_title })
		: F("This console's homebrew loader cannot start another program directly. A leaves a note for {0}: open it from the homebrew menu and it starts {1} at once.",
			{ e.engine_title, e.game_title });
	panel(e.game_title, how, e.engine_title);
	footer({ { OUNZE_B_A, "Start" }, { OUNZE_B_L, "Tabs" }, { OUNZE_B_MINUS, "Exit" } });
}

void screen_options(uint32_t k)
{
	vector<Row> rows = option_rows();
	int n = int(rows.size());
	int &cur = S.cur[TAB_OPTIONS], &top = S.top[TAB_OPTIONS];
	move_cursor(k, n, cur, top);
	int d = (k & (OUNZE_B_RIGHT | OUNZE_B_A)) ? 1 : (k & OUNZE_B_LEFT) ? -1 : 0;
	if (d)
	{
		Row &r = rows[size_t(cur)];
		if (r.lang)
		{
			int v = (ounze_i18n_choice() + 1 + d + OUNZE_LANG_COUNT + 1) % (OUNZE_LANG_COUNT + 1) - 1;   // auto, en, es...
			ounze_i18n_set(v);
			ounze_ui_set_language(ounze_i18n_lang());
			setting_put("lang", ounze_i18n_code(v));
		}
		else
		{
			int cnt = int(r.values.size());
			int v = (r.value + d + cnt) % cnt;
			ounze_setting_set(r.key.c_str(), v);
			if (r.key == "log") ounze_log_set_level(v);
		}
		rows = option_rows();
	}
	for (int i = top; i < n && i < top + ROWS; i++)
	{
		const Row &r = rows[size_t(i)];
		string v = r.lang ? (ounze_i18n_choice() == OUNZE_LANG_AUTO
			? F("Auto ({0})", { ounze_i18n_name(ounze_i18n_console()) }) : string(ounze_i18n_name(ounze_i18n_choice())))
			: r.values[size_t(r.value)];
		list_row(i, top, i == cur, r.label, "<  " + v + "  >", g_accent);
	}
	scroll_marks(cur, top, n);
	string credits = L->credits ? string(L->credits) + "\n\n" : string();
	credits += F("{0} port built on {1}, with libounze {2}.", { OUNZE_SYSTEM_NAME, T(OUNZE_SYSTEM_LIBS), OUNZE_VERSION });
	panel(rows[size_t(cur)].label, rows[size_t(cur)].help + "\n\n" + credits);
	footer({ { OUNZE_B_A, "Change" }, { OUNZE_B_L, "Tabs" }, { OUNZE_B_MINUS, "Exit" } });
}

void scan_all()
{
	g_games.assign(256, ounze_game{});
	int n = L->scan_games ? L->scan_games(L->user, g_games.data(), int(g_games.size())) : 0;
	g_games.resize(size_t(std::max(0, n)));
	vector<ounze_registry_game> reg;
	for (auto &g : g_games)
		if (!g.missing[0]) reg.push_back({ g.id, g.title });
	ounze_registry_publish(reg.data(), int(reg.size()));
	g_others.assign(256, ounze_registry_entry{});
	g_others.resize(size_t(std::max(0, ounze_registry_read(g_others.data(), int(g_others.size()), true))));
	load_profiles();
}

// "--ounze-game <id>" on the command line, or a pending start from another engine.
bool wanted_game(int argc, char **argv, char *id, size_t size)
{
	for (int i = 1; argv && i + 1 < argc; i++)
		if (!strcmp(argv[i], "--ounze-game")) { snprintf(id, size, "%s", argv[i + 1]); ounze_registry_take_pending(id, 0); return true; }
	return ounze_registry_take_pending(id, size);
}

} // namespace

extern "C" {

int ounze_setting(const char *key, int def)
{
	string v = setting_str(key, "");
	return v.empty() ? def : atoi(v.c_str());
}

void ounze_setting_set(const char *key, int value) { setting_put(key, std::to_string(value)); }

int ounze_split_args(char *line, char **argv, int max)
{
	int n = 0;
	char *p = line;
	while (p && *p && n < max - 1)
	{
		while (*p == ' ' || *p == '\t') p++;
		if (!*p) break;
		char *out = p;
		argv[n++] = p;
		bool quoted = false;
		while (*p && (quoted || (*p != ' ' && *p != '\t')))
		{
			if (*p == '"') { quoted = !quoted; p++; continue; }
			*out++ = *p++;
		}
		if (*p) p++;
		*out = 0;
	}
	if (n < max) argv[n] = nullptr;
	return n;
}

bool ounze_ask_text(const char *header, const char *guide, char *text, size_t size)
{
	SwkbdConfig kbd;
	char buf[512] = {};
	if (R_FAILED(swkbdCreate(&kbd, 0))) return false;
	swkbdConfigMakePresetDefault(&kbd);
	swkbdConfigSetHeaderText(&kbd, header);
	swkbdConfigSetGuideText(&kbd, guide);
	swkbdConfigSetInitialText(&kbd, text);
	swkbdConfigSetStringLenMax(&kbd, u32(std::min<size_t>(size - 1, sizeof buf - 1)));
	Result rc = swkbdShow(&kbd, buf, sizeof buf);
	swkbdClose(&kbd);
	if (R_FAILED(rc)) return false;
	snprintf(text, size, "%s", buf);
	return true;
}

bool ounze_browse(const char *title, const char *start_dir, const char *const *exts, bool want_folder, char *out, size_t size)
{
	string dir = start_dir && *start_dir ? start_dir : "sdmc:/";
	if (dir.back() != '/') dir += '/';
	while (!is_dir(dir) && dir.size() > 6)
	{
		dir.pop_back();
		dir = dir.substr(0, dir.rfind('/') + 1);
	}
	struct Entry { string name; bool folder; };
	vector<Entry> list;
	int cur = 0, top = 0;
	auto load = [&]() {
		list.clear();
		if (DIR *d = opendir(dir.c_str()))
		{
			while (dirent *e = readdir(d))
			{
				if (e->d_name[0] == '.') continue;
				bool folder = is_dir(dir + e->d_name);
				bool ok = folder || !exts;
				for (const char *const *x = exts; !ok && x && *x; x++)
				{
					size_t a = strlen(e->d_name), b = strlen(*x);
					ok = a >= b && !strcasecmp(e->d_name + a - b, *x);
				}
				if (ok) list.push_back({ e->d_name, folder });
			}
			closedir(d);
		}
		std::sort(list.begin(), list.end(), [](const Entry &a, const Entry &b) {
			if (a.folder != b.folder) return a.folder;
			return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
		});
		cur = top = 0;
	};
	load();
	while (ounze_applet_loop())
	{
		uint32_t k = ounze_pad_menu();
		int n = int(list.size());
		move_cursor(k, n, cur, top);
		if (k & OUNZE_B_B)
		{
			if (dir.size() <= 6) return false;   // "sdmc:/"
			dir.pop_back();
			dir = dir.substr(0, dir.rfind('/') + 1);
			load();
			continue;
		}
		if (k & OUNZE_B_MINUS) return false;
		if ((k & OUNZE_B_X) && want_folder) { snprintf(out, size, "%s", dir.c_str()); return true; }
		if ((k & OUNZE_B_A) && n)
		{
			const Entry &e = list[size_t(cur)];
			if (e.folder) { dir += e.name + "/"; load(); continue; }
			if (!want_folder) { snprintf(out, size, "%s%s", dir.c_str(), e.name.c_str()); return true; }
		}
		ounze_ui_begin();
		draw_frame(false);
		ounze_ui_text(OUNZE_FONT_TITLE, 34, LIST_X, LIST_Y - 20 - 34, ell(OUNZE_FONT_TITLE, 34, title, 1100).c_str(), g_accent);
		for (int i = top; i < n && i < top + ROWS; i++)
			list_row(i, top, i == cur, (list[size_t(i)].folder ? "\xE2\x96\xB8 " : "") + list[size_t(i)].name,
				list[size_t(i)].folder ? string(T("Folder")) : string(), list[size_t(i)].folder ? g_accent : C_DIM);
		if (!n) ounze_ui_text(OUNZE_FONT_BODY, 30, LIST_X, LIST_Y + 20, T("Empty folder"), C_DIM);
		panel(T("SD card"), dir);
		if (want_folder)
			footer({ { OUNZE_B_A, "Open" }, { OUNZE_B_X, "Choose this folder" }, { OUNZE_B_B, "Up" }, { OUNZE_B_MINUS, "Cancel" } });
		else
			footer({ { OUNZE_B_A, "Choose" }, { OUNZE_B_B, "Up" }, { OUNZE_B_MINUS, "Cancel" } });
		ounze_ui_end();
	}
	return false;
}

void ounze_launcher_session_end(void)
{
	if (g_session.empty()) return;
	time_t now = time(nullptr);
	save_stat(g_session, long(now - g_session_start), long(now));
	g_session.clear();
}

int ounze_launcher_run(const ounze_launcher *l, int argc, char **argv, ounze_launch *out)
{
	L = l;
	g_out = out;
	memset(out, 0, sizeof *out);
	out->action = OUNZE_LAUNCH_QUIT;
	g_go = false;
	S = State{};
	if (l->accent.a) g_accent = l->accent;
	ounze_input_init();
	ounze_i18n_set(ounze_i18n_from_code(setting_str("lang", "auto").c_str()));

	char wanted[64] = "";
	bool direct = wanted_game(argc, argv, wanted, sizeof wanted);
	bool ui = ounze_ui_init(l->ui);
	if (ui)
	{
		ounze_ui_begin();
		draw_frame(false);
		ounze_ui_text(OUNZE_FONT_TITLE, 40, LIST_X, LIST_Y + 20, T("Looking for games..."), C_TEXT);
		ounze_ui_end();
	}
	scan_all();
	if (direct)
	{
		const ounze_game *g = find_game(wanted);
		ounze_log("Launcher: start asked for %s (%s)\n", wanted, g ? "found" : "not found");
		if (g && start_profile(default_profile(*g))) { if (ui) ounze_ui_shutdown(); return out->action; }
		S.message = g ? S.message : F("Missing game: {0}", { wanted });
		S.message_err = true;
	}
	if (!ui)
	{
		// No screen: the most recent setup that can start.
		ounze_log("Launcher: no UI, starting the most recent setup\n");
		for (auto &p : g_profiles)
			if (start_profile(p)) return out->action;
		for (auto &g : g_games)
			if (!g.missing[0] && start_profile(default_profile(g))) return out->action;
		return out->action;
	}
	S.tab = g_profiles.empty() ? TAB_PLAY : TAB_RECENT;
	while (!g_go && ounze_applet_loop())
	{
		uint32_t k = ounze_pad_menu();
		if (k && !(k & OUNZE_B_Y)) { S.message.clear(); S.message_err = false; }
		if (!S.in_mods && (k & (OUNZE_B_L | OUNZE_B_R)))
		{
			S.tab = (S.tab + ((k & OUNZE_B_L) ? TAB_COUNT - 1 : 1)) % TAB_COUNT;
			S.confirm_delete = -1;
			k = 0;
		}
		if (!S.in_mods && (k & OUNZE_B_MINUS)) break;
		ounze_ui_begin();
		draw_frame(!S.in_mods);
		switch (S.tab)
		{
		case TAB_RECENT: screen_recent(k); break;
		case TAB_PLAY: screen_play(k); break;
		case TAB_OTHERS: screen_others(k); break;
		default: screen_options(k); break;
		}
		if (!S.message.empty())
			ounze_ui_text(OUNZE_FONT_BODY, 26, LIST_X, 930, ell(OUNZE_FONT_BODY, 26, S.message, LIST_W).c_str(),
				S.message_err ? C_ERR : g_accent);
		ounze_ui_end();
	}
	ounze_ui_shutdown();
	g_games.clear();
	g_mods.clear();
	return out->action;
}

} // extern "C"
