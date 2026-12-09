// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_wadinfo.cpp - see nx_wadinfo.h
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <zlib.h>
#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include "nx_wadinfo.h"
#include "stb_image.h"

namespace nxwad
{
namespace {

const char *CACHE_VERSION = "nxwad 7";
const size_t MAX_TEXT = 1u << 20;          // per text file
const size_t MAX_TEXT_TOTAL = 6u << 20;    // per mod
const size_t MAX_EMBEDDED_WAD = 64u << 20;

std::string lower(std::string s) { for (auto &c : s) c = char(tolower((unsigned char)c)); return s; }
std::string base_noext(const std::string &p)
{
	size_t s = p.find_last_of("/\\");
	std::string b = s == std::string::npos ? p : p.substr(s + 1);
	size_t d = b.rfind('.');
	return d == std::string::npos ? b : b.substr(0, d);
}
std::string ext_of(const std::string &p)
{
	size_t d = p.rfind('.'), s = p.find_last_of("/\\");
	if (d == std::string::npos || (s != std::string::npos && d < s)) return "";
	return lower(p.substr(d));
}
uint32_t rd32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
uint16_t rd16(const uint8_t *p) { return uint16_t(p[0] | (p[1] << 8)); }

// ---------------------------------------------------------------- data sources

struct Source
{
	virtual ~Source() {}
	virtual uint64_t size() = 0;
	virtual bool read(uint64_t off, void *dst, size_t len) = 0;
};
struct FileSource : Source
{
	FILE *f = nullptr; uint64_t sz = 0;
	explicit FileSource(const std::string &p)
	{
		f = fopen(p.c_str(), "rb");
		if (f) { fseek(f, 0, SEEK_END); sz = uint64_t(ftell(f)); }
	}
	~FileSource() override { if (f) fclose(f); }
	uint64_t size() override { return sz; }
	bool read(uint64_t off, void *dst, size_t len) override
	{
		if (!f || off + len > sz) return false;
		fseek(f, long(off), SEEK_SET);
		return fread(dst, 1, len, f) == len;
	}
};
struct MemSource : Source
{
	std::vector<uint8_t> d;
	uint64_t size() override { return d.size(); }
	bool read(uint64_t off, void *dst, size_t len) override
	{
		if (off + len > d.size()) return false;
		memcpy(dst, d.data() + off, len);
		return true;
	}
};

// ---------------------------------------------------------------- what we learn

struct Signals
{
	bool iwadHeader = false, pwadHeader = false;
	bool pwadIwad = false;          // a base game whose file says PWAD (Chex Quest 3 1.4, BFG Edition)
	bool emaps = false, mapxx = false;
	int maxEpisode = 0;
	int score[G_COUNT] = {};        // votes: G_DOOM_ANY (doom family), G_HERETIC, G_HEXEN, G_STRIFE, G_CHEX
	Game declared = G_UNKNOWN;      // GAMEINFO IWAD = "..."
	std::set<std::string> lumps;    // WAD lumps (upper case), only for IWAD identification
	std::string iwadinfoName, iwadinfoGame;
	size_t textUsed = 0;
	bool zipIwad = false;           // a zip with iwadinfo.txt
	std::set<std::string> maps;     // level names (lower case)
	int replaces = 0, weapons = 0;  // for spotting total conversions
	bool playerclasses = false;
	std::vector<uint8_t> title;     // best title picture found, raw lump/file data
	int titlePrio = 0;              // TITLEPIC/TITLE 2, INTERPIC 1
	std::vector<uint8_t> palette;   // PLAYPAL, if the file has one

