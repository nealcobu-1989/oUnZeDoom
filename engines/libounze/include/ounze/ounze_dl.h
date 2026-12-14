/* libounze - dlopen/dlsym for game modules linked into the program (Quake II game libraries, RTCW qagame/cgame/ui,
 * Half-Life's server library...). tools/ounze-isolate.sh turns each module into one object with its own symbol
 * names and generates a table of its exports; the table registers itself here at start-up. The engine's
 * dlopen/dlsym/dlclose/dlerror calls are renamed to these (-Ddlopen=ounze_dlopen ..., see README.md).
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ounze_dl_symbol { const char *name; void *addr; } ounze_dl_symbol;

typedef struct ounze_dl_module
{
	const char *name;                 /* matched against the file name the engine asks for (see ounze_dlopen) */
	const ounze_dl_symbol *symbols;   /* sorted by name (the generator sorts them) */
	size_t count;
	/* Optional, from ounze-isolate.sh --resettable: the module's writable data, restored on every dlopen after a
	 * dlclose, so the module starts fresh as if loaded again. */
	void *data_start, *data_end, *data_copy;
	void *bss_start, *bss_end;
	struct ounze_dl_module *next;
	int refs;
	bool loaded_before;
} ounze_dl_module;

void ounze_dl_register(ounze_dl_module *m);
/* Finds a module by file name: directories and the extension (.so .dll .dylib .nro) are dropped, and a name with
 * an architecture tail ("game_aarch64", "gamex86", "qagame.sp.aarch64") matches a module named for its first part
 * when no exact match exists. */
void *ounze_dlopen(const char *file, int mode);
void *ounze_dlsym(void *handle, const char *name);
int ounze_dlclose(void *handle);
char *ounze_dlerror(void);
/* Lists the registered modules in the log. */
void ounze_dl_report(void);

#ifdef __cplusplus
}
#endif
