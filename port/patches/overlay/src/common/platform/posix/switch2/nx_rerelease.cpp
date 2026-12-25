// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_rerelease.cpp - see nx_rerelease.h.
#include <ctype.h>
#include <string.h>
#include <map>
#include "nx_rerelease.h"

namespace nxrr
{
namespace
{
enum { P_NONE, P_HERETIC_EX, P_HERETIC_FR, P_HEXEN_EX, P_HEXDD_EX, P_HEXEN_VOG };

const Companion k_companions[] = {
	{ "heretic_ex.wad", "Heretic (2025 enhanced maps)", nxwad::G_HERETIC, "heretic.wad", P_HERETIC_EX },
	{ "heretic_fr.wad", "Heretic: Faith Renewed", nxwad::G_HERETIC, "heretic.wad", P_HERETIC_FR },
	{ "hexen_ex.wad", "Hexen (2025 enhanced maps)", nxwad::G_HEXEN, "hexen.wad", P_HEXEN_EX },
	{ "hexdd.wad", "Hexen: Deathkings of the Dark Citadel", nxwad::G_HEXEN, "hexen.wad", P_NONE },
	{ "hexdd_ex.wad", "Deathkings (2025 enhanced maps)", nxwad::G_HEXEN, "hexen.wad", P_HEXDD_EX },
	{ "hexen_vog.wad", "Hexen: Vestiges of Grandeur", nxwad::G_HEXEN, "hexen.wad", P_HEXEN_VOG },
};

// Patch sets, in order of preference: the hh_patch files (made for UZDoom) first; for Hexen, Nightdive-Hexen-Patch.
struct Set { const char *files[3]; };
const std::vector<Set> &sets_for(int p)
{
	static const std::map<int, std::vector<Set>> m = {
		{ P_HERETIC_EX, { { { "hh_patch_common", "hh_patch_heretic", nullptr } } } },
		{ P_HERETIC_FR, { { { "hh_patch_common", "hh_patch_fr", nullptr } } } },
		{ P_HEXEN_EX, { { { "hh_patch_common", "hh_patch_hexen", nullptr } }, { { "nightdive-hexen-patch", nullptr, nullptr } } } },
		{ P_HEXDD_EX, { { { "hh_patch_common", "hh_patch_hexdd", nullptr } }, { { "nightdive-hexen-patch", nullptr, nullptr } } } },
		{ P_HEXEN_VOG, { { { "hh_patch_common", "hh_patch_vog", nullptr } }, { { "nightdive-hexen-patch", nullptr, nullptr } } } },
	};
	static const std::vector<Set> none;
	auto it = m.find(p);
	return it == m.end() ? none : it->second;
}

std::map<std::string, std::string> g_patches;   // stem as matched ("hh_patch_vog") -> full path

std::string lower(std::string s)
{
	for (auto &c : s) c = char(tolower((unsigned char)c));
	return s;
}

std::string stem(const std::string &file)
{
	std::string l = lower(file);
	size_t d = l.rfind('.');
	return d == std::string::npos ? l : l.substr(0, d);
}

// "hh_patch_vog-1.2" and "Nightdive-Hexen-Patch (1)" still count as hh_patch_vog and nightdive-hexen-patch.
std::string patch_key(const std::string &file)
{
	std::string l = lower(file);
	if (l.size() < 5 || l.compare(l.size() - 4, 4, ".pk3")) return "";
	std::string s = stem(file);
	static const char *const keys[] = { "hh_patch_common", "hh_patch_heretic", "hh_patch_fr", "hh_patch_hexen",
		"hh_patch_hexdd", "hh_patch_vog", "nightdive-hexen-patch" };
	for (const char *k : keys)
	{
		size_t n = strlen(k);
		if (s.compare(0, n, k) == 0 && (s.size() == n || !isalnum((unsigned char)s[n]))) return k;
	}
	return "";
}

const char *display_name(const char *key)
{
	return !strcmp(key, "nightdive-hexen-patch") ? "Nightdive-Hexen-Patch.pk3" : nullptr;
}
} // namespace

const Companion *Find(const std::string &file)
{
	std::string l = lower(file);
	for (const Companion &c : k_companions)
		if (l == c.file) return &c;
	return nullptr;
}

bool IsPatch(const std::string &file) { return !patch_key(file).empty(); }

bool IsHidden(const std::string &file)
{
	std::string l = lower(file);
	// Doom 64 CE: the installer's DOOM64.IWAD and the CE add-on pk3s load with DOOM64.CE.ipk3, not on their own.
	return l == "hextest.wad" || l == "doom64.wad" || l == "doom64.iwad" ||
		l.compare(0, 16, "doom64.ce.addon.") == 0 || l.compare(0, 15, "doom64.ce.maps.") == 0;
}

void ClearPatches() { g_patches.clear(); }

void AddPatch(const std::string &file, const std::string &path)
{
	std::string k = patch_key(file);
	if (!k.empty() && !g_patches.count(k)) g_patches[k] = path;
}

std::vector<std::string> PatchFiles(const Companion &c, std::string *missing)
{
	std::vector<std::string> out;
	const auto &sets = sets_for(c.patches);
	for (const Set &s : sets)
	{
		out.clear();
		bool all = true;
		for (const char *f : s.files)
		{
			if (!f) break;
			auto it = g_patches.find(f);
			if (it == g_patches.end()) { all = false; break; }
			out.push_back(it->second);
		}
		if (all) { if (missing) missing->clear(); return out; }
	}
	out.clear();
	if (missing)
	{
		missing->clear();
		for (size_t i = 0; i < sets.size(); i++)
		{
			std::string one;
			for (const char *f : sets[i].files)
			{
				if (!f) break;
				const char *d = display_name(f);
				one += (one.empty() ? "" : " + ") + (d ? std::string(d) : std::string(f) + ".pk3");
			}
			*missing += (i ? " | " : "") + one;
		}
	}
	return out;
}

bool IsDoom64CE(const std::string &file)
{
	std::string l = lower(file);
	return l.compare(0, 9, "doom64.ce") == 0 && l.size() > 5 && l.compare(l.size() - 5, 5, ".ipk3") == 0;
}
}