	void offerTitle(int prio, std::vector<uint8_t> &&d)
	{
		if (prio > titlePrio && !d.empty()) { titlePrio = prio; title = std::move(d); }
	}
	void merge(Signals &o)
	{
		emaps |= o.emaps; mapxx |= o.mapxx;
		maxEpisode = std::max(maxEpisode, o.maxEpisode);
		for (int i = 0; i < G_COUNT; i++) score[i] += o.score[i];
		if (declared == G_UNKNOWN) declared = o.declared;
		maps.insert(o.maps.begin(), o.maps.end());
		replaces += o.replaces; weapons += o.weapons; playerclasses |= o.playerclasses;
		offerTitle(o.titlePrio, std::move(o.title));
		if (palette.empty()) palette = o.palette;
	}
};

Game game_from_iwad_name(const std::string &n)
{
	std::string b = lower(base_noext(n));
	static const std::pair<const char *, Game> table[] = {
		{ "doom2", G_DOOM2 }, { "doom2f", G_DOOM2 }, { "doom2bfg", G_DOOM2 }, { "tnt", G_DOOM2 },
		{ "plutonia", G_DOOM2 }, { "freedoom2", G_DOOM2 }, { "freedm", G_DOOM2 },
		{ "doom", G_DOOM1 }, { "doomu", G_DOOM1_ULT }, { "doom1", G_DOOM1 }, { "doombfg", G_DOOM1_ULT },
		{ "freedoom1", G_DOOM1_ULT }, { "freedoom", G_DOOM1_ULT },
		{ "heretic", G_HERETIC }, { "heretic1", G_HERETIC }, { "hexen", G_HEXEN },
		{ "strife1", G_STRIFE }, { "strife", G_STRIFE }, { "chex", G_CHEX }, { "chex3", G_CHEX },
	};
	for (auto &t : table) if (b == t.first) return t.second;
	return G_UNKNOWN;
}

void map_name(const std::string &name, Signals &s)
{
	std::string n = lower(name);
	if (n.size() >= 4 && n[0] == 'e' && isdigit((unsigned char)n[1]) && n[2] == 'm' && isdigit((unsigned char)n[3])
		&& (n.size() == 4 || (n.size() == 5 && isdigit((unsigned char)n[4]))))
	{
		s.emaps = true;
		s.maxEpisode = std::max(s.maxEpisode, n[1] - '0');
		s.maps.insert(n);
	}
	else if (n.size() == 5 && n.compare(0, 3, "map") == 0 && isdigit((unsigned char)n[3]) && isdigit((unsigned char)n[4]))
	{
		s.mapxx = true;
		s.maps.insert(n);
	}
}

void music_or_sound_name(const std::string &name, Signals &s)
{
	std::string n = lower(name);
	if (n.compare(0, 2, "d_") == 0 && n.size() > 2) s.score[G_DOOM_ANY] += 1;
	else if (n.compare(0, 4, "mus_") == 0) s.score[G_HERETIC] += 1;
	else if (n == "dehacked") s.score[G_DOOM_ANY] += 5;
}

// Actor names that only exist in one game family.
void scan_text(std::string text, Signals &s)
{
	text = lower(text);
	struct Word { const char *w; Game g; };
	static const Word words[] = {
		{ "zombieman", G_DOOM_ANY }, { "shotgunguy", G_DOOM_ANY }, { "chaingunguy", G_DOOM_ANY },
		{ "doomimp", G_DOOM_ANY }, { "cacodemon", G_DOOM_ANY }, { "baronofhell", G_DOOM_ANY },
		{ "hellknight", G_DOOM_ANY }, { "cyberdemon", G_DOOM_ANY }, { "spidermastermind", G_DOOM_ANY },
		{ "revenant", G_DOOM_ANY }, { "arachnotron", G_DOOM_ANY }, { "painelemental", G_DOOM_ANY },
		{ "archvile", G_DOOM_ANY }, { "doomplayer", G_DOOM_ANY }, { "supershotgun", G_DOOM_ANY },
		{ "plasmarifle", G_DOOM_ANY }, { "bfg9000", G_DOOM_ANY }, { "rocketlauncher", G_DOOM_ANY },
		{ "hereticplayer", G_HERETIC }, { "goldwand", G_HERETIC }, { "ironlich", G_HERETIC },
		{ "hereticimp", G_HERETIC }, { "sorcerer1", G_HERETIC }, { "phoenixrod", G_HERETIC },
		{ "fighterplayer", G_HEXEN }, { "clericplayer", G_HEXEN }, { "mageplayer", G_HEXEN },
		{ "ettin", G_HEXEN }, { "korax", G_HEXEN }, { "fweapaxe", G_HEXEN },
		{ "strifeplayer", G_STRIFE }, { "acolyte", G_STRIFE }, { "strifehumanoid", G_STRIFE },
		{ "chexplayer", G_CHEX }, { "flemoidus", G_CHEX },
	};
	auto count = [&](const char *w) {
		int n = 0;
		for (size_t p = text.find(w); p != std::string::npos && n < 1000; p = text.find(w, p + 1)) n++;
		return n;
	};
	s.replaces += count(" replaces ");
	s.weapons += count(": weapon") + count(":weapon");
	if (text.find("playerclasses") != std::string::npos || text.find("playerclass ") != std::string::npos) s.playerclasses = true;
	// Whole words only: "ettin" is also inside "settings".
	auto word_char = [](char c) { return isalnum((unsigned char)c) || c == '_'; };
	for (auto &w : words)
	{
		int n = 0;
		size_t len = strlen(w.w);
		for (size_t p = text.find(w.w); p != std::string::npos && n < 10; p = text.find(w.w, p + 1))
		{
			bool before = p > 0 && word_char(text[p - 1]);
			bool after = p + len < text.size() && word_char(text[p + len]);
			if (!before && !after) n++;
		}
		s.score[w.g] += n;
	}
	// GAMEINFO: IWAD = "doom2.wad"
	for (size_t p = text.find("iwad"); p != std::string::npos; p = text.find("iwad", p + 4))
	{
		size_t q = p + 4;
		while (q < text.size() && (text[q] == ' ' || text[q] == '\t')) q++;
		if (q >= text.size() || text[q] != '=') continue;
		size_t a = text.find('"', q), b = a == std::string::npos ? a : text.find('"', a + 1);
		if (b == std::string::npos) continue;
		Game g = game_from_iwad_name(text.substr(a + 1, b - a - 1));
		if (g != G_UNKNOWN) s.declared = g;
	}
}

bool text_lump_name(const std::string &n)
{
	std::string l = lower(n);
	return l == "decorate" || l == "zscript" || l == "gameinfo" || l == "keyconf" || l == "dehacked"
		|| l == "mapinfo" || l == "zmapinfo";
}

int title_prio(const std::string &stem)
{
	std::string l = lower(stem);
	if (l == "titlepic" || l == "title") return 2;
	if (l == "interpic") return 1;
	return 0;
}

void scan_source(Source &src, const std::string &name, Signals &s, int depth);

void scan_wad(Source &src, Signals &s)
{
	uint8_t h[12];
	if (!src.read(0, h, 12)) return;
	if (memcmp(h, "IWAD", 4) == 0) s.iwadHeader = true;
	else if (memcmp(h, "PWAD", 4) == 0) s.pwadHeader = true;
	else return;
	uint32_t n = rd32(h + 4), off = rd32(h + 8);
	if (n > 200000 || uint64_t(off) + uint64_t(n) * 16 > src.size()) return;
	std::vector<uint8_t> dir(size_t(n) * 16);
	if (!src.read(off, dir.data(), dir.size())) return;
	for (uint32_t i = 0; i < n; i++)
	{
		const uint8_t *e = &dir[i * 16];
		char nm[9] = {};
		memcpy(nm, e + 8, 8);
		for (char &c : nm) c = char(toupper((unsigned char)c));
		std::string name = nm;
		s.lumps.insert(name);
		map_name(name, s);
		music_or_sound_name(name, s);
		uint32_t lpos = rd32(e), lsize = rd32(e + 4);
		int tp = title_prio(name);
		if (tp > s.titlePrio && lsize > 8 && lsize <= (4u << 20))
		{
			std::vector<uint8_t> d(lsize);
			if (src.read(lpos, d.data(), lsize)) s.offerTitle(tp, std::move(d));
		}
		if (name == "PLAYPAL" && lsize >= 768 && s.palette.empty())
		{
			s.palette.resize(768);
			if (!src.read(lpos, s.palette.data(), 768)) s.palette.clear();
		}
		if (text_lump_name(name) && lsize && lsize <= MAX_TEXT && s.textUsed + lsize <= MAX_TEXT_TOTAL)
		{
			std::string t(lsize, '\0');
			if (src.read(lpos, &t[0], lsize)) { s.textUsed += lsize; scan_text(t, s); }
		}
	}
	// Some base games ship with a PWAD header; the engine knows them by their lumps, and so do we.
	if (s.pwadHeader)
	{
		auto has = [&](const char *l) { return s.lumps.count(l) > 0; };
		bool chex3 = has("E1M1") && has("CYCLA1") && has("FLMBA1") && has("MAPINFO");
		bool bfg = has("DMENUPIC") && s.maps.size() >= 27;
		s.pwadIwad = chex3 || bfg;
	}

}

bool inflate_raw(const std::vector<uint8_t> &in, std::vector<uint8_t> &out)
{
	z_stream z = {};
	if (inflateInit2(&z, -MAX_WBITS) != Z_OK) return false;
	z.next_in = const_cast<uint8_t *>(in.data()); z.avail_in = uInt(in.size());
	z.next_out = out.data(); z.avail_out = uInt(out.size());
	int r = inflate(&z, Z_FINISH);
	inflateEnd(&z);
	return r == Z_STREAM_END || (r == Z_OK && z.avail_out == 0) || r == Z_BUF_ERROR;
}

bool zip_entry(Source &src, uint32_t lho, uint16_t method, uint32_t csize, uint32_t usize, std::vector<uint8_t> &out)
{
	uint8_t lh[30];
	if (!src.read(lho, lh, 30) || rd32(lh) != 0x04034b50) return false;
	uint64_t data = uint64_t(lho) + 30 + rd16(lh + 26) + rd16(lh + 28);
	out.assign(usize, 0);
	if (method == 0) return csize == usize && src.read(data, out.data(), usize);
	if (method != 8) return false;
	std::vector<uint8_t> comp(csize);
	return src.read(data, comp.data(), csize) && inflate_raw(comp, out);
}

void scan_zip(Source &src, Signals &s, int depth)
{
	uint64_t sz = src.size();
	if (sz < 22) return;
	size_t tail = size_t(std::min<uint64_t>(sz, 65557));
	std::vector<uint8_t> t(tail);
	if (!src.read(sz - tail, t.data(), tail)) return;
	int eocd = -1;
	for (int i = int(tail) - 22; i >= 0; i--) if (rd32(&t[i]) == 0x06054b50) { eocd = i; break; }
	if (eocd < 0) return;
	uint32_t count = rd16(&t[eocd + 10]), cdsize = rd32(&t[eocd + 12]), cdoff = rd32(&t[eocd + 16]);
	if (uint64_t(cdoff) + cdsize > sz || cdsize > (64u << 20)) return;
	std::vector<uint8_t> cd(cdsize);
	if (!src.read(cdoff, cd.data(), cdsize)) return;
	size_t p = 0;
	for (uint32_t i = 0; i < count && p + 46 <= cd.size(); i++)
	{
		const uint8_t *e = &cd[p];
		if (rd32(e) != 0x02014b50) break;
		uint16_t method = rd16(e + 10), nl = rd16(e + 28), xl = rd16(e + 30), cl = rd16(e + 32);
		uint32_t csize = rd32(e + 20), usize = rd32(e + 24), lho = rd32(e + 42);
		if (p + 46 + nl > cd.size()) break;
		std::string path = lower(std::string((const char *)e + 46, nl));
		p += 46 + nl + xl + cl;
		if (path.empty() || path.back() == '/') continue;
		size_t slash = path.rfind('/');
		std::string file = slash == std::string::npos ? path : path.substr(slash + 1);
		std::string dir = slash == std::string::npos ? "" : path.substr(0, slash);
		std::string stem = base_noext(file), ext = ext_of(file);

		if (dir.empty() && file == "iwadinfo.txt")
		{
			s.zipIwad = true;
			std::vector<uint8_t> d;
			if (usize < MAX_TEXT && zip_entry(src, lho, method, csize, usize, d))
			{
				std::string txt(d.begin(), d.end()), l = lower(txt);
				auto val = [&](const char *key) -> std::string {
					size_t k = l.find(key);
					if (k == std::string::npos) return "";
					size_t a = txt.find('"', k), b = a == std::string::npos ? a : txt.find('"', a + 1);
					return b == std::string::npos ? "" : txt.substr(a + 1, b - a - 1);
				};
				s.iwadinfoName = val("name");
				s.iwadinfoGame = lower(val("game"));
			}
			continue;
		}
		if (dir == "maps") map_name(stem, s);
		int tp = title_prio(stem);
		if (tp > s.titlePrio && (dir.empty() || dir == "graphics") && usize > 8 && usize <= (8u << 20))
		{
			std::vector<uint8_t> d;
			if (zip_entry(src, lho, method, csize, usize, d)) s.offerTitle(tp, std::move(d));
		}
		if (stem == "playpal" && s.palette.empty() && usize >= 768)
		{
			std::vector<uint8_t> d;
			if (zip_entry(src, lho, method, csize, usize, d)) { d.resize(768); s.palette = d; }
		}
		if (dir == "music") music_or_sound_name(stem, s);
		if (dir == "sounds" && stem.compare(0, 2, "ds") == 0) s.score[G_DOOM_ANY] += 0;   // too common to count

		bool text = (dir.empty() && text_lump_name(stem)) ||
			(dir.empty() && (stem.compare(0, 8, "decorate") == 0 || stem.compare(0, 7, "zscript") == 0)) ||
			((dir.compare(0, 6, "actors") == 0 || dir.compare(0, 7, "zscript") == 0 || dir.compare(0, 8, "decorate") == 0)
				&& (ext == ".txt" || ext == ".zs" || ext == ".zsc" || ext == ".dec" || ext == ""));
		if (text && usize && usize <= MAX_TEXT && s.textUsed + usize <= MAX_TEXT_TOTAL)
		{
			std::vector<uint8_t> d;
			if (zip_entry(src, lho, method, csize, usize, d))
			{
				s.textUsed += usize;
				scan_text(std::string(d.begin(), d.end()), s);
			}
		}
		// A .wad in the root of an archive is loaded by the engine too: look inside it.
		if (dir.empty() && ext == ".wad" && depth == 0 && usize <= MAX_EMBEDDED_WAD)
		{
			MemSource m;
			if (zip_entry(src, lho, method, csize, usize, m.d))
			{
				Signals inner;
				scan_wad(m, inner);
				s.merge(inner);
			}
		}
	}
}

void scan_source(Source &src, const std::string &name, Signals &s, int depth)
{
	std::string ext = ext_of(name);
	uint8_t magic[4] = {};
	src.read(0, magic, 4);
	if (memcmp(magic, "IWAD", 4) == 0 || memcmp(magic, "PWAD", 4) == 0) scan_wad(src, s);
	else if (rd32(magic) == 0x04034b50) scan_zip(src, s, depth);
	else if (ext == ".deh" || ext == ".bex") s.score[G_DOOM_ANY] += 5;
}

// ---------------------------------------------------------------- classification

Info identify_iwad(const Signals &s, const std::string &path)
{
	Info r;
	r.kind = K_IWAD;
	auto has = [&](const char *l) { return s.lumps.count(l) > 0; };
	// The 2024 re-release (KEX engine) has GAMECONF; BFG Edition has DMENUPIC without it.
	bool kex = has("GAMECONF");
	bool bfg = has("DMENUPIC") && !kex;
	const char *ed = kex ? " (2024 edition)" : bfg ? " (BFG Edition)" : "";
	if (s.zipIwad)
	{
		r.title = s.iwadinfoName.empty() ? base_noext(path) : s.iwadinfoName;
		r.game = G_OTHER;
	}
	else if (has("FREEDM")) { r.title = "FreeDM"; r.game = G_DOOM2; }
	else if (has("FREEDOOM"))
	{
		r.title = has("MAP01") ? "Freedoom: Phase 2" : has("E2M1") ? "Freedoom: Phase 1" : "Freedoom (demo)";
		r.game = has("MAP01") ? G_DOOM2 : G_DOOM1_ULT;
	}
	// Free standalone games, with the engine's own signatures (iwadinfo.txt). They take their own mods only.
	else if (has("0HAWK01") && has("0CARA3")) { r.title = "Harmony"; r.game = G_OTHER; }
	else if (has("HACX-E")) { r.title = "HACX 2.0"; r.game = G_OTHER; }
	else if (has("HACX-R")) { r.title = "HACX: Twitch 'n Kill"; r.game = G_OTHER; }
	else if (has("AD2LIB")) { r.title = "Action Doom 2: Urban Brawl"; r.game = G_OTHER; }
	else if (has("MEOWZEKI") && has("B3DED")) { r.title = "Rise of the Wool Ball"; r.game = G_OTHER; }
	else if (has("ROVEA0") && has("GRLURD01")) { r.title = "Delaweare"; r.game = G_OTHER; }
	else if (has("SQU-IWAD") || has("SQU-SWE1")) { r.title = has("SQU-IWAD") ? "The Adventures of Square" : "The Adventures of Square (Square-ware)"; r.game = G_OTHER; }
	else if (has("BLASPHEM")) { r.title = "Blasphemer"; r.game = G_HERETIC; }
	else if (has("FXAA_F") && has("I_RELB") && has("MAP35")) { r.title = "Strife: Veteran Edition"; r.game = G_STRIFE; }
	else if (has("ENDSTRF")) { r.title = has("MAP02") ? "Strife: Quest for the Sigil" : "Strife (demo)"; r.game = G_STRIFE; }
	else if (has("WINNOWR")) { r.title = has("MAP40") ? "Hexen: Beyond Heretic" : "Hexen (demo)"; r.game = G_HEXEN; }
	else if (has("MUS_E1M1") || has("ADVISOR"))
	{
		r.title = has("E4M1") ? "Heretic: Shadow of the Serpent Riders" : has("E2M1") ? "Heretic" : "Heretic (shareware)";
		r.game = G_HERETIC;
	}
	// The engine's own signatures (iwadinfo.txt): W94_1 alone is not enough, the 2024 Doom re-release has it too.
	else if ((has("CYCLA1") && has("FLMBA1")) || (has("W94_1") && has("POSSH0M0") && has("E4M1")))
	{
		r.title = has("CYCLA1") ? "Chex Quest 3" : "Chex Quest";
		r.game = G_CHEX;
	}
	else if (has("MAP01"))
	{
		if (has("REDTNT2")) r.title = std::string("Final Doom: TNT: Evilution") + ed;
		else if (has("CAMO1")) r.title = std::string("Final Doom: The Plutonia Experiment") + ed;
		else r.title = std::string(kex || bfg ? "Doom II" : "Doom II: Hell on Earth") + ed;
		r.game = G_DOOM2;
	}
	else if (has("E1M1"))
	{
		if (has("E4M1")) { r.title = std::string("The Ultimate Doom") + ed; r.game = G_DOOM1_ULT; }
		else if (has("E2M1")) { r.title = "Doom (registered)"; r.game = G_DOOM1; }
		else { r.title = "Doom (shareware)"; r.game = G_DOOM1; }
	}
	else { r.title = base_noext(path); r.game = G_OTHER; }
	return r;
}

Game classify_mod(const Signals &s)
{
	if (s.declared != G_UNKNOWN)
	{
		// A declared Doom game still tells us which kind of maps are inside.
		Game d = s.declared;
		if (d == G_DOOM1 && s.maxEpisode >= 4) d = G_DOOM1_ULT;
		return d;
	}
	int best = G_DOOM_ANY;
	for (int g : { G_HERETIC, G_HEXEN, G_STRIFE, G_CHEX })
		if (s.score[g] > s.score[best]) best = g;
	if (best != G_DOOM_ANY && s.score[best] >= 2) return Game(best);
	bool doomish = s.score[G_DOOM_ANY] > 0;
	if (s.mapxx && s.emaps) return G_DOOM_ANY;
	if (s.mapxx) return G_DOOM2;
	if (s.emaps) return s.maxEpisode >= 4 ? G_DOOM1_ULT : G_DOOM1;
	return doomish ? G_DOOM_ANY : G_UNKNOWN;
}

// ---------------------------------------------------------------- title pictures

std::string g_thumbDir;
std::vector<std::pair<std::string, Game>> g_iwads;
std::map<std::string, std::vector<uint8_t>> g_palettes;

std::string thumb_file(const std::string &path)
{
	uint32_t h = 2166136261u;
	for (unsigned char c : path) { h ^= c; h *= 16777619u; }
	char b[16]; snprintf(b, sizeof b, "%08x", h);
	return g_thumbDir + b + ".raw";
}

const std::vector<uint8_t> *palette_for(Game g)
{
	const std::string *best = nullptr;
	for (auto &iw : g_iwads)
	{
		int c = (g == G_UNKNOWN) ? (iw.second == G_DOOM2 || iw.second == G_DOOM1 || iw.second == G_DOOM1_ULT ? 0 : 1)
			: Compat(g, iw.second);
		if (c == 0) { best = &iw.first; break; }
		if (!best) best = &iw.first;
	}
	if (!best) return nullptr;
	auto it = g_palettes.find(*best);
	if (it == g_palettes.end())
	{
		FileSource src(*best);
		Signals s;
		scan_wad(src, s);
		it = g_palettes.emplace(*best, s.palette).first;
	}
	return it->second.size() >= 768 ? &it->second : nullptr;
}

// Decodes PNG/JPG, Doom's patch format or a raw 320x200 screen into RGBA.
bool decode_title(const std::vector<uint8_t> &d, const std::vector<uint8_t> *pal, std::vector<uint8_t> &out,
	int &w, int &h, bool &doomAspect)
{
	if (d.size() > 8 && (memcmp(d.data(), "\x89PNG", 4) == 0 || (d[0] == 0xFF && d[1] == 0xD8)))
	{
		int n;
		unsigned char *p = stbi_load_from_memory(d.data(), int(d.size()), &w, &h, &n, 4);
		if (!p) return false;
		out.assign(p, p + size_t(w) * h * 4);
		stbi_image_free(p);
		doomAspect = (w * 10 == h * 16);
		return true;
	}
	if (!pal) return false;
	auto put = [&](size_t i, uint8_t c) {
		out[i * 4] = (*pal)[c * 3]; out[i * 4 + 1] = (*pal)[c * 3 + 1]; out[i * 4 + 2] = (*pal)[c * 3 + 2]; out[i * 4 + 3] = 255;
	};
	doomAspect = true;
	if (d.size() == 64000)
	{
		w = 320; h = 200; out.assign(size_t(w) * h * 4, 0);
		for (size_t i = 0; i < 64000; i++) put(i, d[i]);
		return true;
	}
	if (d.size() < 8) return false;
	w = rd16(&d[0]); h = rd16(&d[2]);
	if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || d.size() < 8 + size_t(w) * 4) return false;
	out.assign(size_t(w) * h * 4, 0);
	for (int x = 0; x < w; x++)
	{
		uint32_t off = rd32(&d[8 + x * 4]);
		int top = -1;
		while (off < d.size() && d[off] != 0xFF)
		{
			if (off + 3 > d.size()) return false;
			int delta = d[off], len = d[off + 1];
			top = (delta <= top) ? top + delta : delta;   // tall patches
			if (off + 3 + len > d.size()) return false;
			for (int i = 0; i < len; i++)
				if (top + i < h) put(size_t(top + i) * w + x, d[off + 3 + i]);
			off += len + 4;
		}
	}
	return true;
}

// Shrinks a picture to fit in 320x240 (box filter) and saves it for the launcher.
bool save_thumb(const std::string &path, std::vector<uint8_t> &rgba, int w, int h, bool doomAspect)
{
	int tw = w, th = h;
	while (tw > 320 || th > 240) { tw = (tw + 1) / 2; th = (th + 1) / 2; }
	std::vector<uint8_t> t(size_t(tw) * th * 4);
	for (int y = 0; y < th; y++)
		for (int x = 0; x < tw; x++)
		{
			int x0 = x * w / tw, x1 = std::max(x0 + 1, (x + 1) * w / tw), y0 = y * h / th, y1 = std::max(y0 + 1, (y + 1) * h / th);
			unsigned acc[4] = {}, n = 0;
			for (int yy = y0; yy < y1; yy++)
				for (int xx = x0; xx < x1; xx++, n++)
					for (int c = 0; c < 4; c++) acc[c] += rgba[(size_t(yy) * w + xx) * 4 + c];
			for (int c = 0; c < 4; c++) t[(size_t(y) * tw + x) * 4 + c] = uint8_t(acc[c] / n);
		}
	FILE *f = fopen(thumb_file(path).c_str(), "wb");
	if (!f) return false;
	uint32_t hdr[4] = { 0x3154584e /* NXT1 */, uint32_t(tw), uint32_t(th), doomAspect ? 1u : 0u };
	bool ok = fwrite(hdr, sizeof hdr, 1, f) == 1 && fwrite(t.data(), 1, t.size(), f) == t.size();
	fclose(f);
	return ok;
}

bool make_thumb(const std::string &path, Signals &s, Game g)
{
	if (s.title.empty() || g_thumbDir.empty()) return false;
	const std::vector<uint8_t> *pal = s.palette.size() >= 768 ? &s.palette : palette_for(g);
	std::vector<uint8_t> rgba;
	int w, h;
	bool doomAspect;
	return decode_title(s.title, pal, rgba, w, h, doomAspect) && save_thumb(path, rgba, w, h, doomAspect);
}

struct CacheEntry { uint64_t size, mtime; int kind, game; std::string title; int maps = 0, tc = 0, thumb = 0; };
std::map<std::string, CacheEntry> g_cache;
bool g_dirty = false;

bool loadable(const std::string &n)
{
	static const char *exts[] = { ".wad", ".pk3", ".pk7", ".zip", ".7z", ".deh", ".bex", ".ipk3", ".ipk7", ".iwad", ".pke", ".lmp" };
	std::string e = ext_of(n);
	for (const char *x : exts) if (e == x) return true;
	return false;
}

} // namespace

