// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_grpinfo.h - which Build games are in a folder, for the launcher.
//
// Reads Raze's own detection table (engine/grpinfo.txt, copied into the romfs at build time) and identifies the
// game files the same way Raze does: by size and CRC32, and add-ons by the files they must contain next to their base
// game. Only what the launcher needs: names, game ids and the family for colours. The engine itself repeats the
// detection when it starts (it is given -nxgamedir and -nxgame), so a mistake here can only mislabel an entry.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace nxgrp
{
enum Family { F_UNKNOWN, F_DUKE, F_NAM, F_WW2GI, F_REDNECK, F_BLOOD, F_SW, F_EXHUMED, F_COUNT };

struct Entry
{
	std::string name;        // "BLOOD: One Unit Whole Blood"
	std::string gameid;      // "Blood" (may be empty)
	std::string file;        // the file that identified it (full path); for add-ons, the base game's file
	std::string folder;      // the folder in games/ it was found in (full path)
	uint32_t flags = 0;      // GAMEFLAG_*
	uint32_t crc = 0, dependency = 0;
	bool addon = false;      // needs a base game (Cryptic Passage, Duke it out in D.C...)
	bool missingBase = false;// an add-on whose base game is not in the same folder
	bool guessed = false;    // nothing known was found: the folder is passed as is and Raze decides
	std::string episodeDir;  // Blood episode in addons/<name>/ with its own .INI (Marrow, Death Wish): loaded with
	std::string episodeIni;  // -file <episodeDir> -ini <episodeIni> on top of the base game
	Family family = F_UNKNOWN;
};

// Loads the detection table(s). Returns how many entries were read.
int LoadTable(const std::string &grpinfoFile);
// Cache of CRCs (path|size|mtime|crc), so big files are only read once.
void LoadCache(const std::string &file);
void SaveCache(const std::string &file);
// Everything identified in one folder (and up to three levels below it).
std::vector<Entry> ScanFolder(const std::string &folder);

const char *FamilyName(Family f);        // "Blood", "Duke Nukem 3D"...
const char *FamilyTag(Family f);         // short tag for chips: "BLOOD", "DUKE 3D"...
void FamilyColor(Family f, uint8_t &r, uint8_t &g, uint8_t &b);
Family FamilyOf(uint32_t flags);
}
