// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// yq2_main.cpp - the Yamagi build: launcher, then Yamagi Quake II Remaster, then the exit path (as q2_main.cpp for the
// OpenGL build).
#include <switch.h>
#include <SDL2/SDL.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string>
#include <vector>
#include "nx_net.h"
#include "nx_hal.h"
#include "q2_nx.h"
#include "q2_launcher.h"
#include "nx_i18n.h"

extern "C" {
int nxq2_edition = NXQ2_RERELEASE;
char nxq2_basedir[256];
char nxq2_homedir[256];
nxq2_options_t nxq2_opt = { 0, 0, 1, 1.0f, 0, 1.0f, 0, 0 };
extern char nxyq2_homedir[];   // yq2_sys.c, MAX_OSPATH
extern const char *nxyq2_renderer;   // yq2_sys.c
int nxyq2_run(int argc, char **argv);
}

// Our controller layout and settings, executed after default.cfg (yq2.cfg's place in Qcommon_ExecConfigs) and before
// the player's config.cfg; then nx_launch.cfg with the launcher's choices, which win.
//
// The controller: Yamagi ships no gamepad bindings (its yq2.cfg has only keyboard and mouse), so these are the
// re-release's own, from the GAMEPAD part of its default.cfg, by button position (SDL: SOUTH is B, EAST is A, NORTH is
// X, WEST is Y). The wheels are ours (yq2/wheel). X, up, down and Minus, which that file leaves free or uses for the
// wave, handle the items the old way.
#define PAD_LAYOUT 4
static const char *const s_pad =
	"bind TRIG_RIGHT +attack\nbind TRIG_LEFT +moveup\nbind BTN_SOUTH +moveup\nbind BTN_EAST +movedown\n"
	"bind STICK_LEFT +movedown\nbind STICK_RIGHT centerview\nbind BTN_WEST \"cmd help\"\n"
	"bind DP_LEFT cl_weapprev\nbind DP_RIGHT cl_weapnext\nbind SHOULDR_LEFT +wheel2\nbind SHOULDR_RIGHT +wheel\n"
	"bind DP_UP invnext\nbind DP_DOWN invprev\nbind BTN_NORTH invuse\nbind BTN_BACK inven\n";

static const char *const s_yq2cfg =
	"// oUnZe Quake II (Switch): Yamagi Quake II's yq2.cfg with controller bindings. Rewritten at every start;\n"
	"// put your own settings in autoexec.cfg.\n"
	"unbindall\n"
	"bind 1 \"use Blaster\"\nbind 2 \"use Shotgun\"\nbind 3 \"use Super Shotgun\"\nbind 4 \"use Machinegun\"\n"
	"bind 5 \"use Chaingun\"\nbind 6 \"use Grenade Launcher\"\nbind 7 \"use Rocket Launcher\"\n"
	"bind 8 \"use HyperBlaster\"\nbind 9 \"use Railgun\"\nbind 0 \"use BFG10K\"\n"
	"bind MOUSE1 +attack\nbind w +forward\nbind s +back\nbind a +moveleft\nbind d +moveright\n"
	"bind TAB inven\nbind ENTER invuse\nbind [ invprev\nbind ] invnext\nbind BACKSPACE invdrop\n"
	"bind MWHEELDOWN weapprev\nbind MWHEELUP weapnext\nbind SHIFT +speed\nbind SPACE +moveup\nbind c +movedown\n"
	"bind F1 \"cmd help\"\nbind F5 \"echo Quick Saving...; wait; save quick\"\nbind F9 \"echo Quick Loading...; wait; load quick\"\n"
	"bind F12 \"screenshot jpg 90\"\nbind PAUSE pause\nbind t messagemode\n"
	"%PAD%"
	"set viewsize 100\nset crosshair 1\nset cl_run 1\nset hand 0\nset freelook 1\n"
	"set vid_fullscreen 1\nset s_openal 0\nset cl_http_downloads 0\n";

static bool write_file(const std::string &path, const std::string &text)
{
	FILE *f = fopen(path.c_str(), "w");
	if (!f) { nxhal_log("Could not write %s\n", path.c_str()); return false; }
	fwrite(text.data(), 1, text.size(), f);
	fclose(f);
	return true;
}