void LoadCache(const std::string &file)
{
	g_cache.clear();
	FILE *f = fopen(file.c_str(), "r");
	if (!f) return;
	char line[1024];
	if (!fgets(line, sizeof line, f) || strncmp(line, CACHE_VERSION, strlen(CACHE_VERSION)) != 0) { fclose(f); return; }
	while (fgets(line, sizeof line, f))
	{
		// path|size|mtime|kind|game|title
		std::string l = line;
		while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
		std::vector<std::string> p;
		size_t a = 0;
		for (int i = 0; i < 8; i++)
		{
			size_t b = l.find('|', a);
			if (b == std::string::npos) break;
			p.push_back(l.substr(a, b - a)); a = b + 1;
		}
		if (p.size() != 8) continue;
		g_cache[p[0]] = { strtoull(p[1].c_str(), nullptr, 10), strtoull(p[2].c_str(), nullptr, 10),
			atoi(p[3].c_str()), atoi(p[4].c_str()), l.substr(a), atoi(p[5].c_str()), atoi(p[6].c_str()), atoi(p[7].c_str()) };
	}
	fclose(f);
	g_dirty = false;
}

void SaveCache(const std::string &file)
{
	if (!g_dirty) return;
	FILE *f = fopen(file.c_str(), "w");
	if (!f) return;
	fprintf(f, "%s\n", CACHE_VERSION);
	for (auto &e : g_cache)
		fprintf(f, "%s|%llu|%llu|%d|%d|%d|%d|%d|%s\n", e.first.c_str(), (unsigned long long)e.second.size,
			(unsigned long long)e.second.mtime, e.second.kind, e.second.game, e.second.maps, e.second.tc,
			e.second.thumb, e.second.title.c_str());
	fclose(f);
	g_dirty = false;
}

