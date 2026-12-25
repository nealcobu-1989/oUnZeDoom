// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// q2_launcher.cpp - the front end of the Quake II port: campaigns of both editions, mods with their maps, options.
// It draws with nx_ui (a libnx framebuffer, FreeType) like oUnZeDoom's launcher, whose look, art and helpers
// (wrap_text, the input repeat, the footer) it reuses; the screens are its own. Its texts go through nx_i18n (11
// languages, nx_i18n_strings.inc).
//
// What it finds on the SD card (sdmc:/switch/quake2/):
//   rerelease/            the 2023 re-release: Q2Game.kpf and baseq2/ (pak0.pak...), as in Steam's "Quake 2/rerelease"
//   rerelease/<mod>/      a mod for the re-release (a folder with .pak/.pkz files or maps/)
//   classic/baseq2/       the original game (pak0.pak, pak1.pak, pak2.pak, video/...) from Steam's "Quake 2/baseq2"
//   classic/xatrix/, classic/rogue/   the original mission packs
//   classic/<mod>/        a data-only mod for the original game
#include <switch.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <zlib.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "nx_hal.h"
#include "nx_i18n.h"
#include "nx_ui.h"
#include "q2_nx.h"
#include "q2_launcher.h"

using std::string;
using std::vector;
using namespace nxui;
using nxi18n::T;
using nxi18n::F;
using nxi18n::N;

