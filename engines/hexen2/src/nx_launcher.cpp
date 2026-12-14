// Copyright 2026 ounze-hexen2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_launcher.cpp - the front end of ounze-hexen2: Hexen II, Portal of Praevus, mods, a benchmark and the options.
// Draws with nx_ui (oUnZeDoom's software 2D renderer, FreeType fonts) into a 1920x1080 framebuffer, in the
// eleven languages of nx_i18n. Reads and writes sdmc:/switch/hexen2/launcher.cfg; args.txt holds the player's
// own engine arguments. Also offers to update CD copies (version 1.03) to 1.11 with uHexen2's h2patch.
#include <switch.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "nx_hal.h"
#include "nx_i18n.h"
#include "nx_ui.h"
#include "nx_h2.h"

using std::string;
using namespace nxui;
using nxi18n::T;
using nxi18n::F;

namespace {

const string BASE = "sdmc:/switch/hexen2";
const string CFG = NX_ROOT "launcher.cfg";
const string ASSETS = "romfs:/launcher/";

const Color C_TITLE{255, 232, 200, 255}, C_TEXT{235, 225, 215, 255}, C_DIM{170, 160, 150, 255},
	C_EMBER{255, 140, 70, 255}, C_VALUE{255, 210, 170, 255}, C_BAD{255, 110, 90, 255}, C_GOOD{170, 220, 140, 255};

struct Art { Image bg, row, row_sel, panel; std::map<string, Image> btn; } art;

enum Kind { K_BASE, K_PORTALS, K_MOD, K_BENCH, K_OPTIONS, K_QUIT };
struct Entry { Kind kind; string name; };

// The saved choices (launcher.cfg)
struct Settings
{
	int mode = 0, scale = NX_SCALE_SYSTEM, fps = 60, music = 1, gyro = 0, lang = NXL_AUTO, log = 1;
	string last;                              // the entry chosen last time
	std::map<string, int> mod_portals;        // per mod: 1 = with Portal of Praevus
} cfg;

bool FileExists(const string &p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode); }
bool DirExists(const string &p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }

void LoadSettings()
{
	FILE *f = fopen(CFG.c_str(), "r");
	if (!f) return;
	char line[300];
	while (fgets(line, sizeof line, f))
	{
		char *eq = strchr(line, '=');
		if (!eq) continue;
		*eq = 0;
		string k = line, v = eq + 1;
		while (!v.empty() && (v.back() == '\n' || v.back() == '\r')) v.pop_back();
		int n = atoi(v.c_str());
		if (k == "mode") cfg.mode = std::clamp(n, 0, NX_NUM_MODES - 1);
		else if (k == "scale") cfg.scale = n ? NX_SCALE_CPU : NX_SCALE_SYSTEM;
		else if (k == "fps") cfg.fps = (n == 30 || n == 40) ? n : 60;
		else if (k == "music") cfg.music = std::clamp(n, 0, 2);
		else if (k == "gyro") cfg.gyro = std::clamp(n, 0, 2);
		else if (k == "lang") cfg.lang = nxi18n_from_code(v.c_str());
		else if (k == "log") cfg.log = std::clamp(n, 0, 2);
		else if (k == "last") cfg.last = v;
		else if (k.rfind("portals:", 0) == 0) cfg.mod_portals[k.substr(8)] = n;
	}
	fclose(f);
}

void SaveSettings()
{
	FILE *f = fopen(CFG.c_str(), "w");
	if (!f) { nxhal_log("Launcher: cannot write %s\n", CFG.c_str()); return; }
	fprintf(f, "mode=%d\nscale=%d\nfps=%d\nmusic=%d\ngyro=%d\nlang=%s\nlog=%d\nlast=%s\n", cfg.mode, cfg.scale, cfg.fps,
		cfg.music, cfg.gyro, nxi18n_code(cfg.lang), cfg.log, cfg.last.c_str());
	for (auto &m : cfg.mod_portals) fprintf(f, "portals:%s=%d\n", m.first.c_str(), m.second);
	fclose(f);
}

string ReadArgs()
{
	string s;
	FILE *f = fopen(NX_ROOT "args.txt", "r");
	if (!f) return s;
	char buf[256];
	size_t n = fread(buf, 1, sizeof buf - 1, f);
	fclose(f);
	buf[n] = 0;
	s = buf;
	for (char &c : s) if (c == '\n' || c == '\r' || c == '\t') c = ' ';
	return s;
}