Info Scan(const std::string &path, bool folder)
{
	// Cache key: size and date of the file, or the sum and newest date of the folder's files.
	std::vector<std::string> files;
	uint64_t size = 0, mtime = 0;
	if (folder)
	{
		if (DIR *d = opendir(path.c_str()))
		{
			while (dirent *e = readdir(d))
				if (e->d_name[0] != '.' && loadable(e->d_name)) files.push_back(path + "/" + e->d_name);
			closedir(d);
		}
	}
	else files.push_back(path);
	for (auto &f : files)
	{
		struct stat st;
		if (stat(f.c_str(), &st) == 0) { size += uint64_t(st.st_size); mtime = std::max<uint64_t>(mtime, uint64_t(st.st_mtime)); }
	}
	auto it = g_cache.find(path);
	if (it != g_cache.end() && it->second.size == size && it->second.mtime == mtime)
		return { Kind(it->second.kind), Game(it->second.game), it->second.title, it->second.maps,
			it->second.tc != 0, it->second.thumb != 0 };

	Signals all;
	Info r;
	bool anyIwad = false;
	Signals iwadSig;
	for (auto &f : files)
	{
		FileSource src(f);
		if (!src.f) continue;
		Signals s;
		scan_source(src, f, s, 0);
		if (!folder && (s.iwadHeader || s.zipIwad || s.pwadIwad)) { anyIwad = true; iwadSig = s; }
		all.merge(s);
	}
	if (anyIwad)
	{
		r = identify_iwad(iwadSig, path);
		r.maps = int(iwadSig.maps.size());
		r.thumb = make_thumb(path, iwadSig, r.game);
	}
	else
	{
		r.kind = files.empty() ? K_UNKNOWN : K_MOD;
		r.game = classify_mod(all);
		r.maps = int(all.maps.size());
		r.tc = r.maps > 0 && (all.playerclasses || all.weapons >= 3 || all.replaces >= 15);
		r.thumb = r.maps > 0 && make_thumb(path, all, r.game);
	}
	g_cache[path] = { size, mtime, int(r.kind), int(r.game), r.title, r.maps, r.tc ? 1 : 0, r.thumb ? 1 : 0 };
	g_dirty = true;
	return r;
}