namespace {

const string ROOT = NX_ROOT;
const string ASSETS = "romfs:/launcher/";
const string SETTINGS = ROOT + "profiles/_launcher.txt";

bool is_dir(const string &p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
bool is_file(const string &p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode); }
bool ends_with(const string &s, const char *ext)
{
	size_t n = strlen(ext);
	return s.size() >= n && strcasecmp(s.c_str() + s.size() - n, ext) == 0;
}
string lower(string s) { for (auto &c : s) c = char(tolower((unsigned char)c)); return s; }

vector<string> list_dir(const string &path, bool dirs)
{
	vector<string> out;
	DIR *d = opendir(path.c_str());
	if (!d) return out;
	while (dirent *e = readdir(d))
	{
		if (e->d_name[0] == '.') continue;
		string full = path + "/" + e->d_name;
		if (dirs ? is_dir(full) : is_file(full)) out.push_back(e->d_name);
	}
	closedir(d);
	std::sort(out.begin(), out.end(), [](const string &a, const string &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
	return out;
}

bool read_file(const string &path, vector<unsigned char> &out, size_t max = 64u << 20)
{
	FILE *f = fopen(path.c_str(), "rb");
	if (!f) return false;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	bool ok = n > 0 && size_t(n) <= max;
	if (ok) { out.resize(size_t(n)); ok = fread(out.data(), 1, size_t(n), f) == size_t(n); }
	fclose(f);
	return ok;
}

// ---------------------------------------------------------------- PAK and ZIP (pkz, kpf) directories

uint32_t le32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
uint16_t le16(const unsigned char *p) { return uint16_t(p[0] | (p[1] << 8)); }

struct PackEntry { string name; uint32_t offset, size, csize; int method; };

// Quake's PAK: "PACK", directory offset and length; 64-byte entries (56-byte name, offset, length).
bool pak_list(const string &path, vector<PackEntry> &out)
{
	FILE *f = fopen(path.c_str(), "rb");
	if (!f) return false;
	unsigned char h[12];
	bool ok = fread(h, 1, 12, f) == 12 && !memcmp(h, "PACK", 4);
	if (ok)
	{
		uint32_t ofs = le32(h + 4), len = le32(h + 8);
		ok = len % 64 == 0 && len <= (1u << 24) && fseek(f, long(ofs), SEEK_SET) == 0;
		vector<unsigned char> dir(len);
		ok = ok && fread(dir.data(), 1, len, f) == len;
		for (uint32_t i = 0; ok && i < len; i += 64)
		{
			char name[57];
			memcpy(name, &dir[i], 56); name[56] = 0;
			out.push_back({ name, le32(&dir[i + 56]), le32(&dir[i + 60]), le32(&dir[i + 60]), 0 });
		}
	}
	fclose(f);
	return ok;
}

// ZIP: the central directory, found from the end-of-central-directory record.
bool zip_list(const string &path, vector<PackEntry> &out)
{
	FILE *f = fopen(path.c_str(), "rb");
	if (!f) return false;
	fseek(f, 0, SEEK_END);
	long size = ftell(f);
	long tail = size < 65557 ? size : 65557;
	vector<unsigned char> t(size_t(tail > 0 ? tail : 0));
	bool ok = tail >= 22 && fseek(f, size - tail, SEEK_SET) == 0 && fread(t.data(), 1, size_t(tail), f) == size_t(tail);
	long eocd = -1;
	for (long i = tail - 22; ok && i >= 0; i--)
		if (le32(&t[size_t(i)]) == 0x06054b50) { eocd = i; break; }
	if (eocd < 0) { fclose(f); return false; }
	uint32_t cdlen = le32(&t[size_t(eocd) + 12]), cdofs = le32(&t[size_t(eocd) + 16]);
	vector<unsigned char> cd(cdlen);
	ok = cdlen < (1u << 26) && fseek(f, long(cdofs), SEEK_SET) == 0 && fread(cd.data(), 1, cdlen, f) == cdlen;
	for (size_t p = 0; ok && p + 46 <= cd.size() && le32(&cd[p]) == 0x02014b50;)
	{
		uint16_t nlen = le16(&cd[p + 28]), xlen = le16(&cd[p + 30]), clen = le16(&cd[p + 32]);
		if (p + 46 + nlen > cd.size()) break;
		out.push_back({ string((const char *)&cd[p + 46], nlen), le32(&cd[p + 42]), le32(&cd[p + 24]), le32(&cd[p + 20]),
			le16(&cd[p + 10]) });
		p += 46 + nlen + xlen + clen;
	}
	fclose(f);
	return ok;
}

// One file out of a PAK or ZIP (stored or deflated).
bool pack_read(const string &path, const PackEntry &e, bool zip, string &out)
{
	FILE *f = fopen(path.c_str(), "rb");
	if (!f || e.size > (16u << 20)) { if (f) fclose(f); return false; }
	bool ok = true;
	long data = long(e.offset);
	if (zip)
	{
		unsigned char lh[30];
		ok = fseek(f, long(e.offset), SEEK_SET) == 0 && fread(lh, 1, 30, f) == 30 && le32(lh) == 0x04034b50;
		data = long(e.offset) + 30 + le16(lh + 26) + le16(lh + 28);
	}
	vector<unsigned char> c(zip ? e.csize : e.size);
	ok = ok && fseek(f, data, SEEK_SET) == 0 && fread(c.data(), 1, c.size(), f) == c.size();
	fclose(f);
	if (!ok) return false;
	if (!zip || e.method == 0) { out.assign((const char *)c.data(), c.size()); return true; }
	if (e.method != 8) return false;
	out.resize(e.size);
	z_stream z{};
	if (inflateInit2(&z, -MAX_WBITS) != Z_OK) return false;
	z.next_in = c.data(); z.avail_in = uInt(c.size());
	z.next_out = (Bytef *)&out[0]; z.avail_out = uInt(out.size());
	int rc = inflate(&z, Z_FINISH);
	inflateEnd(&z);
	return rc == Z_STREAM_END;
}

bool pack_find(const string &path, const char *name, string &out)
{
	vector<PackEntry> es;
	bool zip = !ends_with(path, ".pak");
	if (!(zip ? zip_list(path, es) : pak_list(path, es))) return false;
	for (auto &e : es)
		if (!strcasecmp(e.name.c_str(), name)) return pack_read(path, e, zip, out);
	return false;
}

// ---------------------------------------------------------------- a small JSON reader (for mapdb.json)

struct Json
{
	enum Kind { NUL, BOOL, NUM, STR, ARR, OBJ } kind = NUL;
	bool b = false;
	string s;
	vector<Json> items;
	vector<std::pair<string, Json>> fields;
	const Json *get(const char *k) const { for (auto &f : fields) if (f.first == k) return &f.second; return nullptr; }
	string str(const char *k) const { const Json *j = get(k); return j && j->kind == STR ? j->s : string(); }
	bool flag(const char *k) const { const Json *j = get(k); return j && j->kind == BOOL && j->b; }
};

struct JsonParser
{
	const char *p, *end;
	int depth = 0;
	void ws() { while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
	bool str(string &out)
	{
		if (p >= end || *p != '"') return false;
		p++;
		while (p < end && *p != '"')
		{
			if (*p == '\\' && p + 1 < end)
			{
				p++;
				char c = *p++;
				if (c == 'n') out += '\n';
				else if (c == 't') out += '\t';
				else if (c == 'u' && p + 4 <= end) { unsigned v = unsigned(strtoul(string(p, 4).c_str(), nullptr, 16)); p += 4;
					if (v < 0x80) out += char(v);
					else if (v < 0x800) { out += char(0xC0 | (v >> 6)); out += char(0x80 | (v & 63)); }
					else { out += char(0xE0 | (v >> 12)); out += char(0x80 | ((v >> 6) & 63)); out += char(0x80 | (v & 63)); } }
				else out += c;
			}
			else out += *p++;
		}
		if (p >= end) return false;
		p++;
		return true;
	}
	bool value(Json &j)
	{
		if (++depth > 64) return false;
		ws();
		if (p >= end) return false;
		bool ok = true;
		if (*p == '{')
		{
			j.kind = Json::OBJ; p++; ws();
			if (p < end && *p == '}') p++;
			else for (;;)
			{
				string k; ws();
				if (!str(k)) { ok = false; break; }
				ws();
				if (p >= end || *p != ':') { ok = false; break; }
				p++;
				j.fields.push_back({ k, Json{} });
				if (!value(j.fields.back().second)) { ok = false; break; }
				ws();
				if (p < end && *p == ',') { p++; continue; }
				if (p < end && *p == '}') { p++; break; }
				ok = false; break;
			}
		}
		else if (*p == '[')
		{
			j.kind = Json::ARR; p++; ws();
			if (p < end && *p == ']') p++;
			else for (;;)
			{
				j.items.push_back(Json{});
				if (!value(j.items.back())) { ok = false; break; }
				ws();
				if (p < end && *p == ',') { p++; continue; }
				if (p < end && *p == ']') { p++; break; }
				ok = false; break;
			}
		}
		else if (*p == '"') { j.kind = Json::STR; ok = str(j.s); }
		else if (!strncmp(p, "true", 4)) { j.kind = Json::BOOL; j.b = true; p += 4; }
		else if (!strncmp(p, "false", 5)) { j.kind = Json::BOOL; p += 5; }
		else if (!strncmp(p, "null", 4)) { p += 4; }
		else { j.kind = Json::NUM; const char *s = p; while (p < end && strchr("+-0123456789.eE", *p)) p++; j.s.assign(s, p); ok = p > s; }
		depth--;
		return ok;
	}
};

// ---------------------------------------------------------------- what can be played

struct Entry
{
	string title;       // shown (already translated, or the mod's folder name)
	string sub;         // one line under it
	int edition;        // NXQ2_RERELEASE or NXQ2_CLASSIC
	string game;        // the "game" cvar (empty = baseq2)
	string command;     // started after the engine is up ("map base1"); empty opens the game's menu
	bool ok = true;     // the data it needs is there
	string missing;     // what is missing
	vector<string> maps;   // mods: their maps, to pick one
	bool bots = false;     // a match against bots, on one of BOT_MAPS
};

// The re-release's deathmatch maps, with the titles of its mapdb.json.
const struct { const char *map, *title; } BOT_MAPS[] = {
	{ "q2dm1", "The Edge" },
	{ "q2dm2", "Tokay's Towers" },
	{ "q2dm3", "The Frag Pipe" },
	{ "q2dm4", "Lost Hallways" },
	{ "q2dm5", "The Pits" },
	{ "q2dm6", "Lava Tomb" },
	{ "q2dm7", "The Slimy Place" },
	{ "q2dm8", "WareHouse" },
	{ "mgdm1", "Misty Heights" },
	{ "xdm1", "Munitions Dump" },
	{ "xdm2", "Deadly Reckoning" },
	{ "xdm3", "Reservoir Stroggs" },
	{ "xdm4", "The Sludge Pit" },
	{ "xdm5", "Stomping Grounds" },
	{ "xdm6", "Hidden Agenda" },
	{ "xdm7", "The XEdge" },
	{ "rdm1", "The Low Road" },
	{ "rdm2", "The High Road" },
	{ "rdm3", "Boxed In" },
	{ "rdm4", "Razor's Edge" },
	{ "rdm5", "Stone Hinge" },
	{ "rdm6", "Nexus" },
	{ "rdm7", "Sewer Citadel" },
	{ "rdm8", "Styx & Stones" },
	{ "rdm9", "Scenic Overlook" },
	{ "rdm10", "Great Divide" },
	{ "rdm11", "Dish It Out" },
	{ "rdm12", "Fall From Grace" },
	{ "rdm13", "Roads to Nowhere" },
	{ "rdm14", "Rogue's Edge" },
	{ "q64/dm1", "Agony" },
	{ "q64/dm2", "Corridors" },
	{ "q64/dm3", "War Room" },
	{ "q64/dm4", "Twists" },
	{ "q64/dm5", "Fortress" },
	{ "q64/dm6", "Cold Steel" },
	{ "q64/dm7", "Mad Dash" },
	{ "q64/dm8", "Dying Halls" },
	{ "q64/dm9", "Empty Space" },
	{ "q64/dm10", "Overflow" },
};
const int N_BOT_MAPS = int(sizeof BOT_MAPS / sizeof BOT_MAPS[0]);

vector<Entry> g_camps, g_mods;
bool g_haveRR, g_haveClassic;
string g_mapdbNote;

// The re-release's units, by the first letters of their start map, when mapdb.json gives no readable name.
string rr_unit_name(const string &id, const string &bsp)
{
	string b = lower(bsp), i = lower(id);
	if (!b.compare(0, 4, "q64/") || i.find("64") != string::npos) return T("Quake II 64");
	if (!b.compare(0, 3, "mgu") || i == "mg" || i.find("machine") != string::npos) return T("Call of the Machine");
	if (b[0] == 'x' || i.find("xatrix") != string::npos || i.find("reckoning") != string::npos) return T("The Reckoning");
	if (b[0] == 'r' || i.find("rogue") != string::npos || i.find("zero") != string::npos) return T("Ground Zero");
	if (!b.compare(0, 4, "base") || i == "base" || i.find("q2") != string::npos) return T("Quake II");
	return id;
}

void read_mapdb()
{
	string text;
	const string base = ROOT + "rerelease/";
	const char *where = nullptr;
	if (is_file(base + "baseq2/mapdb.json")) { vector<unsigned char> d; if (read_file(base + "baseq2/mapdb.json", d)) text.assign(d.begin(), d.end()); where = "baseq2/mapdb.json"; }
	if (text.empty())
		for (const string &pk : list_dir(base + "baseq2", false))
			if (ends_with(pk, ".pak") && pack_find(base + "baseq2/" + pk, "mapdb.json", text)) { where = "baseq2 .pak"; break; }
	if (text.empty() && pack_find(base + "Q2Game.kpf", "mapdb.json", text)) where = "Q2Game.kpf";
	if (text.empty()) { nxhal_log("launcher: no mapdb.json, using the built-in list of campaigns\n"); return; }
	Json root;
	size_t bom = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;   // a UTF-8 byte order mark
	JsonParser jp{ text.data() + bom, text.data() + text.size() };
	if (!jp.value(root) || root.kind != Json::OBJ) { nxhal_log("launcher: mapdb.json (%s) could not be read\n", where); return; }
	const Json *eps = root.get("episodes"), *maps = root.get("maps");
	if (!eps || eps->kind != Json::ARR) return;
	vector<Entry> found;
	for (auto &e : eps->items)
	{
		string id = e.str("id"), name = e.str("name"), cmd = e.str("command");
		string first;
		if (maps && maps->kind == Json::ARR)
			for (auto &m : maps->items)
				if (m.str("episode") == id && m.flag("sp")) { first = m.str("bsp"); break; }
		// Only "map <name>" commands are used as they are: KEX-only commands would mean nothing to Q2PRO.
		if (cmd.compare(0, 4, "map ") && cmd.compare(0, 8, "gamemap ")) cmd.clear();
		if (cmd.empty() && !first.empty()) cmd = "map " + first;
		if (cmd.empty()) continue;
		Entry c;
		// Names that are localisation keys ("$...") get our own name for the unit.
		c.title = (!name.empty() && name[0] != '$') ? name : rr_unit_name(id, first.empty() ? cmd.substr(cmd.find(' ') + 1) : first);
		c.sub = T("Enhanced edition (2023)");
		c.edition = NXQ2_RERELEASE;
		c.command = cmd;
		found.push_back(c);
	}
	nxhal_log("launcher: mapdb.json (%s): %d campaigns\n", where, int(found.size()));
	if (!found.empty()) { g_camps.insert(g_camps.end(), found.begin(), found.end()); g_mapdbNote = where; }
}

// Maps of a mod: maps/*.bsp loose and inside its .pak and .pkz files.
vector<string> mod_maps(const string &dir)
{
	vector<string> maps;
	auto add = [&](string n) {
		n = lower(n);
		if (n.compare(0, 5, "maps/") || !ends_with(n, ".bsp")) return;
		n = n.substr(5, n.size() - 9);
		if (std::find(maps.begin(), maps.end(), n) == maps.end()) maps.push_back(n);
	};
	for (const string &f : list_dir(dir + "/maps", false)) add("maps/" + f);
	for (const string &f : list_dir(dir, false))
	{
		vector<PackEntry> es;
		if (ends_with(f, ".pak") ? pak_list(dir + "/" + f, es) : (ends_with(f, ".pkz") || ends_with(f, ".zip")) ? zip_list(dir + "/" + f, es) : false)
			for (auto &e : es) add(e.name);
	}
	std::sort(maps.begin(), maps.end());
	return maps;
}

bool looks_like_mod(const string &dir)
{
	if (is_dir(dir + "/maps")) return true;
	for (const string &f : list_dir(dir, false))
		if (ends_with(f, ".pak") || ends_with(f, ".pkz")) return true;
	return false;
}

// A mod for the re-release can bring its own mapdb.json, with the name and the first map of its episode.
void mod_episode(const string &dir, Entry &e)
{
	string text;
	vector<unsigned char> d;
	if (is_file(dir + "/mapdb.json")) { if (read_file(dir + "/mapdb.json", d)) text.assign(d.begin(), d.end()); }
	else
		for (const string &f : list_dir(dir, false))
			if (ends_with(f, ".pak") && pack_find(dir + "/" + f, "mapdb.json", text)) break;
	if (text.empty()) return;
	Json root;
	size_t bom = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
	JsonParser jp{ text.data() + bom, text.data() + text.size() };
	const Json *eps = jp.value(root) && root.kind == Json::OBJ ? root.get("episodes") : nullptr;
	if (!eps || eps->kind != Json::ARR) return;
	for (auto &ep : eps->items)
	{
		string cmd = ep.str("command"), name = ep.str("name");
		if (cmd.compare(0, 4, "map ")) continue;
		string first = lower(cmd.substr(4));
		for (const string &m : e.maps)
			if (m == first || (m.size() > first.size() && ends_with(m, ("/" + first).c_str())))   // the game's own units are not in the mod
			{
				e.command = "map " + m;
				if (!name.empty() && name[0] != '$') e.title = name;
				return;
			}
	}
}

void scan()
{
	g_camps.clear(); g_mods.clear(); g_mapdbNote.clear();
	const string rr = ROOT + "rerelease/", cl = ROOT + "classic/";
	g_haveRR = is_file(rr + "baseq2/pak0.pak");
	g_haveClassic = is_file(cl + "baseq2/pak0.pak");
	if (g_haveRR)
	{
		read_mapdb();
		if (g_camps.empty())
		{
			struct { const char *t, *cmd; } units[] = {
				{ "Quake II", "map base1" }, { "The Reckoning", "map xswamp" }, { "Ground Zero", "map rmine1" },
				{ "Quake II 64", "map q64/outpost" }, { "Call of the Machine", "map mguhub" } };
			for (auto &u : units) g_camps.push_back({ T(u.t), T("Enhanced edition (2023)"), NXQ2_RERELEASE, "", u.cmd });
		}
#ifdef NXQ2_IDGAME
		Entry bots{ T("Bot match"), T("Deathmatch against five bots"), NXQ2_RERELEASE, "", "bots" };
		bots.bots = true;
		g_camps.push_back(bots);
#endif
		g_camps.push_back({ T("Game menu"), T("Enhanced edition: load a save, settings, multiplayer"), NXQ2_RERELEASE, "", "" });
	}
	if (g_haveClassic || is_dir(cl + "xatrix") || is_dir(cl + "rogue"))
	{
		Entry b{ T("Quake II"), T("Original edition (1997)"), NXQ2_CLASSIC, "", "map base1" };
		Entry x{ T("The Reckoning"), T("Original edition: mission pack 1"), NXQ2_CLASSIC, "xatrix", "map xswamp" };
		Entry r{ T("Ground Zero"), T("Original edition: mission pack 2"), NXQ2_CLASSIC, "rogue", "map rmine1" };
		Entry m{ T("Game menu"), T("Original edition: load a save, settings, multiplayer"), NXQ2_CLASSIC, "", "" };
		if (!g_haveClassic) for (Entry *e : { &b, &x, &r, &m }) { e->ok = false; e->missing = "classic/baseq2/pak0.pak"; }
		if (!is_file(cl + "xatrix/pak0.pak")) { x.ok = false; x.missing = "classic/xatrix/pak0.pak"; }
		if (!is_file(cl + "rogue/pak0.pak")) { r.ok = false; r.missing = "classic/rogue/pak0.pak"; }
		g_camps.push_back(b); g_camps.push_back(x); g_camps.push_back(r);
#ifdef NXQ2_ZAERO
		if (is_file(cl + "zaero/pak0.pak"))   // Zaero has its own game code in this build
			g_camps.push_back({ "Zaero", T("Original edition (1997)"), NXQ2_CLASSIC, "zaero", "map *intro.cin+zbase1", g_haveClassic, "classic/baseq2/pak0.pak" });
#endif
		g_camps.push_back(m);
	}
	// Mods: any other folder with maps or packs, beside the edition's baseq2.
	auto mods = [&](const string &base, int ed, std::initializer_list<const char *> skip) {
		for (const string &d : list_dir(base, true))
		{
			bool known = false;
			for (const char *s : skip) if (!strcasecmp(d.c_str(), s)) known = true;
			if (known || !looks_like_mod(base + d)) continue;
			Entry e{ d, ed == NXQ2_RERELEASE ? T("Mod for the enhanced edition") : T("Mod for the original edition"), ed, d, "" };
			e.maps = mod_maps(base + d);
			mod_episode(base + d, e);
			if (ed == NXQ2_RERELEASE ? !g_haveRR : !g_haveClassic) { e.ok = false; e.missing = (ed == NXQ2_RERELEASE ? "rerelease" : "classic") + string("/baseq2/pak0.pak"); }
			g_mods.push_back(e);
		}
	};
	// Maps the player added to baseq2 itself (many community maps say to put them in baseq2/maps).
	auto extra = [&](const string &base, int ed, int own_paks) {
		Entry e{ T("Added maps"), T("Maps added to baseq2"), ed, "", "" };
		for (const string &f : list_dir(base + "baseq2/maps", false))
			if (ends_with(f, ".bsp")) e.maps.push_back(lower(f).substr(0, f.size() - 4));
		for (const string &f : list_dir(base + "baseq2", false))
		{
			bool own = false;
			for (int i = 0; i < own_paks; i++) if (lower(f) == "pak" + std::to_string(i) + ".pak") own = true;
			if (own) continue;
			vector<PackEntry> es;
			if (ends_with(f, ".pak") ? pak_list(base + "baseq2/" + f, es) : (ends_with(f, ".pkz") || ends_with(f, ".zip")) && zip_list(base + "baseq2/" + f, es))
				for (auto &p : es)
				{
					string n = lower(p.name);
					if (!n.compare(0, 5, "maps/") && ends_with(n, ".bsp")) e.maps.push_back(n.substr(5, n.size() - 9));
				}
		}
		std::sort(e.maps.begin(), e.maps.end());
		e.maps.erase(std::unique(e.maps.begin(), e.maps.end()), e.maps.end());
		if (!e.maps.empty()) g_mods.push_back(e);
	};
	if (g_haveRR) extra(rr, NXQ2_RERELEASE, 1);
	if (g_haveClassic) extra(cl, NXQ2_CLASSIC, 3);
	mods(rr, NXQ2_RERELEASE, { "baseq2", "localization", "music", "video", "videos", "docs", "manual" });
	#ifdef NXQ2_ZAERO
	mods(cl, NXQ2_CLASSIC, { "baseq2", "xatrix", "rogue", "ctf", "zaero", "music", "docs" });
#else
	mods(cl, NXQ2_CLASSIC, { "baseq2", "xatrix", "rogue", "ctf", "music", "docs" });
#endif
	nxhal_log("launcher: enhanced %s, original %s, %d campaigns, %d mods\n", g_haveRR ? "found" : "missing",
		g_haveClassic ? "found" : "missing", int(g_camps.size()), int(g_mods.size()));
}

// ---------------------------------------------------------------- settings

struct Settings
{
	int lang = NXL_AUTO;
	int fps = 0, res = 0, gyro = 1, invert = 0, abxy = 0, gl = 0, renderer = 0, idgame = 0, botMap = 0, after = 0, log = 1, skill = 1;
	int gyroSens = 4;   // index in GYRO_SENS
	int lookSpeed = 2;  // index in LOOK_SPEED
	int lastTab = 0, lastCamp = 0;
} g_set;

const float GYRO_SENS[] = { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f, 2.5f, 3.0f };
const float LOOK_SPEED[] = { 0.6f, 0.8f, 1.0f, 1.25f, 1.5f, 2.0f };
const int N_GYRO_SENS = 8, N_LOOK_SPEED = 6;

void load_settings()
{
	FILE *f = fopen(SETTINGS.c_str(), "r");
	if (!f) return;
	char line[256];
	while (fgets(line, sizeof line, f))
	{
		char *eq = strchr(line, '=');
		if (!eq) continue;
		*eq = 0;
		string k = line, v = eq + 1;
		while (!v.empty() && (v.back() == '\n' || v.back() == '\r')) v.pop_back();
		int n = atoi(v.c_str());
		if (k == "lang") g_set.lang = nxi18n_from_code(v.c_str());
		else if (k == "fps") g_set.fps = std::clamp(n, 0, 2);
		else if (k == "res") g_set.res = std::clamp(n, 0, 3);
		else if (k == "gyro") g_set.gyro = std::clamp(n, 0, 2);
		else if (k == "gyro_sens") g_set.gyroSens = std::clamp(n, 0, N_GYRO_SENS - 1);
		else if (k == "look_speed") g_set.lookSpeed = std::clamp(n, 0, N_LOOK_SPEED - 1);
		else if (k == "invert") g_set.invert = n ? 1 : 0;
		else if (k == "abxy") g_set.abxy = n ? 1 : 0;
		else if (k == "gl") g_set.gl = n ? 1 : 0;             // the Q2PRO build's: desktop OpenGL
		else if (k == "botmap") g_set.botMap = std::clamp(n, 0, N_BOT_MAPS - 1);
		else if (k == "idgame") g_set.idgame = n ? 1 : 0;
		else if (k == "renderer") g_set.renderer = n ? 1 : 0;   // the Yamagi build's: OpenGL ES 3
		else if (k == "after") g_set.after = n ? 1 : 0;
		else if (k == "log") g_set.log = std::clamp(n, 0, 2);
		else if (k == "skill") g_set.skill = std::clamp(n, 0, 3);
		else if (k == "tab") g_set.lastTab = std::clamp(n, 0, 2);
		else if (k == "camp") g_set.lastCamp = std::max(n, 0);
	}
	fclose(f);
}

void save_settings()
{
	FILE *f = fopen(SETTINGS.c_str(), "w");
	if (!f) return;
	fprintf(f, "lang=%s\nfps=%d\nres=%d\ngyro=%d\ngyro_sens=%d\nlook_speed=%d\ninvert=%d\nabxy=%d\ngl=%d\nrenderer=%d\nidgame=%d\nbotmap=%d\nafter=%d\nlog=%d\n"
		"skill=%d\ntab=%d\ncamp=%d\n", nxi18n_code(g_set.lang), g_set.fps, g_set.res, g_set.gyro, g_set.gyroSens, g_set.lookSpeed,
		g_set.invert, g_set.abxy, g_set.gl, g_set.renderer, g_set.idgame, g_set.botMap, g_set.after, g_set.log, g_set.skill, g_set.lastTab, g_set.lastCamp);
	fclose(f);
}

void apply_cjk_style()
{
	int l = nxi18n_lang();
	SetCjkStyle(l == NXL_JA ? CJK_JA : l == NXL_ZH ? CJK_ZH : l == NXL_KO ? CJK_KO : CJK_NONE);
}

// ---------------------------------------------------------------- drawing (oUnZeDoom's launcher look)

struct Art
{
	Image bg, card, card_sel, panel, play, play_sel, tab_on, tab_off, check0, check1;
	std::map<string, Image> btn;
} art;

const Color C_TITLE{255, 232, 200, 255}, C_TEXT{235, 225, 215, 255}, C_DIM{170, 160, 150, 255},
	C_EMBER{255, 140, 70, 255}, C_LABEL{200, 120, 70, 255}, C_VALUE{255, 210, 170, 255}, C_LINE{120, 60, 30, 255},
	C_ERR{255, 70, 70, 255}, C_RR{120, 200, 255, 255}, C_CL{230, 190, 110, 255};
const int PX = 1160, PY = 190;

void load_art()
{
	LoadImage(art.bg, "bg.jpg");
	LoadImage(art.card, "card.png"); LoadImage(art.card_sel, "card_sel.png");
	LoadImage(art.panel, "panel.png"); LoadImage(art.play, "play.png"); LoadImage(art.play_sel, "play_sel.png");
	LoadImage(art.tab_on, "tab_on.png"); LoadImage(art.tab_off, "tab_off.png");
	LoadImage(art.check0, "check_0.png"); LoadImage(art.check1, "check_1.png");
	for (const char *b : { "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "plus", "minus" })
		LoadImage(art.btn[b], (string("btn_") + b + ".png").c_str());
}

// From oUnZeDoom's launcher: lines break at spaces and between CJK letters. Returns the number of lines.
int wrap_text(FontId f, int size, int x, int y, int maxw, int lineh, const string &text, Color c, int maxLines = 4, bool draw = true)
{
	struct Word { string s; bool space; };
	vector<Word> words;
	auto closing = [](uint32_t cp) {
		return cp == 0x3001 || cp == 0x3002 || cp == 0xFF0C || cp == 0xFF0E || cp == 0xFF01 || cp == 0xFF1F ||
			cp == 0xFF1A || cp == 0xFF1B || cp == 0xFF09 || cp == 0x300D || cp == 0x300F || cp == 0x30FC;
	};
	bool space = false, prevCjk = false;
	for (size_t i = 0; i < text.size();)
	{
		size_t start = i;
		unsigned char b = text[i];
		int len = b < 0x80 ? 1 : b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : 2;
		if (i + len > text.size()) len = int(text.size() - i);
		uint32_t cp = len == 1 ? b : b & (0x3F >> (len - 1));
		for (int j = 1; j < len; j++) cp = (cp << 6) | (text[i + j] & 0x3F);
		i += len;
		if (b == ' ') { space = true; continue; }
		if (b == '\n') { words.push_back({ "\n", false }); space = false; continue; }
		bool cjk = cp >= 0x2E80 && !closing(cp);
		bool brk = words.empty() || space || words.back().s == "\n" || (closing(cp) ? false : cjk || prevCjk);
		if (brk) words.push_back({ "", space });
		words.back().s.append(text, start, len);
		prevCjk = cjk || closing(cp);
		space = false;
	}
	string cur;
	int lines = 0;
	for (auto &wd : words)
	{
		if (wd.s == "\n")
		{
			if (++lines >= maxLines) return lines;
			if (draw) Text(f, size, x, y, cur, c);
			y += lineh; cur.clear();
			continue;
		}
		string t = cur.empty() ? wd.s : cur + (wd.space ? " " : "") + wd.s;
		if (TextWidth(f, size, t) > maxw && !cur.empty())
		{
			if (++lines >= maxLines) { if (draw) Text(f, size, x, y, Ellipsize(f, size, t, maxw), c); return lines + 1; }
			if (draw) Text(f, size, x, y, cur, c);
			y += lineh; cur = wd.s;
		}
		else cur = t;
	}
	if (!cur.empty()) { if (draw) Text(f, size, x, y, cur, c); lines++; }
	return lines;
}

void wrap_fit(FontId f, int size, int x, int y, int maxw, int maxh, const string &text, Color c)
{
	for (; size > 20; size -= 2)
		if (wrap_text(f, size, x, y, maxw, size * 10 / 7, text, c, 99, false) * (size * 10 / 7) <= maxh) break;
	wrap_text(f, size, x, y, maxw, size * 10 / 7, text, c, std::max(1, maxh / (size * 10 / 7)));
}

const char *TABS[] = { "PLAY", "MODS", "OPTIONS" };
enum { TAB_PLAY, TAB_MODS, TAB_OPTIONS };
const char *FPS[] = { "60 fps", "120 fps (handheld)", "40/30 fps (battery)" };
const char *RES[] = { "1080p", "1440p on a TV, 1080p handheld", "900p", "720p" };
const char *GYRO[] = { "Off", "Always on", "While ZL is held" };
const char *LOGS[] = { "Off", "Normal", "Verbose" };
const char *SKILL[] = { "Easy", "Medium", "Hard", "Nightmare" };
string g_status;

void draw_frame(int tab)
{
	Blit(art.bg, 0, 0);
	Text(FONT_TITLE, 84, 70, 30, "QUAKE II", C_TITLE);
	Text(FONT_TITLE, 26, 76, 140, T("F O R   S W I T C H   2"), C_EMBER);
#ifndef NXQ2_YQ2
	Text(FONT_TITLE, 26, 560, 140, "OPENGL", C_CL);
#endif
	int x = 1010;
	Blit(art.btn["L"], x - 70, 72);
	for (int i = 0; i < 3; i++)
	{
		Blit(i == tab ? art.tab_on : art.tab_off, x, 70);
		const char *name = T(TABS[i]);
		int size = FitSize(FONT_TITLE, 26, name, 214, 18);
		int tw = TextWidth(FONT_TITLE, size, name);
		Text(FONT_TITLE, size, x + 115 - tw / 2, 80 + (26 - size) / 2, name, i == tab ? Color{255, 235, 210, 255} : Color{150, 140, 135, 255});
		x += 250;
	}
	Blit(art.btn["R"], x - 6, 72);
	Line(70, 968, 1850, 968, 2, Color{90, 40, 24, 255});
	g_status = string(T(nxhal_docked() ? "DOCKED" : "HANDHELD")) + "  .  " + T(FPS[g_set.fps]);
}

void footer(const vector<std::pair<const char *, const char *>> &items)
{
	auto width = [&](int size, int gap) {
		int w = 70;
		for (auto &it : items) w += art.btn[it.first].w + 12 + TextWidth(FONT_BODY, size, T(it.second)) + gap;
		return w - gap;
	};
	int room = 1850 - TextWidth(FONT_MONO, 22, g_status) - 40;
	int size = 28, gap = 50;
	while (width(size, gap) > room && size > 20) { size -= 2; if (gap > 30) gap -= 10; }
	if (width(size, gap) <= room) Text(FONT_MONO, 22, 1850 - TextWidth(FONT_MONO, 22, g_status), 996, g_status, Color{150, 120, 100, 255});
	int x = 70;
	for (auto &it : items)
	{
		Blit(art.btn[it.first], x, 986);
		x += art.btn[it.first].w + 12;
		x += Text(FONT_BODY, size, x, 990 + (28 - size) / 2, T(it.second), C_TEXT) + gap;
	}
}

void card_back(int y, bool sel)
{
	if (sel) Blit(art.card_sel, 30, y - 40); else Blit(art.card, 70, y);
}

void play_slab(int px, int py, const string &label)
{
	Blit(art.play_sel, px, py + 540);
	int size = FitSize(FONT_TITLE, 44, label, 620, 28);
	Text(FONT_TITLE, size, px + 345 - TextWidth(FONT_TITLE, size, label) / 2, py + 592 + (44 - size) / 2, label, Color{255, 240, 220, 255});
}

void list_position(int cur, int n, int y)
{
	if (n <= 4) return;
	char pos[32]; snprintf(pos, sizeof pos, "%d / %d", cur + 1, n);
	Text(FONT_MONO, 22, 1060 - TextWidth(FONT_MONO, 22, pos), y, pos, C_DIM);
}

void chip(int xr, int y, const string &t, Color c)
{
	int w = TextWidth(FONT_TITLE, 18, t) + 24, x = xr - w;
	FillRect(x, y, w, 32, Color{24, 16, 14, 235});
	Line(x, y, x + w, y, 2, c); Line(x, y + 31, x + w, y + 31, 2, c);
	Line(x, y, x, y + 32, 2, c); Line(x + w - 1, y, x + w - 1, y + 32, 2, c);
	Text(FONT_TITLE, 18, x + 12, y + 5, t, c);
}

// From oUnZeDoom's launcher: buttons pressed this frame, with repeat for the directions (the left stick too).
struct Input
{
	uint32_t last = 0;
	uint64_t repeatAt = 0;
	uint32_t poll()
	{
		nx_pad p;
		nxhal_read_pad(&p);
		uint32_t b = p.buttons;
		if (p.ly < -0.6f) b |= NXB_UP;
		if (p.ly > 0.6f) b |= NXB_DOWN;
		if (p.lx < -0.6f) b |= NXB_LEFT;
		if (p.lx > 0.6f) b |= NXB_RIGHT;
		uint32_t down = b & ~last;
		uint64_t now = armTicksToNs(armGetSystemTick());
		const uint32_t rep = NXB_UP | NXB_DOWN | NXB_LEFT | NXB_RIGHT;
		if (down & rep) repeatAt = now + 400000000ull;
		else if ((b & rep) && now >= repeatAt) { down |= b & rep; repeatAt = now + 90000000ull; }
		last = b;
		return down;
	}
} input;

// The confirm and back buttons follow the layout option (A or B confirms).
uint32_t OK() { return g_set.abxy ? NXB_B : NXB_A; }
uint32_t BACK() { return g_set.abxy ? NXB_A : NXB_B; }
const char *OKN() { return g_set.abxy ? "B" : "A"; }
const char *BACKN() { return g_set.abxy ? "A" : "B"; }

struct State
{
	int tab = TAB_PLAY, camp = 0, mod = 0, modMap = -1, orow = 0;
	string message;
	bool msgErr = false;
} S;

// What the engine gets.
struct Launch { int edition; string game, command; bool bots; } g_launch;

bool start(const Entry &e, const string &command)
{
	if (!e.ok) { S.message = F("Missing: {0}", { e.missing }); S.msgErr = true; return false; }
	g_launch = { e.edition, e.game, command, e.bots };
	return true;
}

string edition_tag(int ed) { return T(ed == NXQ2_RERELEASE ? "ENHANCED" : "ORIGINAL"); }

void screen_nodata(uint32_t k)
{
	(void)k;
	Blit(art.panel, 615, 220);
	Text(FONT_GOTHIC, 54, 660, 250, T("No game data found"), C_TITLE);
	Line(660, 332, 1262, 332, 2, C_LINE);
	string help = T("Copy the files of your own copy of Quake II (Steam or GOG) to the SD card:") + string("\n\n")
		+ T("Enhanced edition: the contents of \"Quake 2/rerelease\" go to switch/quake2/rerelease/ (Q2Game.kpf and the baseq2 folder).")
		+ "\n\n" + T("Original edition: \"Quake 2/baseq2\", \"xatrix\" and \"rogue\" go to switch/quake2/classic/.")
		+ "\n\n" + T("README-SD.txt in switch/quake2 has the details.");
	wrap_fit(FONT_BODY, 28, 660, 360, 600, 560, help, C_TEXT);
	footer({ { "minus", "Exit" } });
}

bool screen_play(uint32_t k)
{
	int n = int(g_camps.size());
	if (!n) { screen_nodata(k); return false; }
	if (k & NXB_UP) S.camp = (S.camp + n - 1) % n;
	if (k & NXB_DOWN) S.camp = (S.camp + 1) % n;
	if (k & NXB_X) { g_set.skill = (g_set.skill + 1) % 4; save_settings(); }
	const Entry &cur = g_camps[size_t(S.camp)];
	if (cur.bots && (k & (NXB_LEFT | NXB_RIGHT)))
	{
		g_set.botMap = (g_set.botMap + N_BOT_MAPS + ((k & NXB_RIGHT) ? 1 : -1)) % N_BOT_MAPS;
		save_settings();
	}
	if (k & OK())
	{
		g_set.lastCamp = S.camp;
		save_settings();
		if (!cur.bots) return start(cur, cur.command);
		static const int BOT_SKILL[] = { 1, 2, 3, 5 };
		return start(cur, "set deathmatch 1\nset coop 0\nset ctf 0\nset maxclients 8\nset fraglimit 20\nset bot_minclients 6\nset bot_skill "
			+ std::to_string(BOT_SKILL[g_set.skill]) + "\nmap " + BOT_MAPS[g_set.botMap].map);
	}

	static int top = 0;
	const int SHOWN = 5;
	if (S.camp < top) top = S.camp;
	if (S.camp >= top + SHOWN) top = S.camp - SHOWN + 1;
	int y = 190;
	for (int i = top; i < n && i < top + SHOWN; i++)
	{
		const Entry &e = g_camps[size_t(i)];
		bool sel = i == S.camp;
		card_back(y, sel);
		Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 44, e.title, 700, 30), 110, y + 16, e.title, !e.ok ? C_DIM : sel ? C_TITLE : C_TEXT);
		Text(FONT_BODY, 26, 110, y + 84, Ellipsize(FONT_BODY, 26, e.ok ? e.sub : F("Missing: {0}", { e.missing }), 900), e.ok ? C_DIM : C_ERR);
		chip(1010, y + 20, edition_tag(e.edition), e.edition == NXQ2_RERELEASE ? C_RR : C_CL);
		y += 152;
	}
	list_position(S.camp, n, 150);

	Blit(art.panel, PX, PY);
	Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 54, cur.title, 600, 30), PX + 44, PY + 30, cur.title, C_TITLE);
	Line(PX + 44, PY + 112, PX + 646, PY + 112, 2, C_LINE);
	string help;
	if (cur.bots)
		help = F("Map: {0}", { string(BOT_MAPS[g_set.botMap].title) + "  (" + BOT_MAPS[g_set.botMap].map + ")" }) + "\n" + F("Skill: {0}", { T(SKILL[g_set.skill]) })
			+ "\n\n" + T("Left and right change the map. Whoever gets 20 frags first wins it.");
	else if (cur.command.empty())
		help = T("Opens the game's own menu: load a saved game, change the controls and video settings, or start a multiplayer game.");
	else
		help = F("Starts a new game at {0}.", { cur.command.substr(cur.command.find(' ') + 1) }) + "\n" + F("Skill: {0}", { T(SKILL[g_set.skill]) });
#ifdef NXQ2_YQ2
	if (cur.bots || (cur.edition == NXQ2_RERELEASE && g_set.idgame))
		help += "\n\n" + string(T("With id Software's own game code. Its saves are kept apart."));
	else if (cur.edition == NXQ2_RERELEASE)
		help += "\n\n" + string(T("Yamagi Quake II Remaster's game code plays the re-release's units; it is still in development, so some effects and rare map features are missing."));
	else
		help += "\n\n" + string(T("The original game code. Saved games of the two editions are kept apart."));
#else
	if (cur.edition == NXQ2_RERELEASE)
		help += "\n\n" + string(T("The re-release's game code (q2pro-rerelease-dll) plays every unit of the enhanced edition."));
	else
		help += "\n\n" + string(T("The original game code. Saved games of the two editions are kept apart."));
#endif
	wrap_fit(FONT_BODY, 28, PX + 44, PY + 140, 600, 380, help, C_TEXT);
	play_slab(PX, PY, cur.command.empty() ? T("OPEN") : T("PLAY"));
	footer({ { OKN(), cur.command.empty() ? "Open" : "Play" }, { "X", "Skill" }, { "L", "Tabs" }, { "minus", "Exit" } });
	return false;
}

bool screen_mods(uint32_t k)
{
	int n = int(g_mods.size());
	if (!n)
	{
		Blit(art.panel, 615, 220);
		Text(FONT_GOTHIC, 54, 660, 250, T("No mods yet"), C_TITLE);
		Line(660, 332, 1262, 332, 2, C_LINE);
		wrap_fit(FONT_BODY, 28, 660, 360, 600, 560,
			T("A mod is a folder with .pak or .pkz files or a maps folder. Put mods for the enhanced edition in switch/quake2/rerelease/ and mods for the original edition in switch/quake2/classic/, next to baseq2. Mods that need their own game code (a .dll or .so) cannot run on this console."), C_TEXT);
		footer({ { "L", "Tabs" }, { "minus", "Exit" } });
		return false;
	}
	Entry &cur = g_mods[size_t(S.mod)];
	int nm = int(cur.maps.size());
	if (S.modMap < 0)
	{
		if (k & NXB_UP) S.mod = (S.mod + n - 1) % n;
		if (k & NXB_DOWN) S.mod = (S.mod + 1) % n;
		if ((k & NXB_RIGHT) && nm) S.modMap = 0;
		if (k & OK()) return start(cur, cur.command);
	}
	else
	{
		if (k & NXB_UP) S.modMap = S.modMap > 0 ? S.modMap - 1 : nm - 1;
		if (k & NXB_DOWN) S.modMap = (S.modMap + 1) % nm;
		if (k & (NXB_LEFT | BACK())) S.modMap = -1;
		else if (k & OK()) return start(cur, "map " + cur.maps[size_t(S.modMap)]);
	}

	static int top = 0;
	const int SHOWN = 5;
	if (S.mod < top) top = S.mod;
	if (S.mod >= top + SHOWN) top = S.mod - SHOWN + 1;
	int y = 190;
	for (int i = top; i < n && i < top + SHOWN; i++)
	{
		const Entry &e = g_mods[size_t(i)];
		bool sel = i == S.mod;
		card_back(y, sel);
		Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 44, e.title, 700, 30), 110, y + 16, e.title, !e.ok ? C_DIM : sel ? C_TITLE : C_TEXT);
		string sub = e.ok ? e.sub + "  .  " + N("{0} map|{0} maps", long(e.maps.size())) : F("Missing: {0}", { e.missing });
		Text(FONT_BODY, 26, 110, y + 84, Ellipsize(FONT_BODY, 26, sub, 900), e.ok ? C_DIM : C_ERR);
		chip(1010, y + 20, edition_tag(e.edition), e.edition == NXQ2_RERELEASE ? C_RR : C_CL);
		y += 152;
	}
	list_position(S.mod, n, 150);

