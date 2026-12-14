/* libounze - dlopen/dlsym over modules linked into the program. See ounze_dl.h.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 * Built without <switch.h>, so the host test (tools/test-isolate.sh) can compile it too.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "ounze/ounze_dl.h"

#ifdef OUNZE_DL_HOST_TEST
#define DL_LOG(...) fprintf(stderr, __VA_ARGS__)
#else
#include "ounze/ounze.h"
#define DL_LOG(...) ounze_log(__VA_ARGS__)
#endif

static ounze_dl_module *s_modules;
static char s_error[256];

void ounze_dl_register(ounze_dl_module *m)
{
	m->next = s_modules;
	s_modules = m;
}

/* "sdmc:/switch/q2/xatrix/game_aarch64.so" -> dir "xatrix", base "game_aarch64" (extensions dropped). */
static void split_name(const char *file, char *dir, size_t dsize, char *base, size_t bsize)
{
	const char *b = file, *d = NULL;
	for (const char *p = file; *p; p++)
		if (*p == '/' || *p == '\\') { d = b; b = p + 1; }
	snprintf(base, bsize, "%s", b);
	if (d && b - d - 1 > 0) snprintf(dir, dsize, "%.*s", (int)(b - d - 1), d);
	else dir[0] = 0;
	static const char *const exts[] = { ".so", ".dll", ".dylib", ".nro", NULL };
	for (int again = 1; again;)
	{
		again = 0;
		size_t n = strlen(base);
		for (const char *const *e = exts; *e; e++)
		{
			size_t l = strlen(*e);
			if (n > l && !strcasecmp(base + n - l, *e)) { base[n - l] = 0; again = 1; break; }
		}
	}
}

static ounze_dl_module *lookup(const char *name)
{
	for (ounze_dl_module *m = s_modules; m; m = m->next)
		if (!strcasecmp(m->name, name)) return m;
	return NULL;
}

/* name as it is, then without its architecture tail, one '_' or '.' part at a time from the end */
static ounze_dl_module *lookup_trimmed(char *name, size_t keep)
{
	ounze_dl_module *m = lookup(name);
	for (size_t n = strlen(name); !m && n > keep; n--)
		if (name[n] == '_' || name[n] == '.') { name[n] = 0; m = lookup(name); }
	return m;
}

/* "xatrix/game_aarch64" matches a module named "xatrix/game" (Quake II's mission packs all call their library
 * "game"), then "game_aarch64" or "game". */
static ounze_dl_module *find(const char *file)
{
	char dir[128], base[256], both[400];
	split_name(file, dir, sizeof dir, base, sizeof base);
	ounze_dl_module *m = NULL;
	if (dir[0])
	{
		snprintf(both, sizeof both, "%s/%s", dir, base);
		m = lookup_trimmed(both, strlen(dir) + 1);
	}
	return m ? m : lookup_trimmed(base, 0);
}

static void fresh_data(ounze_dl_module *m)
{
	if (!m->data_start || !m->data_end) return;
	size_t n = (size_t)((char *)m->data_end - (char *)m->data_start);
	if (!m->loaded_before)
	{
		/* First load: keep the initial values for later loads. */
		if (!m->data_copy && n) { m->data_copy = malloc(n); if (m->data_copy) memcpy(m->data_copy, m->data_start, n); }
		return;
	}
	if (m->data_copy) memcpy(m->data_start, m->data_copy, n);
	if (m->bss_start && m->bss_end) memset(m->bss_start, 0, (size_t)((char *)m->bss_end - (char *)m->bss_start));
}

void *ounze_dlopen(const char *file, int mode)
{
	(void)mode;
	if (!file) { snprintf(s_error, sizeof s_error, "dlopen(NULL) is not supported here"); return NULL; }
	ounze_dl_module *m = find(file);
	if (!m)
	{
		snprintf(s_error, sizeof s_error, "%s: no such module in this program", file);
		DL_LOG("dl: %s\n", s_error);
		return NULL;
	}
	if (m->refs == 0) fresh_data(m);
	m->refs++;
	m->loaded_before = true;
	DL_LOG("dl: %s -> linked module %s (%zu symbols)\n", file, m->name, m->count);
	return m;
}

void *ounze_dlsym(void *handle, const char *name)
{
	ounze_dl_module *m = (ounze_dl_module *)handle;
	if (!m || !name) { snprintf(s_error, sizeof s_error, "dlsym: no module"); return NULL; }
	/* A leading underscore (old a.out habit: "_GetGameAPI") is tried without it as well. */
	size_t lo, hi;
	for (int pass = 0; pass < 2; pass++)
	{
		const char *want = pass == 0 ? name : name + (name[0] == '_');
		if (pass == 1 && want == name) break;
		lo = 0; hi = m->count;
		while (lo < hi)
		{
			size_t mid = (lo + hi) / 2;
			int c = strcmp(m->symbols[mid].name, want);
			if (c == 0) return m->symbols[mid].addr;
			if (c < 0) lo = mid + 1; else hi = mid;
		}
	}
	snprintf(s_error, sizeof s_error, "%s: no symbol %s", m->name, name);
	return NULL;
}

int ounze_dlclose(void *handle)
{
	ounze_dl_module *m = (ounze_dl_module *)handle;
	if (m && m->refs > 0) m->refs--;
	return 0;
}

char *ounze_dlerror(void)
{
	if (!s_error[0]) return NULL;
	static char out[256];
	snprintf(out, sizeof out, "%s", s_error);
	s_error[0] = 0;
	return out;
}

void ounze_dl_report(void)
{
	for (ounze_dl_module *m = s_modules; m; m = m->next)
		DL_LOG("dl: module %s, %zu symbols%s\n", m->name, m->count, m->data_start ? ", resettable" : "");
}
