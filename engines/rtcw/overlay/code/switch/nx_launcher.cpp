// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_launcher.cpp - see nx_launcher.h. Drawn with nx_ui (from oUnZeDoom), text in eleven languages (nx_i18n).
#include <switch.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <string>
#include <vector>
#include "nx_launcher.h"
#include "nx_hal.h"
#include "nx_i18n.h"
#include "nx_ui.h"

using nxui::Color;
static const char *T(const char *en) { return nxi18n_tr(en); }

static const char *const s_needed[] = { "pak0.pk3", "sp_pak1.pk3", "sp_pak2.pk3", "sp_pak3.pk3" };

static bool exists(const std::string &p)
{
	struct stat st;
	return stat(p.c_str(), &st) == 0;
}

// The file in main/ whose name matches without regard to case (copied from Windows, names may be in capitals).
static bool data_file(const char *name)
{
	if (exists(std::string(NX_ROOT "main/") + name)) return true;
	DIR *d = opendir(NX_ROOT "main");
	if (!d) return false;
	bool found = false;
	while (struct dirent *e = readdir(d))
		if (!strcasecmp(e->d_name, name)) { found = true; break; }
	closedir(d);
	return found;
}

extern "C" int nxlauncher_data_ok(void)
{
	for (const char *n : s_needed)
		if (!data_file(n)) return 0;
	return 1;
}

// Mod folders: folders next to main/ that hold at least one .pk3.
static std::vector<std::string> find_mods()
{
	std::vector<std::string> mods;
	DIR *d = opendir(NX_ROOT_NOSLASH);
	if (!d) return mods;
	while (struct dirent *e = readdir(d))
	{
		std::string n = e->d_name;
		if (n == "." || n == ".." || !strcasecmp(n.c_str(), "main") || n == "logs" || n == "cache") continue;
		std::string path = std::string(NX_ROOT) + n;
		struct stat st;
		if (stat(path.c_str(), &st) || !S_ISDIR(st.st_mode)) continue;
		DIR *m = opendir(path.c_str());
		if (!m) continue;
		bool pk3 = false;
		while (struct dirent *f = readdir(m))
		{
			size_t l = strlen(f->d_name);
			if (l > 4 && !strcasecmp(f->d_name + l - 4, ".pk3")) { pk3 = true; break; }
		}
		closedir(m);
		if (pk3 && n.size() < 63) mods.push_back(n);
	}
	closedir(d);
	return mods;
}