	Blit(art.panel, PX, PY);
	Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 54, cur.title, 600, 30), PX + 44, PY + 30, cur.title, C_TITLE);
	Line(PX + 44, PY + 112, PX + 646, PY + 112, 2, C_LINE);
	if (!nm)
		wrap_fit(FONT_BODY, 28, PX + 44, PY + 140, 600, 380, T("No maps found in this mod: it opens with the game's menu."), C_TEXT);
	else
	{
		Text(FONT_TITLE, 22, PX + 44, PY + 130, S.modMap < 0 ? T("MAPS: PRESS RIGHT TO PICK ONE") : T("MAPS"), C_LABEL);
		int sel = S.modMap < 0 ? 0 : S.modMap, mtop = std::max(0, std::min(sel - 4, nm - 9));
		for (int i = mtop, my = PY + 170; i < nm && i < mtop + 9; i++, my += 40)
		{
			bool on = S.modMap == i;
			Text(FONT_MONO, 26, PX + 60, my, (on ? "> " : "  ") + cur.maps[size_t(i)], on ? C_EMBER : C_TEXT);
		}
	}
	play_slab(PX, PY, S.modMap >= 0 || !cur.command.empty() ? T("PLAY") : T("OPEN"));
	if (S.modMap >= 0) footer({ { OKN(), "Play this map" }, { BACKN(), "Back" }, { "minus", "Exit" } });
	else footer({ { OKN(), "Open" }, { "L", "Tabs" }, { "minus", "Exit" } });
	return false;
}

