// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_wadinfo.h - identifies base games (IWADs) and works out which game a mod is made for,
// by reading WAD directories, PK3/ZIP central directories and a few text lumps.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace nxwad
{
enum Game
{
	G_UNKNOWN,      // could not tell (works with anything, no warnings)
	G_DOOM_ANY,     // gameplay mod for any Doom game
	G_DOOM1,        // Doom episodes 1-3
	G_DOOM1_ULT,    // needs episode 4 or later (The Ultimate Doom)
	G_DOOM2,        // MAPxx levels for Doom II
	G_HERETIC,
	G_HEXEN,
	G_STRIFE,
	G_CHEX,
	G_OTHER,        // a standalone game (HACX, .ipk3 games...)
	G_COUNT
};

enum Kind { K_UNKNOWN, K_IWAD, K_MOD };

struct Info
{
	Kind kind = K_UNKNOWN;
	Game game = G_UNKNOWN;
	std::string title;      // base games: "Doom II: Hell on Earth"
	int maps = 0;           // number of levels inside
	bool tc = false;        // levels with their own weapons/monsters (total conversion)
	bool thumb = false;     // a title picture was found (see LoadThumb)
};

// Title pictures need a palette when they are in Doom's own format: base games are
// registered so a level pack can borrow the palette of a matching game.
void RegisterIwad(const std::string &path, Game g);
void SetThumbDir(const std::string &dir);
// RGBA, not premultiplied. doomAspect: a 320x200-style picture meant to be shown at 4:3.
bool LoadThumb(const std::string &path, std::vector<uint8_t> &rgba, int &w, int &h, bool &doomAspect);

// Looks at one file or one mod folder. Results are cached in cacheFile by name, size and date.
Info Scan(const std::string &path, bool folder);
void LoadCache(const std::string &cacheFile);
void SaveCache(const std::string &cacheFile);

// 0 = fine, 1 = the mod is made for another game, 2 = can't tell
int Compat(Game mod, Game iwad);
const char *Tag(Game g);            // short label: "DOOM II"
const char *Needs(Game g);          // "Doom II", for "needs Doom II"
void GameColor(Game g, uint8_t &r, uint8_t &gr, uint8_t &b);
}