extern "C" void nxlauncher_defaults(nx_launch_opts *o)
{
	memset(o, 0, sizeof *o);
	o->fps = 0;
	o->res = 0;
	o->gyro = 1;
	o->gyro_sens = 10;
	o->gyro_invert = 0;
	o->stick_sens = 10;
	o->lang = NXL_AUTO;
	o->log = 1;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

extern "C" void nxlauncher_load(nx_launch_opts *o)
{
	nxlauncher_defaults(o);
	FILE *f = fopen(NX_ROOT "launcher.cfg", "r");
	if (!f) return;
	char line[256];
	while (fgets(line, sizeof line, f))
	{
		char *v = strchr(line, '=');
		if (!v) continue;
		*v++ = 0;
		v[strcspn(v, "\r\n")] = 0;
		if (!strcmp(line, "game")) snprintf(o->game, sizeof o->game, "%s", v);
		else if (!strcmp(line, "fps")) o->fps = clampi(atoi(v), 0, 2);
		else if (!strcmp(line, "res")) o->res = clampi(atoi(v), 0, 2);
		else if (!strcmp(line, "gyro")) o->gyro = clampi(atoi(v), 0, 1);
		else if (!strcmp(line, "gyro_sens")) o->gyro_sens = clampi(atoi(v), 1, 20);
		else if (!strcmp(line, "gyro_invert")) o->gyro_invert = clampi(atoi(v), 0, 1);
		else if (!strcmp(line, "stick_sens")) o->stick_sens = clampi(atoi(v), 1, 20);
		else if (!strcmp(line, "lang")) o->lang = nxi18n_from_code(v);
		else if (!strcmp(line, "log")) o->log = clampi(atoi(v), 0, 2);
	}
	fclose(f);
}

extern "C" void nxlauncher_save(const nx_launch_opts *o)
{
	FILE *f = fopen(NX_ROOT "launcher.cfg", "w");
	if (!f) return;
	fprintf(f, "game=%s\nfps=%d\nres=%d\ngyro=%d\ngyro_sens=%d\ngyro_invert=%d\nstick_sens=%d\nlang=%s\nlog=%d\n", o->game,
		o->fps, o->res, o->gyro, o->gyro_sens, o->gyro_invert, o->stick_sens, nxi18n_code(o->lang), o->log);
	fclose(f);
}

enum { ROW_START, ROW_GAME, ROW_FPS, ROW_RES, ROW_STICK_SENS, ROW_GYRO, ROW_GYRO_SENS, ROW_GYRO_INV, ROW_LANG, ROW_LOG, ROW_EXIT, ROW_COUNT };

static void apply_cjk(void)
{
	int l = nxi18n_lang();
	nxui::SetCjkStyle(l == NXL_JA ? nxui::CJK_JA : l == NXL_ZH ? nxui::CJK_ZH : l == NXL_KO ? nxui::CJK_KO : nxui::CJK_NONE);
}

static std::string value_text(int row, const nx_launch_opts *o)
{
	char buf[96];
	switch (row)
	{
	case ROW_GAME: return o->game[0] ? std::string(o->game) : std::string(T("Original campaign"));
	case ROW_FPS: return o->fps == 0 ? "60 fps" : o->fps == 1 ? T("40 fps (30 on a 60 Hz screen)") : "30 fps";
	case ROW_RES: return o->res == 0 ? "1920 x 1080" : o->res == 1 ? "1600 x 900" : "1280 x 720";
	case ROW_STICK_SENS: snprintf(buf, sizeof buf, "%d.%d", o->stick_sens / 10, o->stick_sens % 10); return buf;
	case ROW_GYRO: return o->gyro ? T("On") : T("Off");
	case ROW_GYRO_SENS: snprintf(buf, sizeof buf, "%d.%d", o->gyro_sens / 10, o->gyro_sens % 10); return buf;
	case ROW_GYRO_INV: return o->gyro_invert ? T("On") : T("Off");
	case ROW_LANG: return o->lang == NXL_AUTO ? std::string(T("Console language")) + " (" + nxi18n_name(nxi18n_console()) + ")"
	                                          : std::string(nxi18n_name(o->lang));
	case ROW_LOG: return o->log == 0 ? T("Off") : o->log == 1 ? T("Normal") : T("Detailed");
	default: return "";
	}
}

static const char *row_label(int row)
{
	switch (row)
	{
	case ROW_START: return T("Start");
	case ROW_GAME: return T("Game");
	case ROW_FPS: return T("Frame rate");
	case ROW_RES: return T("Resolution");
	case ROW_STICK_SENS: return T("Right stick sensitivity");
	case ROW_GYRO: return T("Gyro aiming");
	case ROW_GYRO_SENS: return T("Gyro sensitivity");
	case ROW_GYRO_INV: return T("Invert gyro up/down");
	case ROW_LANG: return T("Language");
	case ROW_LOG: return T("Log files");
	case ROW_EXIT: return T("Exit");
	default: return "";
	}
}

static void change(int row, int dir, nx_launch_opts *o, const std::vector<std::string> &mods)
{
	switch (row)
	{
	case ROW_GAME:
	{
		// "" then each mod folder
		int n = int(mods.size()) + 1, cur = 0;
		for (size_t i = 0; i < mods.size(); i++) if (mods[i] == o->game) cur = int(i) + 1;
		cur = (cur + dir + n) % n;
		snprintf(o->game, sizeof o->game, "%s", cur ? mods[cur - 1].c_str() : "");
		break;
	}
	case ROW_FPS: o->fps = (o->fps + dir + 3) % 3; break;
	case ROW_RES: o->res = (o->res + dir + 3) % 3; break;
	case ROW_STICK_SENS: o->stick_sens = clampi(o->stick_sens + dir, 1, 20); break;
	case ROW_GYRO: o->gyro ^= 1; break;
	case ROW_GYRO_SENS: o->gyro_sens = clampi(o->gyro_sens + dir, 1, 20); break;
	case ROW_GYRO_INV: o->gyro_invert ^= 1; break;
	case ROW_LANG:
		o->lang = o->lang + dir;
		if (o->lang < NXL_AUTO) o->lang = NXL_COUNT - 1;
		if (o->lang >= NXL_COUNT) o->lang = NXL_AUTO;
		nxi18n_set(o->lang);
		apply_cjk();
		break;
	case ROW_LOG: o->log = (o->log + dir + 3) % 3; break;
	default: break;
	}
}

static void draw(int sel, const nx_launch_opts *o, bool data_ok)
{
	const Color bg = { 20, 17, 15, 255 }, title = { 226, 206, 170, 255 }, dim = { 150, 140, 128, 255 };
	const Color text = { 232, 226, 214, 255 }, red = { 150, 22, 18, 255 }, hi = { 110, 22, 18, 220 };
	const Color good = { 120, 200, 120, 255 }, bad = { 240, 110, 90, 255 };
	const int W = nxui::Width();
	nxui::BeginFrame();
	nxui::Clear(bg);
	nxui::FillRect(0, 0, W, 6, red);
	nxui::Text(nxui::FONT_TITLE, 44, 60, 30, "Return to Castle Wolfenstein", title);
	nxui::Text(nxui::FONT_BODY, 20, 62, 90, "iortcw  -  ounze-rtcw  -  " NX_SYSTEM_NAME, dim);
	int y = 130;
	if (data_ok)
		nxui::Text(nxui::FONT_BODY, 22, 60, y, std::string(T("Game files found")) + ": " NX_ROOT "main/", good);
	else
	{
		nxui::Text(nxui::FONT_BODY, 24, 60, y, T("Game files missing"), bad);
		nxui::Text(nxui::FONT_BODY, 19, 60, y + 32, nxui::Ellipsize(nxui::FONT_BODY, 19, T("Copy pak0.pk3 and sp_pak1.pk3 to sp_pak3.pk3 from the Main folder of your PC game into:"), W - 120), text);
		nxui::Text(nxui::FONT_MONO, 19, 80, y + 58, NX_ROOT "main/", title);
	}
	if (!data_file("sp_pak4.pk3"))
		nxui::Text(nxui::FONT_BODY, 18, 60, data_ok ? y + 30 : y + 86, nxui::Ellipsize(nxui::FONT_BODY, 18, T("Also add sp_pak4.pk3 from iortcw's patch-data-141.zip (see README.txt)."), W - 120), dim);

	int top = 250, rowh = 35;
	for (int r = 0; r < ROW_COUNT; r++)
	{
		int ry = top + r * rowh;
		if (r == sel) nxui::FillRect(50, ry - 4, W - 100, rowh - 2, hi);
		bool disabled = r == ROW_START && !data_ok;
		nxui::Text(nxui::FONT_BODY, 24, 80, ry, row_label(r), disabled ? dim : text);
		std::string v = value_text(r, o);
		if (!v.empty()) nxui::Text(nxui::FONT_BODY, 24, 620, ry, nxui::Ellipsize(nxui::FONT_BODY, 24, v, W - 680), title);
	}
	nxui::Line(50, 650, W - 50, 650, 1, dim);
	nxui::Text(nxui::FONT_BODY, 17, 60, 660, nxui::Ellipsize(nxui::FONT_BODY, 17, T("Up/Down: choose   Left/Right: change   A or +: start   B: exit"), W - 120), dim);
	nxui::Text(nxui::FONT_BODY, 17, 60, 686, nxui::Ellipsize(nxui::FONT_BODY, 17, T("In menus: left stick or touch moves the pointer, A confirms, B goes back. After a load, A starts the mission."), W - 120), dim);
	nxui::EndFrame();
}

extern "C" int nxlauncher_run(nx_launch_opts *o)
{
	nxi18n_set(o->lang);
	if (!nxui::Init(NX_ROOT))
	{
		nxhal_log("launcher: no screen, starting the game with the saved settings\n");
		nxui::Shutdown();
		return nxlauncher_data_ok();
	}
	apply_cjk();
	nxhal_input_init();
	std::vector<std::string> mods = find_mods();
	if (o->game[0])
	{
		bool known = false;
		for (auto &m : mods) if (m == o->game) known = true;
		if (!known) o->game[0] = 0;   // the mod folder is gone
	}
	bool data_ok = nxlauncher_data_ok();
	int sel = data_ok ? ROW_START : ROW_GAME, result = 0;
	uint32_t prev = ~0u;   // buttons held when the launcher opened are ignored until released
	int repeat = 0;
	bool done = false;
	while (!done && appletMainLoop())
	{
		nxhal_heartbeat();
		nx_pad p;
		nxhal_read_pad(&p);
		uint32_t b = p.buttons;
		if (p.ly < -0.5f) b |= NXB_UP;
		if (p.ly > 0.5f) b |= NXB_DOWN;
		if (p.lx < -0.5f) b |= NXB_LEFT;
		if (p.lx > 0.5f) b |= NXB_RIGHT;
		uint32_t down = b & ~prev;
		const uint32_t dirs = NXB_UP | NXB_DOWN | NXB_LEFT | NXB_RIGHT;
		if (b & dirs & prev) { if (++repeat > 18 && repeat % 5 == 0) down |= b & dirs; }
		else repeat = 0;
		prev = b;

		if (down & NXB_UP) sel = (sel + ROW_COUNT - 1) % ROW_COUNT;
		if (down & NXB_DOWN) sel = (sel + 1) % ROW_COUNT;
		if (down & NXB_LEFT) change(sel, -1, o, mods);
		if (down & NXB_RIGHT) change(sel, 1, o, mods);
		if (down & NXB_B) { result = 0; done = true; }
		if ((down & NXB_PLUS) || ((down & NXB_A) && sel == ROW_START))
		{
			data_ok = nxlauncher_data_ok();
			if (data_ok) { result = 1; done = true; }
		}
		if ((down & NXB_A) && sel == ROW_EXIT) { result = 0; done = true; }
		if ((down & NXB_A) && sel != ROW_START && sel != ROW_EXIT) change(sel, 1, o, mods);
		if (!done) draw(sel, o, data_ok);
	}
	nxlauncher_save(o);
	if (result)
	{
		nxi18n_set(o->lang);
		draw(sel, o, data_ok);
	}
	nxui::Shutdown();
	return result;
}
