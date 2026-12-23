/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * =======================================================================
 *
 * The re-release's game code (id Software and Nightdive Studios, 2023,
 * https://github.com/id-Software/quake2-rerelease-dll), or a mod made
 * from it, on Yamagi Quake II Remaster's game interface.
 *
 * The two sides have entities of different shapes. The game keeps its
 * own; the server gets a copy of the part it needs ("proxies"), brought
 * up to date whenever the game hands over control or links an entity.
 * The idea is the one of game3_proxy.c in Q2PRO's rerelease-game branch
 * (Frank Richter), which joins the same two worlds the other way round.
 *
 * =======================================================================
 */
#include "g_local.h"
#include "yq_abi.h"
#include "rr_client.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

extern game_export_t *GetGameAPI(game_import_t *import);
extern void Pmove(pmove_t *pmove);

namespace
{

yq_import_t yq;
yq_export_t yqe;
game_import_t rgi;
game_export_t *ge;

yq_edict_t *proxies;
yq_gclient_t *pclients;
int num_pclients;
uint32_t frame_count;
bool events_sent; // the frame of the events that the entities carry has gone out

inline const float *V(gvec3_cref_t v) { return &v.x; }
inline float *Vm(gvec3_t &v) { return &v.x; }
inline int index_of(const edict_t *e) { return static_cast<int>(e - ge->edicts); }
inline yq_edict_t *proxy_of(const edict_t *e) { return e ? &proxies[index_of(e)] : nullptr; }
inline edict_t *real_of(const yq_edict_t *p) { return p ? &ge->edicts[p - proxies] : nullptr; }

/* ------------------------------------------------------------------ */
/* Strings: "$..." keys of localization/loc_*.txt, with {0} {1}... */

inline double now_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

const char *lookup(const char *s)
{
	return (s && s[0] == '$') ? yq.LocalizationMessage(s, nullptr) : (s ? s : "");
}

std::string localize(const char *base, const char **args, size_t num_args)
{
	std::string out;
	size_t next = 0;

	for (const char *p = lookup(base); *p; p++)
	{
		const char *end;

		if (*p == '{' && p[1] == '{')
		{
			out += '{';
			p++;
		}
		else if (*p == '}' && p[1] == '}')
		{
			out += '}';
			p++;
		}
		else if (*p == '{' && (end = strchr(p, '}')))
		{
			size_t i = (p[1] >= '0' && p[1] <= '9') ? strtoul(p + 1, nullptr, 10) : next++;

			if (i < num_args)
			{
				out += lookup(args[i]);
			}

			p = end;
		}
		else
		{
			out += *p;
		}
	}

	return out;
}

/* ------------------------------------------------------------------ */
/* Cvars: the game keeps pointers to its own kind of cvar_t */

struct cvar_mirror_t
{
	cvar_t rr;
	yq_cvar_t *yq;
	std::string seen;
};

std::unordered_map<std::string, cvar_mirror_t> *cvars;

void cvar_update(cvar_mirror_t &m)
{
	const char *s = m.yq->string ? m.yq->string : "";

	if (m.seen != s)
	{
		m.seen = s;
		m.rr.modified_count++;

		if (!m.rr.modified_count)
		{
			m.rr.modified_count = 1;
		}
	}

	m.rr.name = m.yq->name;
	m.rr.string = m.yq->string;
	m.rr.latched_string = m.yq->latched_string;
	m.rr.flags = static_cast<cvar_flags_t>(m.yq->flags & 0x1f);
	m.rr.value = m.yq->value;
	m.rr.integer = m.yq->string ? atoi(m.yq->string) : 0;
	m.rr.next = nullptr;
}

cvar_t *cvar_mirror(yq_cvar_t *v)
{
	if (!v)
	{
		return nullptr;
	}

	auto it = cvars->find(v->name);

	if (it == cvars->end())
	{
		it = cvars->emplace(v->name, cvar_mirror_t{}).first;
		it->second.rr.modified_count = 0;
		it->second.seen = "\x01";
	}

	it->second.yq = v;
	cvar_update(it->second);

	return &it->second.rr;
}

void cvars_update()
{
	for (auto &c : *cvars)
	{
		cvar_update(c.second);
	}
}

cvar_t *i_cvar(const char *name, const char *value, cvar_flags_t flags)
{
	if (!strcmp(name, "maxentities"))
	{
		// the server and its protocol stop there
		yq_cvar_t *v = yq.cvar(name, "2048", flags & 0x1f);

		if (atoi(v->string) != YQ_MAX_EDICTS)
		{
			v = yq.cvar_forceset(name, "2048");
		}

		return cvar_mirror(v);
	}

	return cvar_mirror(yq.cvar(name, value, flags & 0x1f));
}

cvar_t *i_cvar_set(const char *name, const char *value) { return cvar_mirror(yq.cvar_set(name, value)); }
cvar_t *i_cvar_forceset(const char *name, const char *value) { return cvar_mirror(yq.cvar_forceset(name, value)); }

/* ------------------------------------------------------------------ */
/* Config strings */

int cs_out(int i)
{
	if (i < CS_AIRACCEL)
	{
		return (i <= CS_STATUSBAR) ? i : -1;
	}

	if (i < CS_MODELS)
	{
		return YQ_CS_AIRACCEL + (i - CS_AIRACCEL);
	}

	static const struct { int from, to, max, ymax; } ranges[] = {
		{CS_MODELS, YQ_CS_MODELS, MAX_MODELS, YQ_MAX_MODELS}, {CS_SOUNDS, YQ_CS_SOUNDS, MAX_SOUNDS, YQ_MAX_SOUNDS},
		{CS_IMAGES, YQ_CS_IMAGES, MAX_IMAGES, YQ_MAX_IMAGES}, {CS_LIGHTS, YQ_CS_LIGHTS, MAX_LIGHTSTYLES, YQ_MAX_LIGHTSTYLES},
		{CS_SHADOWLIGHTS, YQ_CS_SHADOWLIGHTS, MAX_SHADOW_LIGHTS, YQ_MAX_SHADOW_LIGHTS},
		{CS_ITEMS, YQ_CS_ITEMS, MAX_ITEMS, YQ_MAX_ITEMS}, {CS_PLAYERSKINS, YQ_CS_PLAYERSKINS, MAX_CLIENTS, YQ_MAX_CLIENTS}};

	if (i == CONFIG_STORY)
	{
		return YQ_CS_STORY;
	}

	for (const auto &r : ranges)
	{
		if (i >= r.from && i < r.from + r.max)
		{
			return (i - r.from < r.ymax) ? r.to + (i - r.from) : -1;
		}
	}

	if (i >= CS_GENERAL && i < CS_WHEEL_WEAPONS && i - CS_GENERAL < YQ_MAX_GENERAL)
	{
		return YQ_CS_GENERAL + (i - CS_GENERAL);
	}

	return -1; // the wheels' lists: ours comes from g_wheel.c's counterpart below
}

/* One word of a layout string, or a "quoted" one. */
bool layout_token(const char *&p, std::string &out)
{
	out.clear();

	while (*p && static_cast<unsigned char>(*p) <= ' ')
	{
		p++;
	}

	if (!*p)
	{
		return false;
	}

	if (*p == '"')
	{
		for (p++; *p && *p != '"'; p++)
		{
			out += *p;
		}

		if (*p)
		{
			p++;
		}

		return true;
	}

	while (static_cast<unsigned char>(*p) > ' ')
	{
		out += *p++;
	}

	return true;
}

size_t text_columns(const std::string &s)
{
	size_t n = 0;

	for (unsigned char c : s)
	{
		n += (c & 0xc0) != 0x80;
	}

	return n;
}

std::string quoted(std::string s)
{
	for (char &c : s)
	{
		if (c == '"')
		{
			c = '\'';
		}
	}

	return '"' + s + '"';
}

/*
 * Layouts (status bar, help computer, scores): the re-release has commands
 * for translated text, text aligned to the right and tables; here they
 * become the ones that this engine knows.
 */
std::string layout_out(const char *p)
{
	std::string out, t, x_mode = "xv", y_mode = "yv";
	int x = 0, y = 0;
	std::vector<std::vector<std::string>> table;

	auto number = [&]() { layout_token(p, t); return atoi(t.c_str()); };
	auto put = [&](const std::string &s) { out += s; out += ' '; };

	while (layout_token(p, t))
	{
		if (t == "xl" || t == "xr" || t == "xv")
		{
			x_mode = t;
			x = number();
			put(x_mode + ' ' + std::to_string(x));
		}
		else if (t == "yt" || t == "yb" || t == "yv")
		{
			y_mode = t;
			y = number();
			put(y_mode + ' ' + std::to_string(y));
		}
		else if (t == "loc_stat_string" || t == "loc_stat_cstring" || t == "loc_stat_cstring2")
		{
			put("stat_string " + std::to_string(number()));
		}
		else if (t == "loc_stat_rstring" || t == "lives_num" || t == "stat_pname" || t == "dogtag" || t == "time_limit")
		{
			number();
		}
		else if (t == "health_bars")
		{
			put("health_bars " + std::to_string(STAT_HEALTH_BARS) + ' ' + std::to_string(cs_out(CONFIG_HEALTH_BAR_NAME)));
		}
		else if (t.compare(0, 4, "loc_") == 0)
		{
			std::string cmd = t.substr(4), base;
			const char *argv[MAX_LOCALIZATION_ARGS];
			std::vector<std::string> args;
			int n = number();

			layout_token(p, base);

			for (int i = 0; i < n; i++)
			{
				layout_token(p, t);
				args.push_back(t);
			}

			for (int i = 0; i < n && i < static_cast<int>(MAX_LOCALIZATION_ARGS); i++)
			{
				argv[i] = args[i].c_str();
			}

			std::string text = localize(base.c_str(), argv, std::min<size_t>(n, MAX_LOCALIZATION_ARGS));

			if (cmd == "rstring" || cmd == "rstring2")
			{
				put(x_mode + ' ' + std::to_string(x - 8 * static_cast<int>(text_columns(text))));
				put((cmd == "rstring" ? "string " : "string2 ") + quoted(text));
				put(x_mode + ' ' + std::to_string(x));
			}
			else
			{
				put(cmd + ' ' + quoted(text));
			}
		}
		else if (t == "string" || t == "string2" || t == "cstring" || t == "cstring2")
		{
			std::string cmd = t;

			layout_token(p, t);
			put(cmd + ' ' + quoted(lookup(t.c_str())));
		}
		else if (t == "start_table" || t == "table_row")
		{
			int n = number();

			if (table.empty() || t != "")
			{
				table.emplace_back();
			}

			for (int i = 0; i < n; i++)
			{
				layout_token(p, t);
				table.back().push_back(lookup(t.c_str()));
			}
		}
		else if (t == "draw_table")
		{
			std::vector<size_t> width;
			size_t total = 0;

			for (const auto &row : table)
			{
				for (size_t c = 0; c < row.size(); c++)
				{
					if (c == width.size())
					{
						width.push_back(0);
					}

					width[c] = std::max(width[c], text_columns(row[c]) + 2);
				}
			}

			for (size_t w : width)
			{
				total += w;
			}

			put("xv " + std::to_string(160 - static_cast<int>(total) * 4));

			for (size_t r = 0; r < table.size(); r++)
			{
				std::string line;

				for (size_t c = 0; c < table[r].size(); c++)
				{
					line += table[r][c];
					line.append(width[c] - text_columns(table[r][c]), ' ');
				}

				put(y_mode + ' ' + std::to_string(y + static_cast<int>(r) * 10));
				put((r ? "string " : "string2 ") + quoted(line));
			}

			table.clear();
			put(y_mode + ' ' + std::to_string(y));
			put(x_mode + ' ' + std::to_string(x));
		}
		else
		{
			// "client", "ctf", "picn", numbers...: the same on both sides
			put(t.find(' ') == std::string::npos ? t : quoted(t));
		}
	}

	return out;
}

void i_configstring(int num, const char *string)
{
	int out = cs_out(num);

	if (out < 0)
	{
		return;
	}

	if (num == CS_STATUSBAR)
	{
		yq.configstring(out, layout_out(string).c_str());
		return;
	}

	if (num >= CS_ITEMS && num < CS_ITEMS + static_cast<int>(MAX_ITEMS))
	{
		string = lookup(string);
	}
	else if (num == CS_NAME)
	{
		string = lookup(string);
	}

	std::string s = string ? string : "";

	if (num >= CS_PLAYERSKINS && num < CS_PLAYERSKINS + static_cast<int>(MAX_CLIENTS))
	{
		// name\\model/skin\\dogtag: the client here takes all that follows the name for the skin
		size_t n = s.find('\\');

		if (n != std::string::npos && (n = s.find('\\', n + 1)) != std::string::npos)
		{
			s.resize(n);
		}
	}

	if (s.size() > 63 && num != CONFIG_STORY)
	{
		size_t n = 63;

		while (n && (static_cast<unsigned char>(s[n]) & 0xc0) == 0x80)
		{
			n--;
		}

		s.resize(n);
	}

	yq.configstring(out, s.c_str());
}

const char *i_get_configstring(int num)
{
	int out = cs_out(num);

	return (out < 0) ? "" : yq.GetConfigString(out);
}

/* "The model of this player" is 255 to the game and the last one of the list to the engine, where 255 is a model like
 * any other. */
const int MODEL_255 = static_cast<int>(MAX_MODELS) - 1;

int model_out(int i) { return i == MODELINDEX_PLAYER ? YQ_MAX_MODELS - 1 : i == MODEL_255 ? MODELINDEX_PLAYER : i; }
int model_in(int i) { return i == MODELINDEX_PLAYER ? MODEL_255 : i; }

int i_modelindex(const char *name) { return (name && name[0]) ? model_in(yq.modelindex(name)) : 0; }
int i_soundindex(const char *name) { return (name && name[0]) ? yq.soundindex(name) : 0; }

int i_imageindex(const char *name)
{
	// The engine has room for 256, and draws the wheels by itself.
	if (!name || !name[0] || !strncmp(name, "wheel/", 6))
	{
		return 0;
	}

	return yq.imageindex(name);
}

/* ------------------------------------------------------------------ */
/* Entities */

short short_coord(float f)
{
	return static_cast<short>(std::clamp(f * 8.0f, -32768.0f, 32767.0f));
}

void blend_add(float *blend, float r, float g, float b, float a)
{
	if (a <= 0.0f)
	{
		return;
	}

	float a2 = blend[3] + (1.0f - blend[3]) * a, a3 = blend[3] / a2;

	blend[0] = blend[0] * a3 + r * (1.0f - a3);
	blend[1] = blend[1] * a3 + g * (1.0f - a3);
	blend[2] = blend[2] * a3 + b * (1.0f - a3);
	blend[3] = a2;
}

void client_out(const edict_t *e, yq_gclient_t *out)
{
	const player_state_t &ps = e->client->ps;
	yq_player_state_t &o = out->ps;

	static const int types[] = {0, 0, 1, 1, 2, 3, 4}; // PM_NORMAL, SPECTATOR, DEAD, GIB, FREEZE there

	o.pmove.pm_type = types[ps.pmove.pm_type];
	o.pmove.pm_flags = static_cast<yq_byte>(ps.pmove.pm_flags & 0x7f);
	o.pmove.pm_time = static_cast<yq_byte>(std::min(ps.pmove.pm_time / 8, 255));
	o.pmove.gravity = ps.pmove.gravity;

	for (int i = 0; i < 3; i++)
	{
		o.pmove.origin[i] = short_coord(V(ps.pmove.origin)[i]);
		o.pmove.velocity[i] = short_coord(V(ps.pmove.velocity)[i]);
		o.pmove.delta_angles[i] = static_cast<short>(static_cast<int>(V(ps.pmove.delta_angles)[i] * 65536.0f / 360.0f) & 65535);
		o.viewangles[i] = V(ps.viewangles)[i];
		o.viewoffset[i] = V(ps.viewoffset)[i];
		o.kick_angles[i] = V(ps.kick_angles)[i];
		o.gunangles[i] = V(ps.gunangles)[i];
		o.gunoffset[i] = V(ps.gunoffset)[i];
	}

	o.viewoffset[2] += ps.pmove.viewheight; // sent apart by the re-release
	o.gunindex = model_out(ps.gunindex);
	o.gunframe = ps.gunframe;
	o.fov = ps.fov;
	o.rdflags = ps.rdflags & (RDF_UNDERWATER | RDF_NOWORLDMODEL | RDF_IRGOGGLES | RDF_UVGOGGLES);

	// The re-release's client adds the water by itself.
	yq_vec3_t eye;

	for (int i = 0; i < 3; i++)
	{
		eye[i] = V(ps.pmove.origin)[i] + o.viewoffset[i];
	}

	int contents = yq.pointcontents(eye);

	memset(o.blend, 0, sizeof(o.blend));

	if (contents & (CONTENTS_LAVA | CONTENTS_SLIME | CONTENTS_WATER))
	{
		o.rdflags |= RDF_UNDERWATER;
	}

	if (contents & (CONTENTS_SOLID | CONTENTS_LAVA))
	{
		blend_add(o.blend, 1.0f, 0.3f, 0.0f, 0.6f);
	}
	else if (contents & CONTENTS_SLIME)
	{
		blend_add(o.blend, 0.0f, 0.1f, 0.05f, 0.6f);
	}
	else if (contents & CONTENTS_WATER)
	{
		blend_add(o.blend, 0.5f, 0.3f, 0.2f, 0.4f);
	}

	blend_add(o.blend, ps.screen_blend[0], ps.screen_blend[1], ps.screen_blend[2], ps.screen_blend[3]);
	blend_add(o.blend, ps.damage_blend[0], ps.damage_blend[1], ps.damage_blend[2], ps.damage_blend[3]);

	for (size_t i = 0; i < YQ_MAX_XSTATS && i < MAX_STATS; i++)
	{
		out->ps_rrstats[i] = ps.stats[i];
	}

	for (int i : {STAT_PICKUP_STRING, STAT_SELECTED_ITEM_NAME, STAT_COOP_RESPAWN, STAT_CHASE, STAT_CTF_MATCH, STAT_CTF_TEAMINFO})
	{
		if (ps.stats[i])
		{
			out->ps_rrstats[i] = static_cast<short>(std::max(cs_out(ps.stats[i]), 0));
		}
	}

	memcpy(o.stats, out->ps_rrstats, sizeof(o.stats));
	out->ping = e->client->ping;
}

void edict_out(int i)
{
	const edict_t *e = &ge->edicts[i];
	yq_edict_t *p = &proxies[i];

	p->client = (i >= 1 && i <= num_pclients && e->client) ? &pclients[i - 1] : nullptr;
	p->inuse = e->inuse;

	if (!e->inuse && !p->client)
	{
		return;
	}

	const entity_state_t &s = e->s;

	p->s.number = i;

	for (int k = 0; k < 3; k++)
	{
		p->s.origin[k] = V(s.origin)[k];
		p->s.angles[k] = V(s.angles)[k];
		p->s.old_origin[k] = V(s.old_origin)[k];
		p->mins[k] = V(e->mins)[k];
		p->maxs[k] = V(e->maxs)[k];
		p->rrs.scale[k] = s.scale ? s.scale : 1.0f;
	}

	p->s.modelindex = model_out(s.modelindex);
	p->s.modelindex2 = model_out(s.modelindex2);
	p->s.modelindex3 = model_out(s.modelindex3);
	p->s.modelindex4 = model_out(s.modelindex4);
	p->s.frame = s.frame;
	// Only the player and the model of its weapon: the rest of the bits are the re-release's client's business.
	p->s.skinnum = (p->client && !(s.renderfx & RF_BEAM)) ? (s.skinnum & 0xffff) : s.skinnum;
	p->s.effects = static_cast<uint32_t>(s.effects);
	p->rrs.effects = ((s.effects & EF_HOLOGRAM) ? 1 : 0) | ((s.effects & EF_FLASHLIGHT) ? 2 : 0) | ((s.effects & EF_TELEPORTER2) ? 4 : 0);
	p->rrs.alpha = s.alpha;
	// The bits from 22 on (and 14) mean other things on this side.
	p->s.renderfx = s.renderfx & (0x003fffff & ~static_cast<uint32_t>(RF_CASTSHADOW));
	p->s.sound = s.sound;
	p->s.event = s.event;
	p->svflags = e->svflags & (SVF_NOCLIENT | SVF_DEADMONSTER | SVF_MONSTER);
	p->solid = e->solid;
	p->clipmask = e->clipmask;
	p->owner = proxy_of(e->owner);

	if (p->client)
	{
		client_out(e, p->client);
	}
}

void link_back(int i)
{
	edict_t *e = &ge->edicts[i];
	const yq_edict_t *p = &proxies[i];

	for (int k = 0; k < 3; k++)
	{
		Vm(e->s.old_origin)[k] = p->s.old_origin[k];
		Vm(e->absmin)[k] = p->absmin[k];
		Vm(e->absmax)[k] = p->absmax[k];
		Vm(e->size)[k] = p->size[k];
	}

	e->s.solid = p->s.solid;
	e->areanum = p->areanum;
	e->areanum2 = p->areanum2;
	e->linkcount = p->linkcount;
	e->linked = p->area.prev != nullptr;
}

void sync_out()
{
	yqe.num_edicts = static_cast<int>(ge->num_edicts);

	for (int i = 0; i < yqe.num_edicts; i++)
	{
		edict_out(i);
	}
}

void proxies_clear()
{
	memset(proxies, 0, sizeof(proxies[0]) * YQ_MAX_EDICTS);
	proxies[0].s.modelindex = MODELINDEX_WORLD;
	proxies[0].solid = SOLID_BSP;
	proxies[0].inuse = true;
}

/* Every call into the game starts here and ends in leave(). */
void enter()
{
	cvars_update();

	if (events_sent)
	{
		events_sent = false;
		ge->PrepFrame();
	}
}

void leave()
{
	sync_out();
}

void i_linkentity(edict_t *e)
{
	int i = index_of(e);

	yqe.num_edicts = std::max(yqe.num_edicts, static_cast<int>(ge->num_edicts));
	proxies[i].linkcount = e->linkcount;
	edict_out(i);
	yq.linkentity(&proxies[i]);
	link_back(i);

	if (i == 0)
	{
		e->linked = true;
	}
}

void i_unlinkentity(edict_t *e)
{
	yq.unlinkentity(proxy_of(e));
	e->linked = false;
}

void i_setmodel(edict_t *e, const char *name)
{
	int i = index_of(e);
	yq_edict_t *p = &proxies[i];

	yqe.num_edicts = std::max(yqe.num_edicts, static_cast<int>(ge->num_edicts));
	p->linkcount = e->linkcount;
	edict_out(i);
	yq.setmodel(p, name);
	e->s.modelindex = model_in(p->s.modelindex);

	if (name && name[0] == '*')
	{
		for (int k = 0; k < 3; k++)
		{
			Vm(e->mins)[k] = p->mins[k];
			Vm(e->maxs)[k] = p->maxs[k];
		}

		link_back(i);
	}
}

/* ------------------------------------------------------------------ */
/* Collision, with the re-release's rules: players and projectiles are contents of their own */

std::unordered_map<const yq_csurface_t *, csurface_t> *surfaces;

csurface_t *surface_in(const yq_csurface_t *s)
{
	if (!s)
	{
		return nullptr;
	}

	auto it = surfaces->find(s);

	if (it == surfaces->end())
	{
		csurface_t n{};

		Q_strlcpy(n.name, std::string(s->name, strnlen(s->name, sizeof(s->name))).c_str(), sizeof(n.name));
		Q_strlcpy(n.material, std::string(s->material, strnlen(s->material, sizeof(s->material))).c_str(), sizeof(n.material));
		n.flags = static_cast<surfflags_t>(s->flags);
		n.id = static_cast<uint32_t>(surfaces->size() + 1);
		it = surfaces->emplace(s, n).first;
	}

	return &it->second;
}

trace_t trace_in(const yq_trace_t &t, edict_t *ent)
{
	trace_t r{};

	r.allsolid = t.allsolid;
	r.startsolid = t.startsolid;
	r.fraction = t.fraction;
	r.endpos = {t.endpos[0], t.endpos[1], t.endpos[2]};
	r.plane.normal = {t.plane.normal[0], t.plane.normal[1], t.plane.normal[2]};
	r.plane.dist = t.plane.dist;
	r.plane.type = t.plane.type;
	r.plane.signbits = t.plane.signbits;
	r.surface = surface_in(t.surface);
	r.contents = static_cast<contents_t>(t.contents);
	r.ent = ent;

	return r;
}

const yq_vec3_t no_size = {0, 0, 0};

/* what an entity without a brush model is made of */
contents_t body_contents(const edict_t *e)
{
	if (e->svflags & SVF_PLAYER)
	{
		return CONTENTS_PLAYER;
	}

	if (e->svflags & SVF_DEADMONSTER)
	{
		return CONTENTS_DEADMONSTER;
	}

	if (e->svflags & SVF_PROJECTILE)
	{
		return CONTENTS_PROJECTILE;
	}

	return CONTENTS_MONSTER;
}

bool has_hull(const edict_t *e)
{
	return e->solid == SOLID_BSP || (e->svflags & SVF_HULL);
}

trace_t clip_entity(edict_t *e, const float *start, const float *mins, const float *maxs, const float *end, contents_t mask)
{
	yq_edict_t *p = proxy_of(e);
	int model = p->s.modelindex;
	contents_t body = body_contents(e);

	if (!has_hull(e))
	{
		p->s.modelindex = 0;
		mask |= CONTENTS_MONSTER; // what the box is made of, on that side
	}

	yq_trace_t t = yq.clip(p, start, mins, maxs, end, static_cast<int>(mask));

	p->s.modelindex = model;

	trace_t r = trace_in(t, e);

	if (!has_hull(e) && (r.contents & CONTENTS_MONSTER))
	{
		r.contents = (r.contents & ~CONTENTS_MONSTER) | body;
	}

	return r;
}

trace_t i_trace(gvec3_cref_t start, gvec3_cptr_t gmins, gvec3_cptr_t gmaxs, gvec3_cref_t end, const edict_t *pass, contents_t mask)
{
	const float *mins = gmins ? &gmins->x : no_size, *maxs = gmaxs ? &gmaxs->x : no_size;
	edict_t *ground = ge->edicts;

	proxies[0].s.modelindex = MODELINDEX_WORLD;

	trace_t best = trace_in(yq.clip(&proxies[0], V(start), mins, maxs, V(end), static_cast<int>(mask)), ground);

	if (best.fraction == 0.0f)
	{
		return best;
	}

	yq_vec3_t lo, hi;
	static yq_edict_t *list[YQ_MAX_EDICTS];

	for (int k = 0; k < 3; k++)
	{
		lo[k] = std::min(V(start)[k], V(end)[k]) + mins[k] - 1.0f;
		hi[k] = std::max(V(start)[k], V(end)[k]) + maxs[k] + 1.0f;
	}

	int n = yq.BoxEdicts(lo, hi, list, YQ_MAX_EDICTS, AREA_SOLID);

	for (int i = 0; i < n && !best.allsolid; i++)
	{
		edict_t *e = real_of(list[i]);

		if (e->solid == SOLID_NOT || e == pass)
		{
			continue;
		}

		if (pass && (e->owner == pass || pass->owner == e))
		{
			continue;
		}

		// a corpse is only hit by what asks for corpses, a projectile by what asks for projectiles...
		if (e->solid != SOLID_BSP)
		{
			if (!(mask & body_contents(e)))
			{
				continue;
			}
		}
		else if ((e->svflags & SVF_PROJECTILE) && !(mask & CONTENTS_PROJECTILE))
		{
			continue;
		}

		trace_t t = clip_entity(e, V(start), mins, maxs, V(end), mask);

		if (t.allsolid || t.startsolid || t.fraction < best.fraction)
		{
			bool startsolid = best.startsolid || t.startsolid;

			best = t;
			best.startsolid = startsolid;
		}
	}

	return best;
}

trace_t i_clip(edict_t *e, gvec3_cref_t start, gvec3_cptr_t gmins, gvec3_cptr_t gmaxs, gvec3_cref_t end, contents_t mask)
{
	const float *mins = gmins ? &gmins->x : no_size, *maxs = gmaxs ? &gmaxs->x : no_size;
	int i = index_of(e);

	if (i)
	{
		edict_out(i); // it may not be linked
	}

	trace_t t = clip_entity(e, V(start), mins, maxs, V(end), mask);

	if (t.fraction == 1.0f && !t.startsolid)
	{
		t.ent = ge->edicts;
	}

	return t;
}

contents_t i_pointcontents(gvec3_cref_t p) { return static_cast<contents_t>(yq.pointcontents(V(p))); }

bool i_inPVS(gvec3_cref_t a, gvec3_cref_t b, bool)
{
	yq_vec3_t x = {a.x, a.y, a.z}, y = {b.x, b.y, b.z};
	return yq.inPVS(x, y);
}

bool i_inPHS(gvec3_cref_t a, gvec3_cref_t b, bool)
{
	yq_vec3_t x = {a.x, a.y, a.z}, y = {b.x, b.y, b.z};
	return yq.inPHS(x, y);
}

size_t i_BoxEdicts(gvec3_cref_t mins, gvec3_cref_t maxs, edict_t **list, size_t maxcount, solidity_area_t area,
	BoxEdictsFilter_t filter, void *data)
{
	std::vector<yq_edict_t *> found(YQ_MAX_EDICTS); // the filter may come back here
	int n = yq.BoxEdicts(V(mins), V(maxs), found.data(), YQ_MAX_EDICTS, area);
	size_t count = 0;

	for (int i = 0; i < n; i++)
	{
		edict_t *e = real_of(found[i]);

		if (filter)
		{
			BoxEdictsResult_t r = filter(e, data);

			if ((r & ~BoxEdictsResult_t::Flags) == BoxEdictsResult_t::Keep)
			{
				if (!maxcount || count < maxcount)
				{
					if (maxcount && list)
					{
						list[count] = e;
					}

					count++;
				}
			}

			if ((r & BoxEdictsResult_t::Flags) == BoxEdictsResult_t::End)
			{
				break;
			}

			continue;
		}

		if (!maxcount)
		{
			count++;
		}
		else if (count < maxcount)
		{
			if (list)
			{
				list[count] = e;
			}

			count++;
		}
	}

	return count;
}

/* ------------------------------------------------------------------ */
/* Messages: held until they are complete, because some change on the way */

struct op_t
{
	enum kind_t { CHAR, BYTE, SHORT, LONG, FLOAT, STRING, POSITION, DIR, ANGLE } kind;
	int i;
	yq_vec3_t v;
	std::string s;
};

std::vector<op_t> *ops;

void op_int(op_t::kind_t k, int i) { ops->push_back({k, i, {}, {}}); }
void op_float(op_t::kind_t k, float f) { ops->push_back({k, 0, {f, 0, 0}, {}}); }
void op_vec(op_t::kind_t k, gvec3_cref_t v) { ops->push_back({k, 0, {v.x, v.y, v.z}, {}}); }

void i_WriteChar(int c) { op_int(op_t::CHAR, c); }
void i_WriteByte(int c) { op_int(op_t::BYTE, c); }
void i_WriteShort(int c) { op_int(op_t::SHORT, c); }
void i_WriteLong(int c) { op_int(op_t::LONG, c); }
void i_WriteFloat(float f) { op_float(op_t::FLOAT, f); }
void i_WriteString(const char *s) { ops->push_back({op_t::STRING, 0, {}, s ? s : ""}); }
void i_WritePosition(gvec3_cref_t p) { op_vec(op_t::POSITION, p); }
void i_WriteDir(gvec3_cref_t p) { op_vec(op_t::DIR, p); }
void i_WriteAngle(float f) { op_float(op_t::ANGLE, f); }
void i_WriteEntity(const edict_t *e) { op_int(op_t::SHORT, e ? index_of(e) : 0); }

void flush_ops()
{
	int svc = (!ops->empty() && ops->front().kind == op_t::BYTE) ? ops->front().i : -1;
	size_t shorts = 0;

	for (op_t &o : *ops)
	{
		switch (o.kind)
		{
			case op_t::CHAR: yq.WriteChar(o.i); break;
			case op_t::BYTE: yq.WriteByte(o.i); break;
			case op_t::SHORT: yq.WriteShort(o.i); shorts++; break;
			case op_t::LONG: yq.WriteLong(o.i); break;
			case op_t::FLOAT: yq.WriteFloat(o.v[0]); break;
			case op_t::STRING:
				if (svc == svc_layout)
				{
					o.s = layout_out(o.s.c_str());
				}

				yq.WriteString(o.s.c_str());
				break;
			case op_t::POSITION: yq.WritePosition(o.v); break;
			case op_t::DIR: yq.WriteDir(o.v); break;
			case op_t::ANGLE: yq.WriteAngle(o.v[0]); break;
		}
	}

	if (svc == svc_inventory)
	{
		for (; shorts < YQ_MAX_ITEMS; shorts++)
		{
			yq.WriteShort(0); // its list of items is shorter than the one that the client reads
		}
	}

	ops->clear();
}

void i_multicast(gvec3_cref_t origin, multicast_t to, bool reliable)
{
	flush_ops();
	yq.multicast(V(origin), static_cast<int>(to) + (reliable ? 3 : 0));
}

/* bots have nobody on the other side */
inline bool nobody(const edict_t *e) { return e && (e->svflags & SVF_BOT); }

void i_unicast(edict_t *e, bool reliable, uint32_t)
{
	if (nobody(e))
	{
		ops->clear();
		return;
	}

	flush_ops();
	yq.unicast(proxy_of(e), reliable);
}

/* ------------------------------------------------------------------ */
/* Text */

void print_to(edict_t *e, int level, const char *text)
{
	int kind = level & 7;

	if (nobody(e) && !(level & PRINT_BROADCAST))
	{
		return;
	}

	if (kind == PRINT_CENTER || kind == PRINT_TYPEWRITER)
	{
		if (level & PRINT_BROADCAST)
		{
			for (int i = 1; i <= num_pclients; i++)
			{
				if (ge->edicts[i].inuse && ge->edicts[i].client && !nobody(&ge->edicts[i]))
				{
					yq.centerprintf(&proxies[i], "%s", text);
				}
			}
		}
		else if (e)
		{
			yq.centerprintf(proxy_of(e), "%s", text);
		}

		return;
	}

	kind = std::min(kind, static_cast<int>(PRINT_CHAT));

	if (level & PRINT_BROADCAST)
	{
		yq.bprintf(kind, "%s", text);
	}
	else
	{
		yq.cprintf(proxy_of(e), kind, "%s", text);
	}
}

void i_Broadcast_Print(print_type_t level, const char *msg) { print_to(nullptr, level | PRINT_BROADCAST, lookup(msg)); }
void i_Client_Print(edict_t *e, print_type_t level, const char *msg) { print_to(e, level, lookup(msg)); }
void i_Center_Print(edict_t *e, const char *msg) { print_to(e, PRINT_CENTER, lookup(msg)); }
void i_Com_Print(const char *msg) { yq.dprintf("%s", msg); }

void i_Loc_Print(edict_t *e, print_type_t level, const char *base, const char **args, size_t num_args)
{
	std::string s = localize(base, args, num_args);
	int kind = level & 7;

	if (kind < PRINT_TYPEWRITER && !s.empty() && s.back() != '\n')
	{
		s += '\n';
	}

	print_to(e, level, s.c_str());
}

void i_Com_Error(const char *msg)
{
	yq.error("%s", msg);
}

/* ------------------------------------------------------------------ */
/* The rest */

void i_sound(edict_t *e, soundchan_t channel, int index, float volume, float attenuation, float timeofs)
{
	if (e && index)
	{
		edict_out(index_of(e)); // where it is now
		yq.sound(proxy_of(e), channel & 0x1f, index, volume, attenuation, timeofs);
	}
}

void i_positioned_sound(gvec3_cref_t origin, edict_t *e, soundchan_t channel, int index, float volume, float attenuation, float timeofs)
{
	if (index)
	{
		yq.positioned_sound(V(origin), e ? proxy_of(e) : proxies, channel & 0x1f, index, volume, attenuation, timeofs);
	}
}

void i_local_sound(edict_t *target, gvec3_cptr_t origin, edict_t *e, soundchan_t channel, int index, float volume, float attenuation,
	float timeofs, uint32_t)
{
	if (origin)
	{
		i_positioned_sound(*origin, e, channel, index, volume, attenuation, timeofs);
	}
	else
	{
		i_sound(e ? e : target, channel, index, volume, attenuation, timeofs);
	}
}

void i_SetAreaPortalState(int portal, bool open) { yq.SetAreaPortalState(portal, open); }
bool i_AreasConnected(int a, int b) { return yq.AreasConnected(a, b); }
void *i_TagMalloc(size_t size, int tag) { return yq.TagMalloc(static_cast<int>(size), tag); }
const char *i_argv(int n) { return yq.argv(n); }
const char *i_args() { return yq.args(); }
void *i_GetExtension(const char *) { return nullptr; }
void i_Bot_Edict(const edict_t *) {}
// only used by the game's own debugging of bots
GoalReturnCode i_Bot_MoveToPoint(const edict_t *, gvec3_cref_t, const float) { return GoalReturnCode::Error; }
GoalReturnCode i_Bot_FollowActor(const edict_t *, const edict_t *) { return GoalReturnCode::Error; }

void i_Draw_Line(gvec3_cref_t, gvec3_cref_t, const rgba_t &, const float, const bool) {}
void i_Draw_Point(gvec3_cref_t, const float, const rgba_t &, const float, const bool) {}
void i_Draw_Bounds(gvec3_cref_t, gvec3_cref_t, const rgba_t &, const float, const bool) {}
void i_Draw_World(gvec3_cref_t, const char *, const rgba_t &, const float, const float, const bool) {}
void i_Draw_Static(gvec3_cref_t, gvec3_cref_t, const char *, const rgba_t &, const float, const float, const bool) {}
void i_Draw_Cylinder(gvec3_cref_t, const float, const float, const rgba_t &, const float, const bool) {}
void i_Draw_Ray(gvec3_cref_t, gvec3_cref_t, const float, const float, const rgba_t &, const float, const bool) {}
void i_Draw_Arrow(gvec3_cref_t, gvec3_cref_t, const float, const rgba_t &, const rgba_t &, const float, const bool) {}
/* Every 45 seconds the game writes the scores for the re-release's online service: not for the client. */
void i_ReportMatchDetails(bool) { ops->clear(); }
uint32_t i_ServerFrame() { return frame_count; }
void i_SendToClipBoard(const char *) {}

size_t i_Info_ValueForKey(const char *s, const char *key, char *buffer, size_t len)
{
	size_t klen = strlen(key);

	if (len)
	{
		buffer[0] = 0;
	}

	while (s && *s)
	{
		s += *s == '\\';

		const char *sep = strchr(s, '\\');

		if (!sep)
		{
			break;
		}

		const char *end = strchr(sep + 1, '\\');
		size_t n = end ? static_cast<size_t>(end - sep - 1) : strlen(sep + 1);

		if (static_cast<size_t>(sep - s) == klen && !strncmp(s, key, klen))
		{
			if (len)
			{
				size_t c = std::min(n, len - 1);

				memcpy(buffer, sep + 1, c);
				buffer[c] = 0;
			}

			return n;
		}

		s = end;
	}

	return 0;
}

bool i_Info_RemoveKey(char *s, const char *key)
{
	size_t klen = strlen(key);

	for (char *p = s; p && *p;)
	{
		char *k = p + (*p == '\\'), *sep = strchr(k, '\\');

		if (!sep)
		{
			break;
		}

		char *end = strchr(sep + 1, '\\');

		if (static_cast<size_t>(sep - k) == klen && !strncmp(k, key, klen))
		{
			if (end)
			{
				memmove(p, end, strlen(end) + 1);
			}
			else
			{
				*p = 0;
			}

			return true;
		}

		p = end;
	}

	return false;
}

bool i_Info_SetValueForKey(char *s, const char *key, const char *value)
{
	if (strpbrk(key, "\\\";") || strpbrk(value, "\\\";"))
	{
		return false;
	}

	i_Info_RemoveKey(s, key);

	if (!value[0])
	{
		return true;
	}

	size_t n = strlen(s);

	if (n + strlen(key) + strlen(value) + 3 > MAX_INFO_STRING)
	{
		return false;
	}

	snprintf(s + n, MAX_INFO_STRING - n, "\\%s\\%s", key, value);

	return true;
}

/* ------------------------------------------------------------------ */
/* Finding the way, and the bots */

#include "rr_nav.inl"
#include "rr_bots.inl"

/* ------------------------------------------------------------------ */
/* The player's moves in the client: the same function as in the game, against the same world, from the exact state
 * that the snapshot was made of (the message rounds it to eighths of a unit). */

struct moment_t { pmove_state_t s; int origin[3]; };

constexpr int MOMENTS = 16;
std::vector<moment_t> *moments; // of each client, the last ones
uint32_t moments_next;
pmove_state_t predicted;
int predicted_client;

void moment_record()
{
	for (int i = 0; i < num_pclients; i++)
	{
		const edict_t *e = &ge->edicts[i + 1];

		if (!e->inuse || !e->client || nobody(e))
		{
			continue;
		}

		moment_t &m = (*moments)[i * MOMENTS + moments_next % MOMENTS];

		m.s = e->client->ps.pmove;
		m.s.origin = e->s.origin;
		m.s.velocity = e->velocity;

		for (int k = 0; k < 3; k++)
		{
			m.origin[k] = static_cast<int>(V(e->s.origin)[k] * 8.0f);
		}
	}

	moments_next++;
}

int rr_predict_begin(int client, const void *state, const int *origin)
{
	const yq_pmove_state_t &in = *static_cast<const yq_pmove_state_t *>(state);

	if (!ge || !proxies || client < 0 || client >= num_pclients || !ge->edicts[client + 1].inuse || !ge->edicts[client + 1].client)
	{
		return 0;
	}

	predicted_client = client;

	for (uint32_t back = 1; back <= MOMENTS && back <= moments_next; back++)
	{
		const moment_t &m = (*moments)[client * MOMENTS + (moments_next - back) % MOMENTS];
		bool same = (m.s.pm_flags & 0x7f) == in.pm_flags;

		for (int k = 0; k < 3; k++)
		{
			same = same && m.origin[k] == origin[k] && short_coord(V(m.s.velocity)[k]) == in.velocity[k];
		}

		if (same)
		{
			predicted = m.s;
			return 1;
		}
	}

	static const pmtype_t types[] = {PM_NORMAL, PM_SPECTATOR, PM_DEAD, PM_GIB, PM_FREEZE};

	predicted = ge->edicts[client + 1].client->ps.pmove;
	predicted.pm_type = types[std::clamp<int>(in.pm_type, 0, 4)];
	predicted.pm_flags = static_cast<pmflags_t>(in.pm_flags);
	predicted.pm_time = in.pm_time * 8;
	predicted.gravity = in.gravity;

	for (int k = 0; k < 3; k++)
	{
		Vm(predicted.origin)[k] = origin[k] * 0.125f;
		Vm(predicted.velocity)[k] = in.velocity[k] * 0.125f;
		Vm(predicted.delta_angles)[k] = in.delta_angles[k] * (360.0f / 65536.0f);
	}

	return 1;
}

trace_t rr_world_clip(gvec3_cref_t start, gvec3_cptr_t mins, gvec3_cptr_t maxs, gvec3_cref_t end, contents_t mask)
{
	return i_clip(ge->edicts, start, mins, maxs, end, mask);
}

usercmd_t cmd_in(const yq_usercmd_t *in);

void rr_predict_step(void *move, int *origin)
{
	yq_pmove_t &out = *static_cast<yq_pmove_t *>(move);
	edict_t *e = &ge->edicts[predicted_client + 1];
	pmove_t pm{};

	pm.s = predicted;
	pm.cmd = cmd_in(&out.cmd);
	pm.player = e;
	pm.trace = i_trace;
	pm.clip = rr_world_clip;
	pm.pointcontents = i_pointcontents;
	pm.viewoffset = e->client->ps.viewoffset;
	pm.mins = e->mins;
	pm.maxs = e->maxs;
	Pmove(&pm);
	predicted = pm.s;

	for (int k = 0; k < 3; k++)
	{
		origin[k] = static_cast<int>(V(pm.s.origin)[k] * 8.0f);
		out.s.velocity[k] = short_coord(V(pm.s.velocity)[k]);
		out.viewangles[k] = V(pm.viewangles)[k];
		out.mins[k] = V(pm.mins)[k];
		out.maxs[k] = V(pm.maxs)[k];
	}

	out.s.pm_flags = static_cast<yq_byte>(pm.s.pm_flags & 0x7f);
	out.viewheight = pm.s.viewheight;
	out.watertype = pm.watertype;
	out.waterlevel = pm.waterlevel;
}

const rr_client_t rr_client = {RR_CLIENT_VERSION, rr_predict_begin, rr_predict_step};

/* ------------------------------------------------------------------ */
/* The weapon and item wheels: the counterpart of yq2/wheel/g_wheel.c */

void wheel_send(edict_t *e, std::string &text)
{
	if (!text.empty())
	{
		yq.WriteByte(svc_stufftext);
		yq.WriteString(text.c_str());
		yq.unicast(proxy_of(e), true);
		text.clear();
	}
}

void wheel_list(edict_t *e, bool powerups)
{
	const auto &inventory = e->client->pers.inventory;
	std::string text = G_Fmt("wl_begin {}\n", powerups ? 1 : 0).data();

	for (item_id_t i = static_cast<item_id_t>(IT_NULL + 1); i < IT_TOTAL; i = static_cast<item_id_t>(i + 1))
	{
		const gitem_t *it = GetItemByIndex(i);
		bool weapon = (it->flags & IF_WEAPON) != 0;

		if (!it->use || !it->icon || (it->flags & IF_KEY) || weapon == powerups)
		{
			continue;
		}

		const gitem_t *ammo = it->ammo ? GetItemByIndex(it->ammo) : nullptr;
		bool on = (i == IT_ITEM_POWER_SCREEN || i == IT_ITEM_POWER_SHIELD) && (e->flags & FL_POWER_ARMOR) &&
			(i == IT_ITEM_POWER_SHIELD || !inventory[IT_ITEM_POWER_SHIELD]);

		if (i == IT_ITEM_FLASHLIGHT)
		{
			on = (e->flags & FL_FLASHLIGHT) != 0;
		}

		text += G_Fmt("wl {} {} {} {} {} {} {}\n", static_cast<int>(i), static_cast<int>(inventory[i]), on ? 1 : 0,
			ammo ? static_cast<int>(ammo->id) : 0, ammo ? static_cast<int>(inventory[ammo->id]) : 0, it->icon,
			(ammo && ammo->icon) ? ammo->icon : "-").data();

		if (text.size() > 1000)
		{
			wheel_send(e, text);
		}
	}

	wheel_send(e, text);

	const gitem_t *held = e->client->newweapon ? e->client->newweapon : e->client->pers.weapon;

	text = G_Fmt("wl_end {}\n", held ? static_cast<int>(held->id) : 0).data();
	wheel_send(e, text);
}

bool wheel_command(edict_t *e)
{
	const char *cmd = yq.argv(0);

	if (!strcmp(cmd, "wheel"))
	{
		if (e->client && !level.intermissiontime)
		{
			wheel_list(e, atoi(yq.argv(1)) != 0);
		}

		return true;
	}

	if (!strcmp(cmd, "wheel_use"))
	{
		int i = atoi(yq.argv(1));

		if (e->client && !level.intermissiontime && i > IT_NULL && i < IT_TOTAL)
		{
			gitem_t *it = GetItemByIndex(static_cast<item_id_t>(i));

			if (it->use && !(it->flags & IF_KEY) && e->client->pers.inventory[i])
			{
				e->client->no_weapon_chains = true;
				it->use(e, it);
			}
		}

		return true;
	}

	return false;
}

/* ------------------------------------------------------------------ */
/* What the server calls */

void x_Init()
{
	cvars_update();
	ge->PreInit();
	cvars_update();
	ge->Init();

	num_pclients = static_cast<int>(game.maxclients);
	free(proxies);
	free(pclients);
	proxies = static_cast<yq_edict_t *>(calloc(YQ_MAX_EDICTS, sizeof(yq_edict_t)));
	pclients = static_cast<yq_gclient_t *>(calloc(num_pclients, sizeof(yq_gclient_t)));

	if (!proxies || !pclients)
	{
		yq.error("out of memory for the server's copy of the entities");
	}

	proxies_clear();
	yqe.edicts = proxies;
	yqe.edict_size = sizeof(yq_edict_t);
	yqe.max_edicts = YQ_MAX_EDICTS;
	yqe.num_edicts = static_cast<int>(ge->num_edicts);
	moments->assign(num_pclients * MOMENTS, moment_t{});
	moments_next = 0;
	bot_min = yq.cvar("bot_minclients", "0", CVAR_ARCHIVE);
	bot_skill = yq.cvar("bot_skill", "2", CVAR_ARCHIVE);
}

void x_Shutdown()
{
	bots_clear();
	nav_unload();
	ge->Shutdown();
	free(proxies);
	free(pclients);
	proxies = nullptr;
	pclients = nullptr;
	yqe.edicts = nullptr;
	yqe.num_edicts = 0;
}

void x_SpawnEntities(const char *mapname, char *entstring, const char *spawnpoint)
{
	surfaces->clear();
	proxies_clear();
	events_sent = false;
	ops->clear();
	nav_unload();
	bots_new_map();
	moments_next = 0;
	cvars_update();
	ge->SpawnEntities(mapname, entstring, spawnpoint);
	leave();
}

void write_file(const char *filename, char *text, size_t size)
{
	FILE *f = fopen(filename, "wb");

	if (!f)
	{
		yq.TagFree(text);
		yq.error("Couldn't open %s for writing", filename);
		return;
	}

	bool ok = fwrite(text, 1, size, f) == size;

	ok = fclose(f) == 0 && ok;
	yq.TagFree(text);

	if (!ok)
	{
		yq.error("Couldn't write %s", filename);
	}
}

std::string read_file(const char *filename)
{
	std::string s;
	FILE *f = fopen(filename, "rb");

	if (!f)
	{
		return s;
	}

	char part[16384];

	for (size_t n; (n = fread(part, 1, sizeof(part), f)) > 0;)
	{
		s.append(part, n);
	}

	fclose(f);

	return s;
}

void load_file(const char *filename, void (*read)(const char *))
{
	std::string s = read_file(filename);

	if (s.empty() || s[0] != '{')
	{
		s.clear();
		s.shrink_to_fit();
		yq.error("%s: not a save of the re-release's game code (saves of the other game code cannot be loaded with it)", filename);
		return;
	}

	read(s.c_str());
}

void x_WriteGame(const char *filename, yq_bool autosave)
{
	size_t size = 0;

	cvars_update();

	char *text = ge->WriteGameJson(autosave, &size);

	write_file(filename, text, size);
}

void x_ReadGame(const char *filename)
{
	cvars_update();
	load_file(filename, ge->ReadGameJson);
	proxies_clear();
}

void x_WriteLevel(const char *filename)
{
	size_t size = 0;

	cvars_update();

	// The server marks the clients as gone (in its copy) before a change of level.
	bool transition = num_pclients > 0 && !proxies[1].inuse;
	char *text = ge->WriteLevelJson(transition, &size);

	write_file(filename, text, size);
}

void x_ReadLevel(const char *filename)
{
	cvars_update();
	proxies_clear();
	nav_unload();
	bots_new_map();
	moments_next = 0;
	load_file(filename, ge->ReadLevelJson);
	leave();
}

yq_bool x_ClientConnect(yq_edict_t *p, char *userinfo)
{
	enter();
	bots_make_room(static_cast<int>(p - proxies));

	bool ok = ge->ClientConnect(real_of(p), userinfo, "", false);

	leave();

	return ok;
}

void x_ClientBegin(yq_edict_t *p)
{
	enter();
	ge->ClientBegin(real_of(p));
	leave();
}

void x_ClientUserinfoChanged(yq_edict_t *p, char *userinfo)
{
	enter();
	ge->ClientUserinfoChanged(real_of(p), userinfo);
	leave();
}

void x_ClientDisconnect(yq_edict_t *p)
{
	enter();
	ge->ClientDisconnect(real_of(p));
	leave();
}

void x_ClientCommand(yq_edict_t *p)
{
	enter();

	if (!wheel_command(real_of(p)))
	{
		ge->ClientCommand(real_of(p));
	}

	leave();
}

usercmd_t cmd_in(const yq_usercmd_t *in)
{
	usercmd_t cmd{};

	cmd.msec = in->msec;
	cmd.buttons = static_cast<button_t>(in->buttons & (BUTTON_ATTACK | BUTTON_USE | BUTTON_ANY));

	if (in->upmove >= 10)
	{
		cmd.buttons |= BUTTON_JUMP;
	}
	else if (in->upmove < 0)
	{
		cmd.buttons |= BUTTON_CROUCH;
	}

	for (int i = 0; i < 3; i++)
	{
		Vm(cmd.angles)[i] = in->angles[i] * (360.0f / 65536.0f);
	}

	cmd.forwardmove = in->forwardmove;
	cmd.sidemove = in->sidemove;
	cmd.server_frame = frame_count;

	return cmd;
}

void x_ClientThink(yq_edict_t *p, yq_usercmd_t *in)
{
	usercmd_t cmd = cmd_in(in);

	enter();
	ge->ClientThink(real_of(p), &cmd);
	leave();
}

void x_RunFrame()
{
	enter();
	frame_count++;
	bots_frame();
	ge->RunFrame(true);
	leave();
	moment_record();
	events_sent = true;
}

void x_ServerCommand()
{
	enter();

	if (!bots_command())
	{
		ge->ServerCommand();
	}

	leave();
}

} // namespace