void screen_options(uint32_t k)
{
	enum { O_LANG, O_FPS, O_RES, O_GYRO, O_GSENS, O_LOOK, O_INV, O_ABXY, O_GL, O_CODE, O_AFTER, O_LOG, O_N };
	// The rows this build shows: the Yamagi build has no resolution choice (SDL sizes the image), and its graphics choice
	// is the renderer: Vulkan or OpenGL ES 3.
#ifdef NXQ2_YQ2
	static const int ROWS[] = { O_LANG, O_GL,
#ifdef NXQ2_IDGAME
		O_CODE,
#endif
		O_FPS, O_GYRO, O_GSENS, O_LOOK, O_INV, O_ABXY, O_AFTER, O_LOG };
#else
	static const int ROWS[] = { O_LANG, O_FPS, O_RES, O_GYRO, O_GSENS, O_LOOK, O_INV, O_ABXY, O_GL, O_AFTER, O_LOG };
#endif
	const int N = int(sizeof ROWS / sizeof ROWS[0]), SHOWN = 5;
	if (S.orow >= N) S.orow = 0;
	if (k & NXB_UP) S.orow = (S.orow + N - 1) % N;
	if (k & NXB_DOWN) S.orow = (S.orow + 1) % N;
	int d = (k & (NXB_RIGHT | OK())) ? 1 : (k & NXB_LEFT) ? -1 : 0;
	if (d)
	{
		switch (ROWS[S.orow])
		{
		case O_LANG: g_set.lang = (g_set.lang + 1 + NXL_COUNT + 1 + d) % (NXL_COUNT + 1) - 1; nxi18n_set(g_set.lang); apply_cjk_style(); break;
		case O_FPS: g_set.fps = (g_set.fps + 3 + d) % 3; break;
		case O_RES: g_set.res = (g_set.res + 4 + d) % 4; break;
		case O_GYRO: g_set.gyro = (g_set.gyro + 3 + d) % 3; break;
		case O_GSENS: g_set.gyroSens = std::clamp(g_set.gyroSens + d, 0, N_GYRO_SENS - 1); break;
		case O_LOOK: g_set.lookSpeed = std::clamp(g_set.lookSpeed + d, 0, N_LOOK_SPEED - 1); break;
		case O_INV: g_set.invert ^= 1; break;
		case O_ABXY: g_set.abxy ^= 1; break;
#ifdef NXQ2_YQ2
		case O_GL: g_set.renderer ^= 1; break;
#else
		case O_GL: g_set.gl ^= 1; break;
#endif
		case O_CODE: g_set.idgame ^= 1; break;
		case O_AFTER: g_set.after ^= 1; break;
		case O_LOG: g_set.log = (g_set.log + 3 + d) % 3; nxhal_log_setup(g_set.log); break;
		}
		save_settings();
	}
	char gs[16], ls[16];
	snprintf(gs, sizeof gs, "x%.2f", GYRO_SENS[g_set.gyroSens]);
	snprintf(ls, sizeof ls, "x%.2f", LOOK_SPEED[g_set.lookSpeed]);
	string lang = g_set.lang == NXL_AUTO ? F("Auto ({0})", { nxi18n_name(nxi18n_console()) }) : string(nxi18n_name(g_set.lang));
	struct Opt { string name, value, help; };
	Opt all[O_N] = {
		{ nxi18n_lang() == NXL_EN ? string("Language") : string(T("Language")) + " / Language", lang,
			T("The language of this launcher. The game itself is in English: Quake II's fonts have no other letters.") },
		{ T("Frame rate"), T(FPS[g_set.fps]), T("120 fps uses the console screen's 120 Hz with VRR. 40/30 saves battery.") },
		{ T("Resolution"), T(RES[g_set.res]), T("The size of the image the game draws; the console scales it to the screen. Lower sizes leave more time for heavy maps and mods.") },
		{ T("Gyro aiming"), T(GYRO[g_set.gyro]), T("Turn the console or the right Joy-Con to aim. While ZL is held: the gyro only works while you hold ZL.") },
		{ T("Gyro sensitivity"), gs, T("How far the view turns for each degree the controller turns.") },
		{ T("Right stick speed"), ls, T("How fast the right stick turns the view.") },
		{ T("Invert vertical look"), T(g_set.invert ? "On" : "Off"), T("Pushing up looks down, for the right stick and the gyro.") },
		{ T("Confirm button"), g_set.abxy ? "B" : "A", T("Which button confirms in the menus (the other goes back).") },
#ifdef NXQ2_YQ2
		{ T("Graphics API"), g_set.renderer ? "OpenGL ES 3" : "Vulkan", T("Vulkan is the default. OpenGL ES 3 is Yamagi's other renderer, through Zink: try it if a map looks wrong or stops with Vulkan.") },
#else
		{ T("Graphics API"), g_set.gl ? "OpenGL" : "OpenGL ES 3", T("Both run on the console's Vulkan driver through Zink. OpenGL ES 3 is the default; try OpenGL if a map looks wrong.") },
#endif
		{ T("Enemies and rules"), g_set.idgame ? "id Software (2023)" : "Yamagi", T("The code that moves the enemies, weapons and bosses of the enhanced edition. id Software: the official one, new here. Each has its own saves.") },
		{ T("After quitting"), T(g_set.after ? "Back to this launcher (experimental)" : "Back to the homebrew menu"),
			T("Coming back to the launcher starts the program again through the homebrew loader, which is not proven on Switch 2 yet.") },
		{ T("Logging"), T(LOGS[g_set.log]), T("Normal keeps quake2.log and quake2-err.log, plus the last three sessions in logs/. Verbose adds more detail for bug reports. Off writes nothing except a crash report.") },
	};
	Opt opts[O_N];
	for (int i = 0; i < N; i++) opts[i] = all[ROWS[i]];
	static int top = 0;
	if (S.orow < top) top = S.orow;
	if (S.orow >= top + SHOWN) top = S.orow - SHOWN + 1;
	int y = 190;
	for (int i = top; i < N && i < top + SHOWN; i++)
	{
		bool sel = i == S.orow;
		card_back(y, sel);
		Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 44, opts[i].name, 920, 30), 110, y + 16, opts[i].name, sel ? C_TITLE : C_TEXT);
		Text(FONT_MONO, 26, 110, y + 84, Ellipsize(FONT_MONO, 26, "< " + opts[i].value + " >", 920), sel ? C_EMBER : C_VALUE);
		y += 152;
	}
	list_position(S.orow, N, 150);
	Blit(art.panel, PX, PY);
	Text(FONT_GOTHIC, FitSize(FONT_GOTHIC, 54, opts[S.orow].name, 600, 30), PX + 44, PY + 30, opts[S.orow].name, C_TITLE);
	Line(PX + 44, PY + 112, PX + 646, PY + 112, 2, C_LINE);
	wrap_fit(FONT_BODY, 28, PX + 44, PY + 140, 600, 320, opts[S.orow].help, C_TEXT);
	Text(FONT_TITLE, 20, PX + 44, PY + 470, T("CREDITS"), C_LABEL);
