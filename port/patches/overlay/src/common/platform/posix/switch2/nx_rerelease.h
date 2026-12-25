// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_rerelease.h - the launcher's knowledge of store editions that need more than a plain IWAD:
//   - Heretic + Hexen (Nightdive/id, 2025): heretic_ex.wad, heretic_fr.wad (Faith Renewed), hexen_ex.wad,
//     hexdd.wad, hexdd_ex.wad, hexen_vog.wad (Vestiges of Grandeur). Their new content needs a community patch:
//     hh_patch_*.pk3 (github.com/trzejos/heretic-hexen-zdpatches, made for UZDoom) or, for Hexen,
//     Nightdive-Hexen-Patch.pk3 (forum.zdoom.org).
//   - Doom 64 CE (needs UZDoom 5.0+): DOOM64.CE.ipk3 with the DOOM64.WAD its installer patched.
//   - Strife: Veteran Edition: sve.wad, which needs strife1.wad (and voices.wad) beside it.
#pragma once
#include <string>
#include <vector>
#include "nx_wadinfo.h"

namespace nxrr
{
struct Companion
{
	const char *file;        // lower-case file name
	const char *title;       // English, translated by the launcher
	nxwad::Game game;
	const char *base;        // the base game's file
	int patches;             // which patch set it needs (0 = none)
};

// A level pack of a re-release, by file name; nullptr if it is not one.
const Companion *Find(const std::string &file);
// A community patch file (kept out of the mods list: the launcher adds it where it is needed).
bool IsPatch(const std::string &file);
// Files the launcher does not list: test maps, and DOOM64.WAD (Doom 64 CE loads it).
bool IsHidden(const std::string &file);
// Remembers the patch files found on the SD card (file name and full path).
void ClearPatches();
void AddPatch(const std::string &file, const std::string &path);
// The patch files a level pack needs, in load order (after the level pack). Empty and *missing set (the names to
// copy, in English) when they are not on the SD card.
std::vector<std::string> PatchFiles(const Companion &c, std::string *missing);
bool IsDoom64CE(const std::string &file);
}