void RegisterIwad(const std::string &path, Game g) { g_iwads.push_back({ path, g }); }
void SetThumbDir(const std::string &dir) { g_thumbDir = dir; g_iwads.clear(); }

bool LoadThumb(const std::string &path, std::vector<uint8_t> &rgba, int &w, int &h, bool &doomAspect)
{
	FILE *f = fopen(thumb_file(path).c_str(), "rb");
	if (!f) return false;
	uint32_t hdr[4];
	bool ok = fread(hdr, sizeof hdr, 1, f) == 1 && hdr[0] == 0x3154584e && hdr[1] && hdr[2] && hdr[1] <= 4096 && hdr[2] <= 4096;
	if (ok)
	{
		w = int(hdr[1]); h = int(hdr[2]); doomAspect = hdr[3] != 0;
		rgba.resize(size_t(w) * h * 4);
		ok = fread(rgba.data(), 1, rgba.size(), f) == rgba.size();
	}
	fclose(f);
	return ok;
}

int Compat(Game mod, Game iwad)
{
	if (mod == G_UNKNOWN || iwad == G_UNKNOWN || iwad == G_OTHER) return 2;
	switch (mod)
	{
	case G_DOOM_ANY: return (iwad == G_DOOM1 || iwad == G_DOOM1_ULT || iwad == G_DOOM2) ? 0 : 1;
	case G_DOOM1: return (iwad == G_DOOM1 || iwad == G_DOOM1_ULT) ? 0 : 1;
	case G_DOOM1_ULT: return iwad == G_DOOM1_ULT ? 0 : 1;
	case G_OTHER: return 2;
	default: return mod == iwad ? 0 : 1;
	}
}