#ifdef NXQ2_YQ2
	Text(FONT_BODY, 22, PX + 44, PY + 500, Ellipsize(FONT_BODY, 22, T("Yamagi Quake II Remaster by the Yamagi Quake II team; Quake II game code by id Software (GPLv2)."), 600), C_DIM);
	Text(FONT_BODY, 22, PX + 44, PY + 530, Ellipsize(FONT_BODY, 22, T("Vulkan renderer from vkQuake2 (Kondrak). Fonts: OFL."), 600), C_DIM);
#else
	Text(FONT_BODY, 22, PX + 44, PY + 500, Ellipsize(FONT_BODY, 22, T("Q2PRO by Andrey Nazarov and contributors; Quake II game code by id Software (GPLv2)."), 600), C_DIM);
	Text(FONT_BODY, 22, PX + 44, PY + 530, Ellipsize(FONT_BODY, 22, T("Mission packs' original code from Yamagi Quake II. Fonts: OFL."), 600), C_DIM);
#endif
	Text(FONT_BODY, 22, PX + 44, PY + 560, Ellipsize(FONT_BODY, 22, F("{0} port built on {1}.", { NX_SYSTEM_NAME, T(NX_PORT_LIBS) }), 600), C_DIM);
	footer({ { OKN(), "Change" }, { "L", "Tabs" }, { "minus", "Exit" } });
}

} // namespace

