/* libounze isotest: the host test of tools/ounze-isolate.py (tools/isolate-test/main.c) on the console. Two C game
 * modules and two C++ modules with clashing names are linked into this program by the tool; the checks run at start
 * and their result goes to sdmc:/switch/ounze-test/isotest.log ("ALL OK" or "FAILED").
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#include <stdio.h>
#include "ounze/ounze.h"

int isolate_main(void);

int main(int argc, char **argv)
{
	ounze_config cfg = { 0 };
	cfg.engine = "ounze-test";
	cfg.title = "isolate test";
	cfg.log_name = "isotest";
	ounze_init(&cfg);
	ounze_set_args(argc, argv);
	int fails = isolate_main();
	fflush(stdout);
	FILE *f = fopen("sdmc:/switch/ounze-test/isotest-results.txt", "w");
	if (f) { fprintf(f, "%s\n", fails ? "FAILED (see isotest.log)" : "ALL OK"); fclose(f); }
	ounze_leave(0);
	return 0;
}