int main(int argc, char **argv)
{
	nxhal_init();
	setlocale(LC_ALL, "C");
	chdir(NX_ROOT);

	NXQ2_Launch L;
	if (!NXQ2_RunLauncher(L))
	{
		nxhal_trace_heap("Exit: closed from the launcher");
		nxhal_exit();
		nxhal_trace("Exit: returning from main; our atexit handlers and the static destructors run next");
		return 0;
	}

	nxq2_edition = L.edition;
	const char *ed = L.edition == NXQ2_RERELEASE ? "rerelease" : "classic";
	snprintf(nxq2_basedir, sizeof nxq2_basedir, NX_ROOT "%s", ed);
	// Configs, saves and screenshots of this build, one folder per edition: home/vk-rerelease/baseq2/...
	// The re-release's own game code (id-rerelease) has saves of another format.
	snprintf(nxyq2_homedir, 256, NX_ROOT "home/%s-%s/", nxq2_opt.id_game ? "id" : "vk", ed);
	std::string home = nxyq2_homedir;
	mkdir(NX_ROOT "home", 0777);
	mkdir(home.c_str(), 0777);
	mkdir((home + "baseq2").c_str(), 0777);
	if (nxq2_opt.id_game && access((home + "baseq2/config.cfg").c_str(), F_OK) != 0)
	{
		// First time: the settings and bindings of the other one.
		std::string cfg;
		if (FILE *f = fopen(NX_ROOT "home/vk-rerelease/baseq2/config.cfg", "r"))
		{
			char part[4096]; size_t n;
			while ((n = fread(part, 1, sizeof part, f)) > 0) cfg.append(part, n);
			fclose(f);
		}
		if (!cfg.empty()) write_file(home + "baseq2/config.cfg", cfg);
	}
	// The wheels' pictures for the original edition, which has none (the re-release has its own).
	mkdir((home + "baseq2/gfx").c_str(), 0777);
	for (const char *pic : { "nxwheel.png", "nxbutton.png" })
	{
		std::string data;
		if (FILE *f = fopen((std::string("romfs:/wheel/") + pic).c_str(), "rb"))
		{
			char part[4096]; size_t n;
			while ((n = fread(part, 1, sizeof part, f)) > 0) data.append(part, n);
			fclose(f);
		}
		if (!data.empty()) write_file(home + "baseq2/gfx/" + pic, data);
	}
	std::string yq2cfg = s_yq2cfg;
	yq2cfg.replace(yq2cfg.find("%PAD%"), 5, s_pad);
	write_file(home + "baseq2/yq2.cfg", yq2cfg);

	// The launcher's choices, after config.cfg (exec'd from the command line, so they win).
	char buf[256];
	std::string launch = "// oUnZe Quake II: the launcher's settings, rewritten at every start\n";
	static const int GYRO_MODE[3] = { 0, 3, 1 };   // off, always on, on while +gyroaction (ZL) is held
	snprintf(buf, sizeof buf, "set gyro_mode %d\n", GYRO_MODE[nxq2_opt.gyro < 0 || nxq2_opt.gyro > 2 ? 1 : nxq2_opt.gyro]);
	launch += buf;
	// The player's config.cfg holds the bindings of the last session.
	std::string saved;
	if (FILE *f = fopen((home + "baseq2/config.cfg").c_str(), "r"))
	{
		char part[4096]; size_t n;
		while ((n = fread(part, 1, sizeof part, f)) > 0) saved.append(part, n);
		fclose(f);
	}
	// Bindings saved with an older scheme are replaced once; after that the player's own changes stay.
	std::string layout = "nx_pad_layout \"" + std::to_string(PAD_LAYOUT) + "\"";
	if (saved.find(layout) == std::string::npos) launch += s_pad;
	launch += "seta nx_pad_layout " + std::to_string(PAD_LAYOUT) + "\n";
	if (nxq2_opt.gyro == 2)
		launch += "bind TRIG_LEFT +gyroaction\n";   // jump stays on B
	else if (saved.find("+gyroaction") != std::string::npos)   // the option was changed: ZL jumps again
		launch += "bind TRIG_LEFT +moveup\n";
	snprintf(buf, sizeof buf, "set gyro_yawsensitivity %.2f\nset gyro_pitchsensitivity %.2f\n",
		2.5f * nxq2_opt.gyro_sens, 2.5f * nxq2_opt.gyro_sens * (nxq2_opt.invert_y ? -1.f : 1.f));
	launch += buf;
	snprintf(buf, sizeof buf, "set joy_yawspeed %.0f\nset joy_pitchspeed %.0f\n", 160.f * nxq2_opt.stick_sens,
		120.f * nxq2_opt.stick_sens * (nxq2_opt.invert_y ? -1.f : 1.f));
	launch += buf;
	// joy_confirm 1: EAST (the A button) confirms, 0: SOUTH (B) confirms
	snprintf(buf, sizeof buf, "set joy_confirm %d\nset skill %d\n", nxq2_opt.abxy ? 0 : 1, L.skill);
	launch += buf;
	// The re-release's texts (localization/loc_<language>.txt) and cinematic subtitles (video/*_<code>.srt) exist in
	// these languages; the launcher's language picks one, the others get English.
	{
		const char *lang = "english";
		switch (nxi18n_lang())
		{
			case NXL_ES: lang = "spanish"; break;
			case NXL_FR: lang = "french"; break;
			case NXL_DE: lang = "german"; break;
			case NXL_IT: lang = "italian"; break;
			case NXL_RU: lang = "russian"; break;
			default: break;
		}
		snprintf(buf, sizeof buf, "set language %s\n", lang);
		launch += buf;
	}
	// The start command last ("Game menu": the game's main menu).
	launch += (L.command.empty() ? std::string("menu_main") : L.command) + "\n";
	write_file(home + "baseq2/nx_launch.cfg", launch);

	// The engine runs in the edition's folder: its baseq2 (and Q2Game.kpf for the re-release) are found there.
	chdir(nxq2_basedir);
	nxhal_set_frame_rate(nxq2_opt.fps_mode);

	std::vector<std::string> a;
	a.push_back(argc > 0 ? argv[0] : NX_SELF);
	a.push_back("-datadir"); a.push_back(nxq2_basedir);
	// Set before the video and sound start (config.cfg can't undo them: +set runs again after it):
	// - the screen's own mode: r_mode 11 (1152x768) is no mode of the console's, and SDL fell back to a 640x480 window
	// - sound at 48 kHz, the console's rate: at 44.1 kHz SDL's audout driver finds no conversion and there is no sound
	a.push_back("+set"); a.push_back("r_mode"); a.push_back("-2");
	a.push_back("+set"); a.push_back("s_khz"); a.push_back("48");
	// - the renderer picked in the launcher (here gl_es means: OpenGL ES 3 instead of Vulkan)
	nxyq2_renderer = nxq2_opt.gl_es ? "gles3" : "vk";
	a.push_back("+set"); a.push_back("vid_renderer"); a.push_back(nxyq2_renderer);
	a.push_back("+set"); a.push_back("nx_gamecode"); a.push_back(nxq2_opt.id_game ? "id" : "yamagi");
	if (!L.game.empty()) { a.push_back("+set"); a.push_back("game"); a.push_back(L.game); }
	a.push_back("+exec"); a.push_back("nx_launch.cfg");
	if (nxhal_test_switch("no-sound.txt")) { a.push_back("+set"); a.push_back("s_initsound"); a.push_back("0"); }
	// The start command is the last line of nx_launch.cfg (see above): on the command line every '+' starts a
	// command, and "+map *ntro.cin+base1" ran "map *ntro.cin", then "base1" ("Unknown command").
	std::vector<char *> av;
	for (auto &s : a) av.push_back(const_cast<char *>(s.c_str()));
	av.push_back(nullptr);
	nxhal_log("Edition: %s (data %s, home %s)\nArguments:", ed, nxq2_basedir, nxyq2_homedir);
	for (size_t i = 1; i + 1 < av.size(); i++) nxhal_log(" \"%s\"", av[i]);
	nxhal_log("\n");

	nxnet_start();
	int result = nxyq2_run(int(av.size()) - 1, av.data());
	nxhal_trace_heap("Exit: Yamagi Quake II returned");
	nxhal_trace("Exit: result %d", result);
	nxnet_stop();
	SDL_Quit();   // SDL's own threads (audio, timers) end here
	nxhal_trace("Exit: SDL closed");
	chdir(NX_ROOT);
	if (result == 0 && L.relaunch && nxhal_relaunch(argc > 0 ? argv[0] : nullptr))
		nxhal_trace("Exit: back to the launcher (the loader starts the program again)");
	nxhal_exit();
	nxhal_trace("Exit: files closed");
	nxhal_leave(result);
	return result;
}
