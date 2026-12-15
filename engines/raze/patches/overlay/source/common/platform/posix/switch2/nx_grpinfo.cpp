// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_grpinfo.cpp - which Build games are in a folder (see nx_grpinfo.h). Follows the rules of Raze's searchpaths.cpp
// (GrpScan, CheckAddon) for files on disk; archives that are only recognised by their contents are left to Raze.
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <algorithm>
#include <map>
#include <set>
#include <miniz.h>   // Raze's miniz (its precompiled header has it too; zlib.h would clash with it)
#include "nx_grpinfo.h"

using std::string;
using std::vector;

namespace nxgrp
{
namespace
{
struct Info
{
	string name, gameid;
	uint32_t crc = 0, dependency = 0, flags = 0;
	long long size = 0;
	bool addon = false;
	vector<string> mustcontain;
};
vector<Info> g_table;

struct Cached { long long size; long long mtime; uint32_t crc; };
std::map<string, Cached> g_cache;
bool g_cacheDirty = false;

// ---------------------------------------------------------------- a small tokenizer for grpinfo.txt
struct Tok { int kind; string s; };   // kind: 'i' identifier, 's' string, 'n' number, or the punctuation itself
vector<Tok> tokenize(const string &t)
{
	vector<Tok> out;
	size_t i = 0, n = t.size();
	while (i < n)
	{
		char c = t[i];
		if (isspace((unsigned char)c)) { i++; continue; }
		if (c == '/' && i + 1 < n && t[i + 1] == '/') { while (i < n && t[i] != '\n') i++; continue; }
		if (c == '/' && i + 1 < n && t[i + 1] == '*') { i += 2; while (i + 1 < n && !(t[i] == '*' && t[i + 1] == '/')) i++; i += 2; continue; }
		if (c == '"')
		{
			string s; i++;
			while (i < n && t[i] != '"') { if (t[i] == '\\' && i + 1 < n) i++; s += t[i++]; }
			i++;
			out.push_back({ 's', s });
			continue;
		}
		if (isdigit((unsigned char)c) || (c == '-' && i + 1 < n && isdigit((unsigned char)t[i + 1])))
		{
			size_t j = i + 1;
			while (j < n && (isalnum((unsigned char)t[j]))) j++;
			out.push_back({ 'n', t.substr(i, j - i) });
			i = j;
			continue;
		}
		if (isalpha((unsigned char)c) || c == '_')
		{
			size_t j = i + 1;
			while (j < n && (isalnum((unsigned char)t[j]) || t[j] == '_')) j++;
			out.push_back({ 'i', t.substr(i, j - i) });
			i = j;
			continue;
		}
		out.push_back({ c, string(1, c) });
		i++;
	}
	return out;
}

const std::map<string, uint32_t> &flagNames()
{
	static const std::map<string, uint32_t> m = {
		{ "GAMEFLAG_DUKE", 0x1 }, { "GAMEFLAG_NAM", 0x2 }, { "GAMEFLAG_NAPALM", 0x4 }, { "GAMEFLAG_WW2GI", 0x8 },
		{ "GAMEFLAG_ADDON", 0x10 }, { "GAMEFLAG_SHAREWARE", 0x20 }, { "GAMEFLAG_DUKEBETA", 0x60 }, { "GAMEFLAG_PLUTOPAK", 0x80 },
		{ "GAMEFLAG_RR", 0x100 }, { "GAMEFLAG_RRRA", 0x200 }, { "GAMEFLAG_BLOOD", 0x800 }, { "GAMEFLAG_SW", 0x1000 },
		{ "GAMEFLAG_POWERSLAVE", 0x2000 }, { "GAMEFLAG_EXHUMED", 0x4000 }, { "GAMEFLAG_WORLDTOUR", 0x8000 },
		{ "GAMEFLAG_DUKEDC", 0x10000 }, { "GAMEFLAG_DUKENW", 0x20000 }, { "GAMEFLAG_DUKEVACA", 0x40000 },
		{ "GAMEFLAG_BLOODCP", 0x80000 }, { "GAMEFLAG_ROUTE66", 0x100000 }, { "GAMEFLAG_SWWANTON", 0x200000 },
		{ "GAMEFLAG_SWTWINDRAG", 0x400000 },
	};
	return m;
}

uint32_t number(const string &s) { return (uint32_t)strtoull(s.c_str(), nullptr, 0); }

string lower(string s) { for (auto &c : s) c = (char)tolower((unsigned char)c); return s; }

bool file_exists_ci(const string &path)
{
	struct stat st;
	if (stat(path.c_str(), &st) == 0) return true;   // FAT and exFAT on the SD card ignore case anyway
	return false;
}

uint32_t file_crc(const string &path, long long size, long long mtime)
{
	auto it = g_cache.find(path);
	if (it != g_cache.end() && it->second.size == size && it->second.mtime == mtime) return it->second.crc;
	FILE *f = fopen(path.c_str(), "rb");
	if (!f) return 0;
	static unsigned char buf[1 << 16];
	mz_ulong crc = MZ_CRC32_INIT;
	size_t r;
	while ((r = fread(buf, 1, sizeof buf, f)) > 0) crc = mz_crc32(crc, buf, r);
	fclose(f);
	g_cache[path] = { size, mtime, (uint32_t)crc };
	g_cacheDirty = true;
	return (uint32_t)crc;
}

struct FileInfo { string path; long long size; long long mtime; };
void list_tree(const string &dir, int depth, vector<FileInfo> &out)
{
	DIR *d = opendir(dir.c_str());
	if (!d) return;
	while (dirent *e = readdir(d))
	{
		if (e->d_name[0] == '.') continue;
		string p = dir + "/" + e->d_name;
		struct stat st;
		if (stat(p.c_str(), &st) != 0) continue;
		if (S_ISDIR(st.st_mode)) { if (depth > 0) list_tree(p, depth - 1, out); }
		else out.push_back({ p, (long long)st.st_size, (long long)st.st_mtime });
	}
	closedir(d);
}

string dir_of(const string &p) { size_t s = p.rfind('/'); return s == string::npos ? "" : p.substr(0, s); }
}

// ---------------------------------------------------------------- table

int LoadTable(const string &file)
{
	FILE *f = fopen(file.c_str(), "rb");
	if (!f) return 0;
	string text;
	char buf[4096];
	size_t r;
	while ((r = fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, r);
	fclose(f);

	vector<Tok> t = tokenize(text);
	std::map<string, uint32_t> crcs;
	int count = 0;
	size_t i = 0;
	auto value = [&](size_t &j, string &out) -> bool {
		if (j >= t.size()) return false;
		if (t[j].kind == 's' || t[j].kind == 'n' || t[j].kind == 'i') { out = t[j++].s; return true; }
		return false;
	};
	while (i < t.size())
	{
		if (t[i].kind != 'i') { i++; continue; }
		string head = t[i].s;
		if (!strcasecmp(head.c_str(), "CRC") && i + 1 < t.size() && t[i + 1].kind == '{')
		{
			i += 2;
			while (i + 1 < t.size() && t[i].kind != '}')
			{
				if (t[i].kind == 'i' && t[i + 1].kind == 'n') { crcs[t[i].s] = number(t[i + 1].s); i += 2; }
				else i++;
			}
			i++;
			continue;
		}
		if ((!strcasecmp(head.c_str(), "grpinfo") || !strcasecmp(head.c_str(), "addon")) && i + 1 < t.size() && t[i + 1].kind == '{')
		{
			Info info;
			info.addon = !strcasecmp(head.c_str(), "addon");
			i += 2;
			while (i < t.size() && t[i].kind != '}')
			{
				if (t[i].kind != 'i') { i++; continue; }
				string key = lower(t[i++].s);
				if (key == "loaddirectory") continue;
				vector<string> vals;
				string v;
				if (!value(i, v)) continue;
				vals.push_back(v);
				while (i < t.size() && (t[i].kind == ',' || t[i].kind == '|'))
				{
					i++;
					if (value(i, v)) vals.push_back(v);
				}
				auto resolve = [&](const string &s) -> uint32_t {
					auto it = crcs.find(s);
					return it != crcs.end() ? it->second : number(s);
				};
				if (key == "name") info.name = vals[0];
				else if (key == "gameid") info.gameid = vals[0];
				else if (key == "size") info.size = strtoll(vals[0].c_str(), nullptr, 0);
				else if (key == "crc") info.crc = resolve(vals[0]);
				else if (key == "dependency") info.dependency = resolve(vals[0]);
				else if (key == "mustcontain") info.mustcontain = vals;
				else if (key == "flags")
					for (auto &fl : vals) { auto it = flagNames().find(fl); info.flags |= it != flagNames().end() ? it->second : number(fl); }
			}
			i++;
			g_table.push_back(info);
			count++;
			continue;
		}
		i++;
	}
	return count;
}

void LoadCache(const string &file)
{
	g_cache.clear();
	FILE *f = fopen(file.c_str(), "r");
	if (!f) return;
	char line[1200];
	while (fgets(line, sizeof line, f))
	{
		string l = line;
		while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
		size_t c = l.rfind('|'); if (c == string::npos) continue;
		size_t b = l.rfind('|', c - 1); if (b == string::npos) continue;
		size_t a = l.rfind('|', b - 1); if (a == string::npos) continue;
		g_cache[l.substr(0, a)] = { atoll(l.substr(a + 1, b - a - 1).c_str()), atoll(l.substr(b + 1, c - b - 1).c_str()),
			(uint32_t)strtoul(l.substr(c + 1).c_str(), nullptr, 16) };
	}
	fclose(f);
	g_cacheDirty = false;
}

void SaveCache(const string &file)
{
	if (!g_cacheDirty) return;
	FILE *f = fopen(file.c_str(), "w");
	if (!f) return;
	for (auto &e : g_cache) fprintf(f, "%s|%lld|%lld|%08x\n", e.first.c_str(), e.second.size, e.second.mtime, e.second.crc);
	fclose(f);
	g_cacheDirty = false;
}

// ---------------------------------------------------------------- scanning

vector<Entry> ScanFolder(const string &folder)
{
	vector<Entry> out;
	vector<FileInfo> files;
	list_tree(folder, 3, files);
	std::set<long long> sizes;
	for (auto &g : g_table) if (g.crc && g.size) sizes.insert(g.size);

	struct Found { const Info *info; string file; };
	vector<Found> mains;
	for (auto &fi : files)
	{
		if (!sizes.count(fi.size)) continue;
		uint32_t crc = file_crc(fi.path, fi.size, fi.mtime);
		for (auto &g : g_table)
			if (g.crc && g.size == fi.size && g.crc == crc) { mains.push_back({ &g, fi.path }); break; }
	}
	std::set<uint32_t> present;
	for (auto &m : mains) present.insert(m.info->crc);
	std::set<string> seen;
	auto add = [&](const Info &g, const string &file, bool addon) {
		string key = lower(g.gameid.empty() ? g.name : g.gameid);
		if (seen.count(key)) return;
		seen.insert(key);
		Entry e;
		e.name = g.name; e.gameid = g.gameid; e.file = file; e.folder = folder;
		e.flags = g.flags; e.crc = g.crc; e.dependency = g.dependency;
		e.addon = addon || g.dependency != 0;
		e.missingBase = g.dependency != 0 && !present.count(g.dependency);
		e.family = FamilyOf(g.flags);
		out.push_back(e);
	};
	for (auto &m : mains)
	{
		add(*m.info, m.file, false);
		// Add-ons recognised by the files they contain beside the base game (Raze's CheckAddon).
		for (auto &a : g_table)
		{
			if (!a.addon || a.dependency != m.info->crc || a.mustcontain.empty()) continue;
			bool all = true;
			for (auto &fn : a.mustcontain) if (!file_exists_ci(dir_of(m.file) + "/" + fn)) { all = false; break; }
			if (all) add(a, m.file, true);
		}
		// Blood episodes beside the game in addons/<name>/ with their own .INI, as Blood: Refreshed Supply ships
		// Marrow and Death Wish (classic Build maps; Cryptic Passage is the grpinfo add-on above).
		if (FamilyOf(m.info->flags) == F_BLOOD)
		{
			string addons = dir_of(m.file) + "/addons";
			if (DIR *d = opendir(addons.c_str()))
			{
				vector<string> names;
				while (dirent *e = readdir(d)) if (e->d_name[0] != '.') names.push_back(e->d_name);
				closedir(d);
				std::sort(names.begin(), names.end());
				for (auto &n : names)
				{
					string sub = addons + "/" + n;
					DIR *sd = opendir(sub.c_str());
					if (!sd) continue;
					string ini;
					while (dirent *e = readdir(sd))
					{
						string fn = e->d_name;
						if (fn.size() > 4 && !strcasecmp(fn.c_str() + fn.size() - 4, ".ini") && strcasecmp(fn.c_str(), "CRYPTIC.INI")) { ini = fn; break; }
					}
					closedir(sd);
					if (ini.empty()) continue;
					string key = lower("episode:" + n);
					if (seen.count(key)) continue;
					seen.insert(key);
					Entry e;
					e.name = "BLOOD: " + n;
					e.gameid = m.info->gameid;
					e.file = m.file; e.folder = folder;
					e.flags = m.info->flags; e.crc = m.info->crc; e.dependency = m.info->crc;
					e.addon = true;
					e.family = F_BLOOD;
					e.episodeDir = sub; e.episodeIni = ini;
					out.push_back(e);
				}
			}
		}
	}
	// Base games first, then their add-ons, each group by name.
	std::stable_sort(out.begin(), out.end(), [](const Entry &a, const Entry &b) {
		if (a.family != b.family) return a.family < b.family;
		if (a.addon != b.addon) return !a.addon;
		return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
	});
	if (out.empty())
	{
		// Nothing known: if the folder has something that looks like game data, offer it anyway and let Raze decide
		// (a version Raze knows by its contents, a zipped add-on, a total conversion with its own .grpinfo).
		for (auto &fi : files)
		{
			string l = lower(fi.path);
			auto ends = [&](const char *x) { size_t n = strlen(x); return l.size() >= n && l.compare(l.size() - n, n, x) == 0; };
			if (ends(".grp") || ends(".rff") || ends(".zip") || ends(".pk3") || ends(".grpinfo") || ends(".ssi"))
			{
				Entry e;
				size_t s = folder.rfind('/');
				e.name = s == string::npos ? folder : folder.substr(s + 1);
				e.folder = folder;
				e.file = fi.path;
				e.guessed = true;
				out.push_back(e);
				break;
			}
		}
	}
	return out;
}

// ---------------------------------------------------------------- families

Family FamilyOf(uint32_t flags)
{
	if (flags & 0x800) return F_BLOOD;
	if (flags & 0x1000) return F_SW;
	if (flags & 0x6000) return F_EXHUMED;
	if (flags & 0x300) return F_REDNECK;
	if (flags & 0x6) return F_NAM;
	if (flags & 0x8) return F_WW2GI;
	if (flags & 0x1) return F_DUKE;
	return F_UNKNOWN;
}

const char *FamilyName(Family f)
{
	static const char *n[F_COUNT] = { "Build game", "Duke Nukem 3D", "NAM", "World War II GI", "Redneck Rampage", "Blood",
		"Shadow Warrior", "Exhumed / PowerSlave" };
	return n[f < F_COUNT ? f : 0];
}

const char *FamilyTag(Family f)
{
	static const char *n[F_COUNT] = { "BUILD", "DUKE 3D", "NAM", "WW2 GI", "REDNECK", "BLOOD", "SHADOW WARRIOR", "EXHUMED" };
	return n[f < F_COUNT ? f : 0];
}

void FamilyColor(Family f, uint8_t &r, uint8_t &g, uint8_t &b)
{
	static const uint8_t c[F_COUNT][3] = {
		{ 170, 160, 150 }, { 255, 200, 60 }, { 140, 170, 90 }, { 170, 150, 110 }, { 210, 150, 90 }, { 220, 40, 40 },
		{ 230, 90, 60 }, { 220, 180, 90 } };
	int i = f < F_COUNT ? f : 0;
	r = c[i][0]; g = c[i][1]; b = c[i][2];
}
}