bool NXQ2_RunLauncher(NXQ2_Launch &out)
{
	nxhal_input_init();
	load_settings();
	nxi18n_set(g_set.lang);
	scan();
	if (!Init(ASSETS.c_str()))
	{
		// No graphics: play the first campaign that has its data.
		nxhal_log("launcher: graphics failed, starting the first campaign\n");
		Shutdown();
		for (auto &e : g_camps) if (e.ok) { g_launch = { e.edition, e.game, e.command, false }; goto found; }
		return false;
	}
	apply_cjk_style();
	load_art();
	S = State{};
	S.tab = g_set.lastTab == TAB_MODS && g_mods.empty() ? TAB_PLAY : g_set.lastTab;
	S.camp = g_set.lastCamp < int(g_camps.size()) ? g_set.lastCamp : 0;
	{
		bool go = false, quit = false;
		while (!go && !quit && nxhal_applet_loop())
		{
			uint32_t k = input.poll();
			BeginFrame();
			draw_frame(S.tab);
			if (k) { S.message.clear(); S.msgErr = false; }
			if ((k & (NXB_L | NXB_R)) && !(S.tab == TAB_MODS && S.modMap >= 0))
			{
				S.tab = (S.tab + ((k & NXB_L) ? 2 : 1)) % 3;
				g_set.lastTab = S.tab;
				save_settings();
				k = 0;
			}
			if (k & NXB_MINUS) { quit = true; EndFrame(); break; }
			if (S.tab == TAB_PLAY) go = screen_play(k);
			else if (S.tab == TAB_MODS) go = screen_mods(k);
			else screen_options(k);
			if (!S.message.empty())
				Text(FONT_BODY, 26, 110, 920, Ellipsize(FONT_BODY, 26, S.message, 960), S.msgErr ? C_ERR : C_EMBER);
			EndFrame();
		}
		Shutdown();
		art = Art{};
		if (!go) return false;
	}
found:
	out.edition = g_launch.edition;
	out.game = g_launch.game;
	out.command = g_launch.command;
	out.skill = g_set.skill;
	out.relaunch = g_set.after == 1;
	nxq2_opt.res_mode = g_set.res;
	nxq2_opt.fps_mode = g_set.fps;
	nxq2_opt.gyro = g_set.gyro;
	nxq2_opt.gyro_sens = GYRO_SENS[g_set.gyroSens];
	nxq2_opt.stick_sens = LOOK_SPEED[g_set.lookSpeed];
	nxq2_opt.invert_y = g_set.invert;
	nxq2_opt.abxy = g_set.abxy;
#ifdef NXQ2_YQ2
	nxq2_opt.id_game = g_launch.bots || (g_set.idgame && g_launch.edition == NXQ2_RERELEASE);
	nxq2_opt.gl_es = g_set.renderer;   // OpenGL ES 3 instead of Vulkan
#else
	nxq2_opt.gl_es = g_set.gl ? 0 : 1;
#endif
	return true;
}
