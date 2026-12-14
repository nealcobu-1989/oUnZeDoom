/* libounze - the "Other games" registry. See ounze_registry.h.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "ounze/ounze.h"
#include "ounze/ounze_i18n.h"
#include "ounze/ounze_registry.h"

#define HEADER "# ounze registry 1\n"

static void clean(char *dst, size_t size, const char *src)
{
	/* No tabs or line breaks inside a field. */
	size_t n = 0;
	for (; src && *src && n + 1 < size; src++) dst[n++] = (*src == '\t' || *src == '\n' || *src == '\r') ? ' ' : *src;
	dst[n] = 0;
}

static int split_fields(char *line, char **f, int max)
{
	int n = 0;
	char *p = line;
	while (n < max)
	{
		f[n++] = p;
		char *t = strchr(p, '\t');
		if (!t) break;
		*t = 0;
		p = t + 1;
	}
	char *nl = strpbrk(f[n - 1], "\r\n");
	if (nl) *nl = 0;
	return n;
}

static void field(char *dst, size_t size, const char *src) { snprintf(dst, size, "%s", src ? src : ""); }

int ounze_registry_read(ounze_registry_entry *out, int max, bool skip_self)
{
	FILE *f = fopen(OUNZE_REGISTRY_PATH, "r");
	if (!f) return 0;
	char line[1024];
	int n = 0;
	while (n < max && fgets(line, sizeof line, f))
	{
		if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
		char *fl[8];
		if (split_fields(line, fl, 8) < 6) continue;
		if (skip_self && strcmp(fl[0], ounze_engine()) == 0) continue;
		ounze_registry_entry *e = &out[n++];
		field(e->engine, sizeof e->engine, fl[0]);
		field(e->engine_title, sizeof e->engine_title, fl[1]);
		field(e->nro, sizeof e->nro, fl[2]);
		field(e->root, sizeof e->root, fl[3]);
		field(e->game_id, sizeof e->game_id, fl[4]);
		field(e->game_title, sizeof e->game_title, fl[5]);
	}
	fclose(f);
	return n;
}

bool ounze_registry_publish(const ounze_registry_game *games, int count)
{
	ounze_mkdirs("sdmc:/switch/ounze/");
	/* Keep the other engines' lines as they are. */
	char *keep = NULL;
	size_t keep_len = 0;
	FILE *f = fopen(OUNZE_REGISTRY_PATH, "r");
	if (f)
	{
		char line[1024], copy[1024];
		while (fgets(line, sizeof line, f))
		{
			if (line[0] == '#') continue;
			snprintf(copy, sizeof copy, "%s", line);
			char *fl[8];
			if (split_fields(copy, fl, 8) < 6 || strcmp(fl[0], ounze_engine()) == 0) continue;
			size_t l = strlen(line);
			char *k = (char *)realloc(keep, keep_len + l + 2);
			if (!k) break;
			keep = k;
			memcpy(keep + keep_len, line, l);
			keep_len += l;
			if (line[l - 1] != '\n') keep[keep_len++] = '\n';
		}
		fclose(f);
	}
	const char *tmp = OUNZE_REGISTRY_PATH ".tmp";
	f = fopen(tmp, "w");
	if (!f) { free(keep); return false; }
	fputs(HEADER, f);
	if (keep) fwrite(keep, 1, keep_len, f);
	free(keep);
	char eng[48], title[64], nro[256], root[160], id[64], gt[96];
	clean(eng, sizeof eng, ounze_engine());
	clean(title, sizeof title, ounze_title());
	clean(nro, sizeof nro, ounze_self_path());
	clean(root, sizeof root, ounze_root());
	for (int i = 0; i < count; i++)
	{
		clean(id, sizeof id, games[i].id);
		clean(gt, sizeof gt, games[i].title);
		fprintf(f, "%s\t%s\t%s\t%s\t%s\t%s\n", eng, title, nro, root, id, gt);
	}
	bool ok = fclose(f) == 0;
	if (ok)
	{
		remove(OUNZE_REGISTRY_PATH);
		ok = rename(tmp, OUNZE_REGISTRY_PATH) == 0;
	}
	ounze_log("Registry: %d game(s) of %s published (%s)\n", count, eng, ok ? "ok" : "failed");
	return ok;
}

int ounze_registry_start(const ounze_registry_entry *e, char *msg, size_t msg_size)
{
	char args[160];
	snprintf(args, sizeof args, "--ounze-game \"%s\" --ounze-from \"%s\"", e->game_id, ounze_engine());
	if (access(e->nro, F_OK) != 0)
	{
		ounze_trf(msg, msg_size, "{0} is not on the SD card any more: {1}", e->engine_title, e->nro, NULL);
		return OUNZE_REG_FAILED;
	}
	if (ounze_can_chain() && ounze_chain(e->nro, args))
	{
		ounze_trf(msg, msg_size, "Starting {0} in {1}...", e->game_title, e->engine_title, NULL);
		return OUNZE_REG_CHAINED;
	}
	char path[256];
	snprintf(path, sizeof path, "%sprofiles/", e->root);
	ounze_mkdirs(path);
	snprintf(path, sizeof path, "%sprofiles/_pending.txt", e->root);
	FILE *f = fopen(path, "w");
	if (!f)
	{
		ounze_trf(msg, msg_size, "Could not write {0}", path, NULL);
		return OUNZE_REG_FAILED;
	}
	fprintf(f, "game=%s\nfrom=%s\n", e->game_id, ounze_engine());
	fclose(f);
	ounze_trf(msg, msg_size, "Open {0} from the homebrew menu: it will start {1}.", e->engine_title, e->game_title, NULL);
	return OUNZE_REG_PENDING;
}

bool ounze_registry_take_pending(char *game_id, size_t size)
{
	char path[256];
	FILE *f = fopen(ounze_path(path, sizeof path, "profiles/_pending.txt"), "r");
	if (!f) return false;
	char line[256];
	bool found = false;
	while (fgets(line, sizeof line, f))
		if (strncmp(line, "game=", 5) == 0)
		{
			char *nl = strpbrk(line, "\r\n");
			if (nl) *nl = 0;
			snprintf(game_id, size, "%s", line + 5);
			found = game_id[0] != 0;
		}
	fclose(f);
	remove(path);
	return found;
}