// Folders next to data1 that hold a game: progs.dat, a pak or a maps folder.
std::vector<string> FindMods()
{
	std::vector<string> mods;
	DIR *d = opendir(BASE.c_str());
	if (!d) return mods;
	static const char *const skip[] = { "data1", "portals", "logs", "music", "hw", "patchdat" };
	while (struct dirent *e = readdir(d))
	{
		string n = e->d_name;
		if (n.empty() || n[0] == '.') continue;
		bool skipped = false;
		for (const char *s : skip) if (!strcasecmp(n.c_str(), s)) skipped = true;
		if (skipped || n.size() >= 60) continue;
		string p = BASE + "/" + n;
		if (!DirExists(p)) continue;
		if (FileExists(p + "/progs.dat") || FileExists(p + "/pak0.pak") || FileExists(p + "/pak1.pak") ||
			FileExists(p + "/pak2.pak") || DirExists(p + "/maps"))
			mods.push_back(n);
	}
	closedir(d);
	std::sort(mods.begin(), mods.end());
	return mods;
}

// ---------------------------------------------------------------- drawing helpers

std::vector<string> Wrap(FontId f, int size, const string &s, int maxw)
{
	// Words split at spaces; a word wider than the line (Chinese, Japanese) splits at its letters.
	std::vector<string> lines;
	string line, word;
	auto flush_word = [&]() {
		if (word.empty()) return;
		string trial = line.empty() ? word : line + " " + word;
		if (TextWidth(f, size, trial) <= maxw) { line = trial; word.clear(); return; }
		if (!line.empty()) { lines.push_back(line); line.clear(); }
		if (TextWidth(f, size, word) <= maxw) { line = word; word.clear(); return; }
		string part;
		for (size_t i = 0; i < word.size();)
		{
			size_t n = 1;
			unsigned char c = word[i];
			if (c >= 0xf0) n = 4; else if (c >= 0xe0) n = 3; else if (c >= 0xc0) n = 2;
			string ch = word.substr(i, n);
			if (TextWidth(f, size, part + ch) > maxw && !part.empty()) { lines.push_back(part); part.clear(); }
			part += ch;
			i += n;
		}
		line = part;
		word.clear();
	};
	for (size_t i = 0; i <= s.size(); i++)
	{
		if (i == s.size() || s[i] == ' ') flush_word();
		else if (s[i] == '\n') { flush_word(); lines.push_back(line); line.clear(); }
		else word += s[i];
	}
	if (!line.empty()) lines.push_back(line);
	return lines;
}

int Paragraph(int x, int y, int w, const string &s, Color c, int size = 26)
{
	for (const string &l : Wrap(FONT_BODY, size, s, w)) { Text(FONT_BODY, size, x, y, l, c); y += size + 12; }
	return y;
}

void Hint(int &x, const char *btn, const string &label)
{
	auto it = art.btn.find(btn);
	if (it != art.btn.end() && it->second.ok()) { Blit(it->second, x, 990); x += it->second.w + 8; }
	x += Text(FONT_BODY, 26, x, 1002, label, C_TEXT) + 40;
}

string ModeName(int m)
{
	static const char *const names[NX_NUM_MODES] = { "640 × 360", "640 × 400", "960 × 540", "1280 × 720" };
	return names[m];
}

// ---------------------------------------------------------------- the launcher

struct Launcher
{
	std::vector<Entry> entries;
	int sel = 0, top = 0;
	bool options = false;
	int opt = 0;
	int pakver = 0;
	bool have_portals = false;
	string message;          // shown in the panel until the selection moves
	Color message_color = C_TEXT;

	void Build()
	{
		entries.clear();
		pakver = NX_PakVersion(BASE.c_str());
		have_portals = FileExists(BASE + "/portals/pak3.pak");
		entries.push_back({K_BASE, "Hexen II"});
		entries.push_back({K_PORTALS, "Portal of Praevus"});
		for (const string &m : FindMods()) entries.push_back({K_MOD, m});
		entries.push_back({K_BENCH, ""});
		entries.push_back({K_OPTIONS, ""});
		entries.push_back({K_QUIT, ""});
		sel = 0;
		for (size_t i = 0; i < entries.size(); i++) if (Key(entries[i]) == cfg.last) sel = int(i);
	}

	static string Key(const Entry &e)
	{
		switch (e.kind)
		{
		case K_BASE: return "base";
		case K_PORTALS: return "portals";
		case K_MOD: return "mod:" + e.name;
		default: return "";
		}
	}

