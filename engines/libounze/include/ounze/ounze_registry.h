/* libounze - the "Other games" registry shared by all oUnZe engines: sdmc:/switch/ounze/registry.txt.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 *
 * Each engine writes the games it found (and where its NRO is) when its launcher scans the SD card. Every engine's
 * launcher shows the other engines' games in its "Other games" tab. Starting one chains to that NRO when the loader
 * allows it (ounze_can_chain), else leaves a pending start in the other engine's folder and tells the player to open
 * that engine from the homebrew menu.
 *
 * File format (UTF-8 text): a first line "# ounze registry 1", then one game per line, fields separated by tabs:
 *   engine  engine_title  nro_path  engine_root  game_id  game_title
 * Lines of one engine are replaced together. Unknown later fields are ignored.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OUNZE_REGISTRY_PATH "sdmc:/switch/ounze/registry.txt"

typedef struct ounze_registry_entry
{
	char engine[48];
	char engine_title[64];
	char nro[256];
	char root[160];
	char game_id[64];
	char game_title[96];
} ounze_registry_entry;

typedef struct ounze_registry_game { const char *id; const char *title; } ounze_registry_game;

/* Replaces this engine's lines (ounze_engine(), ounze_title(), ounze_self_path(), ounze_root()). */
bool ounze_registry_publish(const ounze_registry_game *games, int count);
/* Reads every line; with skip_self, this engine's lines are left out. Returns how many were stored. */
int ounze_registry_read(ounze_registry_entry *out, int max, bool skip_self);
/* Starting a game of another engine. OUNZE_REG_CHAINED: the NRO starts when this program returns from main (quit
 * now). OUNZE_REG_PENDING: written to the other engine's profiles/_pending.txt; msg says what to open. */
enum { OUNZE_REG_FAILED, OUNZE_REG_CHAINED, OUNZE_REG_PENDING };
int ounze_registry_start(const ounze_registry_entry *e, char *msg, size_t msg_size);
/* An engine's launcher: the game a pending start asks for (removes the file). True when there was one. */
bool ounze_registry_take_pending(char *game_id, size_t size);

#ifdef __cplusplus
}
#endif
