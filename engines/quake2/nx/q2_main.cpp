// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// q2_main.cpp - the program: launcher, then Q2PRO, then the exit path (modelled on oUnZeDoom's i_main.cpp).
#include <switch.h>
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

extern "C" {
int nxq2_edition = NXQ2_RERELEASE;
char nxq2_basedir[256];
char nxq2_homedir[256];
}

// Q2PRO's menu script, kept in the romfs; the engine finds it in its home folder.
static void install_menu_script(const std::string &home)
{
	FILE *in = fopen("romfs:/q2pro.menu", "rb");
	if (!in) { nxhal_log("No q2pro.menu in the romfs\n"); return; }
	std::vector<char> data;
	char buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, in)) > 0) data.insert(data.end(), buf, buf + n);
	fclose(in);
	std::string dir = home + "/baseq2";
	mkdir(home.c_str(), 0777);
	mkdir(dir.c_str(), 0777);
	FILE *out = fopen((dir + "/q2pro.menu").c_str(), "wb");
	if (out) { fwrite(data.data(), 1, data.size(), out); fclose(out); }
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
	mkdir(NX_ROOT "home", 0777);
	snprintf(nxq2_homedir, sizeof nxq2_homedir, NX_ROOT "home/gl-%s", ed);
	install_menu_script(nxq2_homedir);

	// Q2PRO's command line: +set before the configs, then the command once everything is up.
	std::vector<std::string> a;
	a.push_back(argc > 0 ? argv[0] : NX_SELF);
	if (!L.game.empty()) { a.push_back("+set"); a.push_back("game"); a.push_back(L.game); }
	a.push_back("+set"); a.push_back("skill"); a.push_back(std::to_string(L.skill));
	if (nxhal_test_switch("no-sound.txt")) { a.push_back("+set"); a.push_back("s_enable"); a.push_back("0"); }
	if (!L.command.empty())
	{
		size_t sp = L.command.find(' ');
		a.push_back("+" + L.command.substr(0, sp));
		if (sp != std::string::npos) a.push_back(L.command.substr(sp + 1));
	}
	std::vector<char *> av;
	for (auto &s : a) av.push_back(const_cast<char *>(s.c_str()));
	av.push_back(nullptr);
	nxhal_log("Edition: %s (basedir %s, homedir %s)\nArguments:", ed, nxq2_basedir, nxq2_homedir);
	for (size_t i = 1; i + 1 < av.size(); i++) nxhal_log(" \"%s\"", av[i]);
	nxhal_log("\n");

	nxnet_start();
	int result = nxq2_run(int(av.size()) - 1, av.data());
	nxhal_trace_heap("Exit: Q2PRO returned");
	nxhal_trace("Exit: result %d", result);
	nxnet_stop();
	nxq2_input_shutdown();
	// Quitting a game goes back to the homebrew menu; with "After quitting: back to this launcher" the loader is asked
	// to start the NRO again (unproven on Switch 2, so off by default).
	if (result == 0 && L.relaunch && nxhal_relaunch(argc > 0 ? argv[0] : nullptr))
		nxhal_trace("Exit: back to the launcher (the loader starts the program again)");
	nxhal_exit();
	nxhal_trace("Exit: files closed");
	nxhal_leave(result);   // ends the process here for exit-kill.txt / exit-skip-dtors.txt or leftover threads
	return result;
}