	string Label(const Entry &e) const
	{
		switch (e.kind)
		{
		case K_BASE: return "Hexen II";
		case K_PORTALS: return "Portal of Praevus";
		case K_MOD: return e.name;
		case K_BENCH: return T("Benchmark");
		case K_OPTIONS: return T("Options");
		default: return T("Quit");
		}
	}

	bool ModPortals(const string &m) const
	{
		auto it = cfg.mod_portals.find(m);
		return have_portals && (it == cfg.mod_portals.end() ? false : it->second != 0);
	}

	// Why an entry cannot start, or "".
	string Blocker(const Entry &e) const
	{
		if (e.kind == K_OPTIONS || e.kind == K_QUIT) return "";
		if (pakver == 0) return F("Game files not found. Copy pak0.pak and pak1.pak from the data1 folder of your copy of Hexen II to {0}", {BASE + "/data1/"});
		if (pakver == 2) return T("Your game files are version 1.03, from the CD. Press X to update them to 1.11: it takes a minute or two.");
		if (e.kind == K_PORTALS && !have_portals) return F("Portal of Praevus not found. Copy pak3.pak from its CD to {0}", {BASE + "/portals/"});
		return "";
	}

	void DrawFrame()
	{
		BeginFrame();
		if (art.bg.ok()) Blit(art.bg, 0, 0); else FillRect(0, 0, 1920, 1080, Color{20, 14, 12, 255});
		Text(FONT_TITLE, 76, 80, 40, "HEXEN II", C_TITLE);
		Text(FONT_GOTHIC, 34, 84, 136, "Hammer of Thyrion", C_EMBER);
		string sys = string("ounze-hexen2 · ") + NX_SYSTEM_NAME;
		Text(FONT_MONO, 22, 1840 - TextWidth(FONT_MONO, 22, sys), 60, sys, C_DIM);

		if (options) DrawOptions(); else DrawList();

		// Bottom bar
		int x = 80;
		if (options)
		{
			Hint(x, "A", T("Change"));
			Hint(x, "B", T("Back"));
		}
		else
		{
			const Entry &e = entries[sel];
			Hint(x, "A", e.kind == K_QUIT ? T("Quit") : e.kind == K_OPTIONS ? T("Options") : T("Play"));
			if (e.kind == K_MOD && have_portals) Hint(x, "Y", T("Mission pack"));
			if (pakver == 2) Hint(x, "X", T("Update to 1.11"));
			Hint(x, "plus", T("Quit"));
		}
		EndFrame();
	}

