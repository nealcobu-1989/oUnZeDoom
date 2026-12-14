/* libounze chaining test: chain_a.nro starts chain_b.nro with envSetNextLoad, chain_b.nro returns to chain_a.nro.
 * Built twice, with CHAIN_ROLE 'A' and 'B'. Both live in sdmc:/switch/ounze-test/. Results are appended to
 * sdmc:/switch/ounze-test/chain-results.txt, logs go to chain_a.log / chain_b.log there.
 * Test switch chain-auto.txt in that folder: no buttons, A and B pass control back and forth for 5 rounds.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ounze/ounze.h"
#include "ounze/ounze_ui.h"

#ifndef CHAIN_ROLE
#define CHAIN_ROLE 'A'
#endif
#define ROOT "sdmc:/switch/ounze-test/"
#define AUTO_ROUNDS 5

static void result_line(const char *what)
{
	FILE *f = fopen(ROOT "chain-results.txt", "a");
	if (!f) return;
	time_t now = time(NULL);
	char when[32] = "?";
	struct tm *lt = localtime(&now);
	if (lt) strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", lt);
	fprintf(f, "%s %c %s\n", when, CHAIN_ROLE, what);
	fclose(f);
}

static int arg_int(int argc, char **argv, const char *name, int def)
{
	for (int i = 1; i + 1 < argc; i++)
		if (!strcmp(argv[i], name)) return atoi(argv[i + 1]);
	return def;
}

int main(int argc, char **argv)
{
	const bool is_a = CHAIN_ROLE == 'A';
	ounze_config cfg = { 0 };
	cfg.engine = "ounze-test";
	cfg.title = is_a ? "Chain test A" : "Chain test B";
	cfg.log_name = is_a ? "chain_a" : "chain_b";
	cfg.watchdog_seconds = 120;
	ounze_init(&cfg);
	ounze_set_args(argc, argv);
	ounze_input_init();

	char argline[512] = "";
	for (int i = 0; i < argc; i++)
	{
		strncat(argline, argv[i], sizeof argline - strlen(argline) - 2);
		strncat(argline, " ", sizeof argline - strlen(argline) - 1);
	}
	const bool can_chain = ounze_can_chain();
	bool automatic = ounze_test_switch("chain-auto.txt");
	int round = arg_int(argc, argv, "--round", 0);
	ounze_log("Chain %c: argc %d, args: %s\n", CHAIN_ROLE, argc, argline);
	ounze_log("Chain %c: envHasNextLoad %d, auto %d, round %d, self %s\n", CHAIN_ROLE, can_chain, automatic, round,
		ounze_self_path());
	char line[640];
	snprintf(line, sizeof line, "started, round %d, envHasNextLoad %d, argv: %s", round, can_chain, argline);
	result_line(line);

	const char *other = is_a ? ROOT "chain_b.nro" : ROOT "chain_a.nro";
	bool chained = false, done = is_a && automatic && round >= AUTO_ROUNDS;
	ounze_ui_init(NULL);
	uint64_t start = ounze_time_ns();
	char status[256] = "";
	while (ounze_applet_loop())
	{
		uint32_t k = ounze_pad_menu();
		double secs = (double)(ounze_time_ns() - start) / 1e9;
		bool go = (k & OUNZE_B_A) || (automatic && !done && secs > 2.0);
		if (go)
		{
			char args[128];
			snprintf(args, sizeof args, "--round %d --from %c", is_a ? round + 1 : round, CHAIN_ROLE);
			chained = ounze_chain(other, args);
			snprintf(line, sizeof line, "envSetNextLoad(%s, %s): %s", other, args, chained ? "accepted" : "refused");
			result_line(line);
			if (chained) break;
			snprintf(status, sizeof status, "envSetNextLoad refused (envHasNextLoad %d)", can_chain);
			automatic = false;
		}
		if (k & (OUNZE_B_B | OUNZE_B_PLUS | OUNZE_B_MINUS)) { result_line("quit to the homebrew menu"); break; }

		ounze_ui_begin();
		ounze_ui_vgradient(0, 0, 1920, 1080, ounze_rgba(20, 24, 34, 255), ounze_rgba(6, 6, 10, 255));
		ounze_ui_rect(0, 0, 1920, 8, is_a ? ounze_rgba(70, 160, 255, 255) : ounze_rgba(255, 160, 60, 255));
		ounze_ui_text(OUNZE_FONT_TITLE, 80, 100, 80, is_a ? "Chain test: A" : "Chain test: B", ounze_rgba(240, 240, 245, 255));
		ounze_ui_text(OUNZE_FONT_BODY, 32, 100, 220, line, ounze_rgba(170, 170, 180, 255));
		snprintf(line, sizeof line, "envHasNextLoad: %s     round: %d     %s", can_chain ? "yes" : "no", round,
			done ? "auto test finished" : automatic ? "automatic (chain-auto.txt)" : "");
		ounze_ui_text(OUNZE_FONT_BODY, 36, 100, 300, line, ounze_rgba(240, 240, 245, 255));
		int y = 420;
		int x = 100 + ounze_ui_button(OUNZE_B_A, 100, y, 52) + 20;
		ounze_ui_text(OUNZE_FONT_BODY, 40, x, y + 2, is_a ? "Start chain_b.nro" : "Back to chain_a.nro", ounze_rgba(240, 240, 245, 255));
		y += 80;
		x = 100 + ounze_ui_button(OUNZE_B_B, 100, y, 52) + 20;
		ounze_ui_text(OUNZE_FONT_BODY, 40, x, y + 2, "Quit to the homebrew menu", ounze_rgba(240, 240, 245, 255));
		if (status[0]) ounze_ui_text(OUNZE_FONT_BODY, 36, 100, 640, status, ounze_rgba(255, 90, 80, 255));
		ounze_ui_text(OUNZE_FONT_MONO, 26, 100, 960, "Results: sdmc:/switch/ounze-test/chain-results.txt", ounze_rgba(150, 150, 160, 255));
		ounze_ui_end();
		snprintf(line, sizeof line, "started with: %s", argline);
	}
	if (done) result_line("automatic test: all rounds done");
	ounze_ui_shutdown();
	ounze_leave(0);
	return 0;
}