extern "C" __attribute__((visibility("default"))) yq_export_t *GetGameAPI(yq_import_t *import)
{
	yq = *import;

	// linked in, it is "loaded" again without having been unloaded
	delete cvars;
	delete surfaces;
	delete ops;
	delete moments;
	moments = new std::vector<moment_t>;
	nav_unload();
	bots_clear();
	cvars = new std::unordered_map<std::string, cvar_mirror_t>;
	surfaces = new std::unordered_map<const yq_csurface_t *, csurface_t>;
	ops = new std::vector<op_t>;
	surfaces->reserve(4096);

	rgi = {};
	rgi.tick_rate = 10;
	rgi.frame_time_s = 0.1f;
	rgi.frame_time_ms = 100;
	rgi.Broadcast_Print = i_Broadcast_Print;
	rgi.Com_Print = i_Com_Print;
	rgi.Client_Print = i_Client_Print;
	rgi.Center_Print = i_Center_Print;
	rgi.sound = i_sound;
	rgi.positioned_sound = i_positioned_sound;
	rgi.local_sound = i_local_sound;
	rgi.configstring = i_configstring;
	rgi.get_configstring = i_get_configstring;
	rgi.Com_Error = i_Com_Error;
	rgi.modelindex = i_modelindex;
	rgi.soundindex = i_soundindex;
	rgi.imageindex = i_imageindex;
	rgi.setmodel = i_setmodel;
	rgi.trace = i_trace;
	rgi.clip = i_clip;
	rgi.pointcontents = i_pointcontents;
	rgi.inPVS = i_inPVS;
	rgi.inPHS = i_inPHS;
	rgi.SetAreaPortalState = i_SetAreaPortalState;
	rgi.AreasConnected = i_AreasConnected;
	rgi.linkentity = i_linkentity;
	rgi.unlinkentity = i_unlinkentity;
	rgi.BoxEdicts = i_BoxEdicts;
	rgi.multicast = i_multicast;
	rgi.unicast = i_unicast;
	rgi.WriteChar = i_WriteChar;
	rgi.WriteByte = i_WriteByte;
	rgi.WriteShort = i_WriteShort;
	rgi.WriteLong = i_WriteLong;
	rgi.WriteFloat = i_WriteFloat;
	rgi.WriteString = i_WriteString;
	rgi.WritePosition = i_WritePosition;
	rgi.WriteDir = i_WriteDir;
	rgi.WriteAngle = i_WriteAngle;
	rgi.WriteEntity = i_WriteEntity;
	rgi.TagMalloc = i_TagMalloc;
	rgi.TagFree = yq.TagFree;
	rgi.FreeTags = yq.FreeTags;
	rgi.cvar = i_cvar;
	rgi.cvar_set = i_cvar_set;
	rgi.cvar_forceset = i_cvar_forceset;
	rgi.argc = yq.argc;
	rgi.argv = i_argv;
	rgi.args = i_args;
	rgi.AddCommandString = yq.AddCommandString;
	rgi.DebugGraph = yq.DebugGraph;
	rgi.GetExtension = i_GetExtension;
	rgi.Bot_RegisterEdict = i_Bot_Edict;
	rgi.Bot_UnRegisterEdict = i_Bot_Edict;
	rgi.Bot_MoveToPoint = i_Bot_MoveToPoint;
	rgi.Bot_FollowActor = i_Bot_FollowActor;
	rgi.GetPathToGoal = i_GetPathToGoal;
	rgi.Loc_Print = i_Loc_Print;
	rgi.Draw_Line = i_Draw_Line;
	rgi.Draw_Point = i_Draw_Point;
	rgi.Draw_Circle = i_Draw_Point;
	rgi.Draw_Bounds = i_Draw_Bounds;
	rgi.Draw_Sphere = i_Draw_Point;
	rgi.Draw_OrientedWorldText = i_Draw_World;
	rgi.Draw_StaticWorldText = i_Draw_Static;
	rgi.Draw_Cylinder = i_Draw_Cylinder;
	rgi.Draw_Ray = i_Draw_Ray;
	rgi.Draw_Arrow = i_Draw_Arrow;
	rgi.ReportMatchDetails_Multicast = i_ReportMatchDetails;
	rgi.ServerFrame = i_ServerFrame;
	rgi.SendToClipBoard = i_SendToClipBoard;
	rgi.Info_ValueForKey = i_Info_ValueForKey;
	rgi.Info_RemoveKey = i_Info_RemoveKey;
	rgi.Info_SetValueForKey = i_Info_SetValueForKey;

	ge = GetGameAPI(&rgi);

	yqe = {};
	yqe.apiversion = YQ_API_VERSION;
	yqe.Init = x_Init;
	yqe.Shutdown = x_Shutdown;
	yqe.SpawnEntities = x_SpawnEntities;
	yqe.WriteGame = x_WriteGame;
	yqe.ReadGame = x_ReadGame;
	yqe.WriteLevel = x_WriteLevel;
	yqe.ReadLevel = x_ReadLevel;
	yqe.ClientConnect = x_ClientConnect;
	yqe.ClientBegin = x_ClientBegin;
	yqe.ClientUserinfoChanged = x_ClientUserinfoChanged;
	yqe.ClientDisconnect = x_ClientDisconnect;
	yqe.ClientCommand = x_ClientCommand;
	yqe.ClientThink = x_ClientThink;
	yqe.RunFrame = x_RunFrame;
	yqe.ServerCommand = x_ServerCommand;

	return &yqe;
}

/* For the client in the same program (rr_client.h). */
extern "C" __attribute__((visibility("default"))) const rr_client_t *RRClientAPI(void)
{
	return &rr_client;
}