	void DrawRow(int i, int y, const string &label, const string &tag, Color tagc)
	{
		bool s = i == (options ? opt : sel);
		if (s && art.row_sel.ok()) Blit(art.row_sel, 40, y - 40);
		else if (art.row.ok()) Blit(art.row, 80, y);
		else FillRect(80, y, 1030, 62, s ? Color{90, 50, 30, 220} : Color{40, 30, 26, 200});
		Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 32, label, 640, 20), 112, y + 10, label, s ? C_TITLE : C_TEXT);
		if (!tag.empty())
		{
			int size = FitSize(FONT_BODY, 26, tag, 360, 18);
			Text(FONT_BODY, size, 1080 - TextWidth(FONT_BODY, size, tag), y + 14, tag, tagc);
		}
	}

	void DrawList()
	{
		const int rows = 9, y0 = 230, step = 82;
		if (sel < top) top = sel;
		if (sel >= top + rows) top = sel - rows + 1;
		for (int i = top; i < int(entries.size()) && i < top + rows; i++)
		{
			const Entry &e = entries[i];
			string tag;
			Color tc = C_DIM;
			if (e.kind == K_MOD) tag = ModPortals(e.name) ? T("mod, with Portal of Praevus") : T("mod");
			if (!Blocker(e).empty() && e.kind != K_BENCH) { tag = e.kind == K_PORTALS && pakver == 1 ? T("not found") : T("not ready"); tc = C_BAD; }
			DrawRow(i, y0 + (i - top) * step, Label(e), tag, tc);
		}

		// The panel: what the selected entry does, and the state of the game files.
		const int px = 1170, py = 220, pw = 610;
		if (art.panel.ok()) Blit(art.panel, px - 40, py - 40);
		else FillRect(px - 20, py - 20, 650, 660, Color{30, 22, 20, 220});
		const Entry &e = entries[sel];
		Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 38, Label(e), pw, 22), px, py, Label(e), C_TITLE);
		int y = py + 70;
		string what;
		switch (e.kind)
		{
		case K_BASE: what = T("The original game: four continents of Thyrion, and Eidolon at the end."); break;
		case K_PORTALS: what = T("The mission pack: Praevus, the Demoness class and a new continent."); break;
		case K_MOD: what = ModPortals(e.name) ? T("A mod in its own folder next to data1. It runs on top of Portal of Praevus.")
			: T("A mod in its own folder next to data1. It runs on top of the original game."); break;
		case K_BENCH: what = T("Loads the first map and measures every render size with both kinds of scaling. The results go to hexen2.log."); break;
		case K_OPTIONS: what = T("Render size, scaling, frame rate, music, gyro aiming, language and the log."); break;
		default: what = T("Back to the homebrew menu."); break;
		}
		y = Paragraph(px, y, pw, what, C_TEXT) + 20;
		if (e.kind != K_OPTIONS && e.kind != K_QUIT)
		{
			string set = ModeName(cfg.mode) + " · " + (cfg.scale ? T("By the CPU") : T("By the system")) + " · " +
				std::to_string(cfg.fps) + " fps";
			y = Paragraph(px, y, pw, set, C_VALUE, 24) + 20;
		}
		string block = Blocker(e);
		if (!message.empty()) y = Paragraph(px, y, pw, message, message_color);
		else if (!block.empty()) y = Paragraph(px, y, pw, block, C_BAD);
		else if (pakver == 3) y = Paragraph(px, y, pw, T("The game files are not a version this port knows. They may still work."), C_DIM);
		else if (e.kind == K_BASE || e.kind == K_PORTALS) y = Paragraph(px, y, pw, T("The game files are version 1.11."), C_GOOD);
	}

	// ------------------------------------------------ options
	enum { O_MODE, O_SCALE, O_FPS, O_MUSIC, O_GYRO, O_LANG, O_LOG, O_COUNT };

	string OptLabel(int o) const
	{
		switch (o)
		{
		case O_MODE: return T("Render size");
		case O_SCALE: return T("Scaling");
		case O_FPS: return T("Frame rate");
		case O_MUSIC: return T("Music");
		case O_GYRO: return T("Gyro aiming");
		case O_LANG: return T("Language");
		default: return T("Log");
		}
	}

	string OptValue(int o) const
	{
		switch (o)
		{
		case O_MODE: return ModeName(cfg.mode);
		case O_SCALE: return cfg.scale ? T("By the CPU") : T("By the system");
		case O_FPS: return cfg.fps == 40 ? T("40 fps (30 on a TV)") : std::to_string(cfg.fps) + " fps";
		case O_MUSIC: return cfg.music == 2 ? T("MIDI names") : cfg.music == 1 ? T("CD tracks") : T("Off");
		case O_GYRO: return cfg.gyro == 2 ? T("While ZL is held") : cfg.gyro == 1 ? T("Always") : T("Off");
		case O_LANG: return cfg.lang == NXL_AUTO ? F("Automatic ({0})", {nxi18n_name(nxi18n_console())}) : nxi18n_name(cfg.lang);
		default: return cfg.log == 2 ? T("Verbose") : cfg.log == 1 ? T("Normal") : T("Off");
		}
	}

	string OptHelp(int o) const
	{
		switch (o)
		{
		case O_MODE: return T("The CPU draws every pixel: smaller sizes run faster. The benchmark measures each one.");
		case O_SCALE: return T("By the system: the display enlarges the picture, which costs nothing. By the CPU: choose it if the picture does not fill the screen.");
		case O_FPS: return T("A lower rate leaves the CPU more time for each frame.");
		case O_MUSIC: return T("CD tracks: music/track02.ogg and on, in data1 (the GOG edition has them) or portals. MIDI names: music/casa1.ogg and so on.");
		case O_GYRO: return T("Aim by moving the controller, on top of the right stick.");
		case O_LANG: return T("The language of these screens. The game itself is in English.");
		default: return T("Logs go to sdmc:/switch/hexen2/. Verbose also keeps every line on the card at once. Takes effect on the next start.");
		}
	}

	void DrawOptions()
	{
		const int y0 = 230, step = 82;
		for (int o = 0; o < O_COUNT; o++)
			DrawRow(o, y0 + o * step, OptLabel(o), "‹ " + OptValue(o) + " ›", C_VALUE);
		const int px = 1170, py = 220, pw = 610;
		if (art.panel.ok()) Blit(art.panel, px - 40, py - 40);
		Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 38, OptLabel(opt), pw, 22), px, py, OptLabel(opt), C_TITLE);
		Paragraph(px, py + 70, pw, OptHelp(opt), C_TEXT);
	}

	void ChangeOption(int dir)
	{
		auto cycle = [dir](int v, int n) { return (v + dir + n) % n; };
		switch (opt)
		{
		case O_MODE: cfg.mode = cycle(cfg.mode, NX_NUM_MODES); break;
		case O_SCALE: cfg.scale = cfg.scale ? NX_SCALE_SYSTEM : NX_SCALE_CPU; break;
		case O_FPS: { static const int r[3] = {60, 40, 30}; int i = cfg.fps == 40 ? 1 : cfg.fps == 30 ? 2 : 0; cfg.fps = r[cycle(i, 3)]; break; }
		case O_MUSIC: cfg.music = cycle(cfg.music, 3); break;
		case O_GYRO: cfg.gyro = cycle(cfg.gyro, 3); break;
		case O_LANG:
			cfg.lang = cycle(cfg.lang + 1, NXL_COUNT + 1) - 1;   // Auto, then each language
			nxi18n_set(cfg.lang);
			ApplyCjk();
			break;
		default: cfg.log = cycle(cfg.log, 3); break;
		}
	}

	static void ApplyCjk()
	{
		int l = nxi18n_lang();
		SetCjkStyle(l == NXL_JA ? CJK_JA : l == NXL_ZH ? CJK_ZH : l == NXL_KO ? CJK_KO : CJK_NONE);
	}

	// ------------------------------------------------ h2patch, on a thread so the screen and the watchdog keep going
	static void PatchThread(void *arg) { *(int *)arg = NX_RunH2Patch(BASE.c_str()); }

	void RunPatch()
	{
		static int result;
		Thread t;
		result = -1;
		bool started = R_SUCCEEDED(threadCreate(&t, PatchThread, &result, NULL, 0x40000, 0x2C, -2));
		if (started && R_FAILED(threadStart(&t))) { threadClose(&t); started = false; }
		if (!started)
		{
			message = T("The update failed. Details are in hexen2.log.");
			message_color = C_BAD;
			return;
		}
		// The patcher reads and writes about 100 MB: show that it is working, and keep the watchdog quiet.
		for (;;)
		{
			if (R_SUCCEEDED(waitSingleHandle(t.handle, 200000000ull))) break;
			nxhal_heartbeat();
			BeginFrame();
			if (art.bg.ok()) Blit(art.bg, 0, 0); else FillRect(0, 0, 1920, 1080, Color{20, 14, 12, 255});
			Text(FONT_TITLE, 76, 80, 40, "HEXEN II", C_TITLE);
			Paragraph(80, 400, 1700, T("Updating the game files to version 1.11. Please wait and do not turn the console off."), C_TEXT, 34);
			EndFrame();
		}
		threadWaitForExit(&t);
		threadClose(&t);
		pakver = NX_PakVersion(BASE.c_str());
		if (result >= 0 && pakver == 1)
		{
			message = T("Updated: the game files are version 1.11 now.");
			message_color = C_GOOD;
		}
		else
		{
			message = T("The update failed. Details are in hexen2.log.");
			message_color = C_BAD;
		}
	}

	// ------------------------------------------------ input
	// Returns: -1 keep going, 0 quit, 1 play/bench
	int Run(nx_launch_t *out)
	{
		uint32_t prev = ~0u;            // ignore buttons held from the homebrew menu
		double repeat_at = 0;
		int repeat_dir = 0;
		while (nxhal_applet_loop())
		{
			nx_pad p;
			nxhal_read_pad(&p);
			uint32_t b = p.buttons;
			if (p.ly < -0.5f) b |= NXB_UP;
			if (p.ly > 0.5f) b |= NXB_DOWN;
			if (p.lx < -0.5f) b |= NXB_LEFT;
			if (p.lx > 0.5f) b |= NXB_RIGHT;
			uint32_t down = b & ~prev;
			prev = b;

			// Held up/down repeat
			double now = armTicksToNs(armGetSystemTick()) / 1e9;
			int dir = (b & NXB_UP) ? -1 : (b & NXB_DOWN) ? 1 : 0;
			if (dir && (down & (NXB_UP | NXB_DOWN))) { repeat_dir = dir; repeat_at = now + 0.4; }
			else if (dir && dir == repeat_dir && now >= repeat_at) { down |= dir < 0 ? NXB_UP : NXB_DOWN; repeat_at = now + 0.1; }
			else if (!dir) repeat_dir = 0;

			if (options)
			{
				if (down & NXB_UP) opt = (opt + O_COUNT - 1) % O_COUNT;
				if (down & NXB_DOWN) opt = (opt + 1) % O_COUNT;
				if (down & (NXB_RIGHT | NXB_A)) ChangeOption(1);
				if (down & NXB_LEFT) ChangeOption(-1);
				if (down & (NXB_B | NXB_PLUS)) { options = false; SaveSettings(); }
			}
			else
			{
				int n = int(entries.size());
				if (down & (NXB_UP | NXB_DOWN)) message.clear();
				if (down & NXB_UP) sel = (sel + n - 1) % n;
				if (down & NXB_DOWN) sel = (sel + 1) % n;
				const Entry &e = entries[sel];
				if ((down & NXB_Y) && e.kind == K_MOD && have_portals)
					cfg.mod_portals[e.name] = !ModPortals(e.name);
				if ((down & NXB_X) && pakver == 2) RunPatch();
				if (down & NXB_PLUS) return 0;
				if (down & NXB_A)
				{
					if (e.kind == K_QUIT) return 0;
					if (e.kind == K_OPTIONS) { options = true; opt = 0; }
					else if (Blocker(e).empty())
					{
						if (e.kind != K_BENCH) cfg.last = Key(e);
						Fill(out, e);
						return 1;
					}
				}
			}
			DrawFrame();
		}
		return 0;   // the system asked us to close
	}

	void Fill(nx_launch_t *out, const Entry &e)
	{
		memset(out, 0, sizeof *out);
		out->action = e.kind == K_BENCH ? NXL_BENCH : NXL_PLAY;
		out->portals = e.kind == K_PORTALS || (e.kind == K_MOD && ModPortals(e.name));
		if (e.kind == K_MOD) snprintf(out->game, sizeof out->game, "%s", e.name.c_str());
		out->mode = cfg.mode;
		out->scale = cfg.scale;
		out->fps = cfg.fps;
		out->gyro = cfg.gyro;
		out->music = cfg.music;
		snprintf(out->extra, sizeof out->extra, "%s", ReadArgs().c_str());
	}
};