const char *Tag(Game g)
{
	static const char *t[G_COUNT] = { "?", "DOOM", "DOOM 1", "ULT. DOOM", "DOOM II", "HERETIC", "HEXEN", "STRIFE", "CHEX", "OTHER" };
	return t[g];
}

const char *Needs(Game g)
{
	static const char *t[G_COUNT] = { "", "a Doom game", "Doom", "The Ultimate Doom", "Doom II", "Heretic", "Hexen", "Strife", "Chex Quest", "" };
	return t[g];
}

void GameColor(Game g, uint8_t &r, uint8_t &gr, uint8_t &b)
{
	static const uint8_t c[G_COUNT][3] = {
		{ 150, 150, 150 },   // unknown: grey
		{ 230, 205, 150 },   // any Doom: bone
		{ 255, 170, 40 },    // Doom 1: orange
		{ 255, 170, 40 },    // Ultimate Doom: orange
		{ 95, 170, 255 },    // Doom II: blue
		{ 120, 205, 85 },    // Heretic: green
		{ 215, 110, 230 },   // Hexen: magenta
		{ 70, 200, 190 },    // Strife: teal
		{ 255, 150, 190 },   // Chex: pink
		{ 190, 175, 160 },   // other: stone
	};
	r = c[g][0]; gr = c[g][1]; b = c[g][2];
}
}