void FillDefaults(nx_launch_t *out)
{
	memset(out, 0, sizeof *out);
	out->action = NXL_PLAY;
	out->portals = cfg.last == "portals" && FileExists(BASE + "/portals/pak3.pak");
	if (cfg.last.rfind("mod:", 0) == 0)
	{
		snprintf(out->game, sizeof out->game, "%s", cfg.last.substr(4).c_str());
		auto it = cfg.mod_portals.find(cfg.last.substr(4));
		out->portals = it != cfg.mod_portals.end() && it->second && FileExists(BASE + "/portals/pak3.pak");
	}
	out->mode = cfg.mode;
	out->scale = cfg.scale;
	out->fps = cfg.fps;
	out->gyro = cfg.gyro;
	out->music = cfg.music;
	snprintf(out->extra, sizeof out->extra, "%s", ReadArgs().c_str());
}

} // namespace

extern "C" void nxlauncher_defaults(nx_launch_t *out)
{
	LoadSettings();
	nxi18n_set(cfg.lang);
	FillDefaults(out);
}

extern "C" int nxlauncher_run(nx_launch_t *out)
{
	LoadSettings();
	nxi18n_set(cfg.lang);
	if (!Init(ASSETS.c_str()))
	{
		nxhal_log("Launcher: could not start (fonts or framebuffer); starting the last choice\n");
		Shutdown();
		FillDefaults(out);
		return 1;
	}
	LoadImage(art.bg, "bg.jpg");
	LoadImage(art.row, "row.png");
	LoadImage(art.row_sel, "row_sel.png");
	LoadImage(art.panel, "panel.png");
	for (const char *b : { "A", "B", "X", "Y", "plus" })
		LoadImage(art.btn[b], (string("btn_") + b + ".png").c_str());
	Launcher::ApplyCjk();

	Launcher l;
	l.Build();
	int r = l.Run(out);
	SaveSettings();
	Shutdown();
	art = Art();   // free the pictures before the game takes the memory
	nxhal_log("Launcher: %s\n", r ? (out->action == NXL_BENCH ? "benchmark" : "play") : "quit");
	return r;
}
