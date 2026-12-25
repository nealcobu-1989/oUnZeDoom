/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * =======================================================================
 *
 * Bots for the re-release's deathmatch, team deathmatch and capture the
 * flag. id's game code only has the hooks: what decided for them was in
 * their engine, whose source is not published. These are our own; they
 * walk with the re-release's navigation files (rr_nav.inl) and take
 * their names and looks from its bots/characters.txt. Part of
 * rr_bridge.cpp.
 *
 *   bot_minclients N   fill up with bots to N players (0: none)
 *   bot_skill 0-5      practice, easy, medium, hard, expert, nightmare
 *   sv addbot [name], sv removebot [name | all], sv botlist
 *
 * =======================================================================
 */

struct bot_skill_t
{
	float turn;       // degrees per second
	float error;      // degrees off, at first sight
	float settle;     // seconds until the aim has settled
	float react;      // seconds between seeing and shooting
	float sight;      // degrees to each side
	bool lead, dodge, jump, items;
};

const bot_skill_t BOT_SKILLS[] = {
	{140, 14.0f, 4.0f, 1.20f, 50, false, false, false, false},
	{200, 9.0f, 2.8f, 0.80f, 60, false, true, false, true},
	{280, 6.0f, 2.0f, 0.55f, 70, true, true, false, true},
	{400, 4.0f, 1.4f, 0.35f, 80, true, true, true, true},
	{560, 2.5f, 1.0f, 0.20f, 95, true, true, true, true},
	{900, 1.2f, 0.6f, 0.10f, 120, true, true, true, true},
};

struct bot_weapon_t
{
	item_id_t id;
	float speed;      // of what it throws; 0: instant
	float least, most; // distance
	float worth;
	bool splash, lob;
};

const bot_weapon_t BOT_WEAPONS[] = {
	{IT_WEAPON_BLASTER, 1000, 0, 2000, 1},
	{IT_WEAPON_SHOTGUN, 0, 0, 1200, 20},
	{IT_WEAPON_MACHINEGUN, 0, 0, 1600, 35},
	{IT_WEAPON_ETF_RIFLE, 1150, 0, 1200, 50},
	{IT_WEAPON_GLAUNCHER, 600, 160, 700, 40, true, true},
	{IT_WEAPON_PROXLAUNCHER, 600, 200, 600, 25, true, true},
	{IT_WEAPON_SSHOTGUN, 0, 0, 450, 65},
	{IT_WEAPON_CHAINGUN, 0, 0, 1000, 70},
	{IT_WEAPON_IONRIPPER, 500, 100, 700, 55},
	{IT_WEAPON_HYPERBLASTER, 1000, 0, 900, 65},
	{IT_WEAPON_PLASMABEAM, 0, 0, 700, 75},
	{IT_WEAPON_PHALANX, 725, 130, 1100, 80, true},
	{IT_WEAPON_RLAUNCHER, 650, 130, 1200, 85, true},
	{IT_WEAPON_DISRUPTOR, 1000, 130, 1200, 70, true},
	{IT_WEAPON_RAILGUN, 0, 250, 8192, 90},
	{IT_WEAPON_BFG, 400, 300, 1400, 60, true},
};

struct bot_t
{
	int slot;                 // its entity
	std::string name, skin;
	bool playing;

	vec3_t view;              // pitch, yaw
	vec3_t error;
	std::vector<int> way;
	size_t step;
	gtime_t think_way;        // when to choose again where to go
	gtime_t step_time;        // since when it goes to this place
	int goal_ent, goal_spawn;
	vec3_t goal;
	std::unordered_map<int, gtime_t> avoid; // things that could not be reached, or are taken

	int enemy;
	gtime_t seen_since, seen_last, lost;
	vec3_t enemy_pos;

	float strafe;
	gtime_t strafe_until, jump_next, weapon_next, item_next, wander_until;
	vec3_t wander;
	int stuck;
	bool fire_flip, jumping, running; // for the jump of a way: in the air, or taking its run
	gtime_t jumped;
	vec3_t last_pos, anchor;  // where it was the last time that it got anywhere
	gtime_t anchored;
	gtime_t moved;
};

std::vector<bot_t> *bots;
yq_cvar_t *bot_min, *bot_skill;
gtime_t bot_count_next;
double bots_ms_most, bots_ms_all;
int bots_ms_frames;

struct bot_look_t { std::string name, skin; };
std::vector<bot_look_t> *bot_looks;

inline bool is_bot(const edict_t *e) { return e && e->client && (e->svflags & SVF_BOT); }

void bots_clear()
{
	delete bots;
	delete bot_looks;
	bots = new std::vector<bot_t>;
	bot_looks = nullptr;
	bot_count_next = 0_ms;
}

bool bots_allowed() { return deathmatch->integer && num_pclients > 1; }

/* bots/characters.txt: { fun_name Major  name major  skin female/brianna  dogtag ... } */
void bot_looks_read()
{
	bot_looks = new std::vector<bot_look_t>;

	void *data = nullptr;
	int size = yq.LoadFile("bots/characters.txt", &data);

	if (data)
	{
		std::string text(static_cast<const char *>(data), std::max(size, 0));
		bot_look_t look;
		size_t at = 0;

		yq.FreeFile(data);

		while (at < text.size())
		{
			size_t end = text.find('\n', at);
			std::string line = text.substr(at, end == std::string::npos ? end : end - at);
			size_t a, b;

			at = end == std::string::npos ? text.size() : end + 1;

			if ((a = line.find("//")) != std::string::npos)
			{
				line.resize(a);
			}

			if ((a = line.find_first_not_of(" \t\r\"")) == std::string::npos)
			{
				continue;
			}

			if ((b = line.find_first_of(" \t\r\"", a)) == std::string::npos)
			{
				b = line.size();
			}

			std::string key = line.substr(a, b - a), value;

			if ((a = line.find_first_not_of(" \t\r\"", b)) != std::string::npos)
			{
				value = line.substr(a, line.find_last_not_of(" \t\r\"") - a + 1);
			}

			if (key == "{")
			{
				look = {};
			}
			else if (key == "fun_name")
			{
				look.name = value;
			}
			else if (key == "skin")
			{
				look.skin = value;
			}
			else if (key == "}" && !look.name.empty() && !look.skin.empty())
			{
				bot_looks->push_back(look);
			}
		}
	}

	if (bot_looks->empty())
	{
		*bot_looks = {{"Ada", "female/athena"}, {"Bruno", "male/grunt"}, {"Cleo", "female/venus"}, {"Dante", "male/viper"},
			{"Elsa", "female/ensign"}, {"Fausto", "male/major"}, {"Greta", "female/jezebel"}, {"Hugo", "male/razor"},
			{"Iris", "female/cobalt"}, {"Joel", "male/cipher"}, {"Kira", "female/voodoo"}, {"Leon", "male/sniper"}};
	}
}

int players(bool only_bots)
{
	int n = 0;

	for (int i = 1; i <= num_pclients; i++)
	{
		const edict_t *e = &ge->edicts[i];

		n += e->inuse && e->client && e->client->pers.connected && (!only_bots || is_bot(e));
	}

	return n;
}

/* Into the game: when it is added, and again after every change of map. */
bool bot_join(bot_t &b)
{
	edict_t *e = &ge->edicts[b.slot];
	char info[MAX_INFO_STRING] = {};

	i_Info_SetValueForKey(info, "name", b.name.c_str());
	i_Info_SetValueForKey(info, "skin", b.skin.c_str());
	i_Info_SetValueForKey(info, "hand", "2");
	i_Info_SetValueForKey(info, "fov", "90");

	if (!ge->ClientConnect(e, info, "", true))
	{
		return false;
	}

	ge->ClientBegin(e);

	int slot = b.slot;
	std::string name = b.name, skin = b.skin;

	b = {};
	b.slot = slot;
	b.name = name;
	b.skin = skin;
	b.playing = true;
	b.view = e->client->v_angle;
	b.moved = b.anchored = level.time;
	b.anchor = e->s.origin;
	return true;
}

bool bot_add(const char *name)
{
	if (!bots_allowed())
	{
		yq.dprintf("Bots play deathmatch, in a game for more than one player.\n");
		return false;
	}

	int slot = 0;

	// from the end, away from where people come in; the first is always theirs
	for (int i = num_pclients; i > 1 && !slot; i--)
	{
		const edict_t *e = &ge->edicts[i];

		if (!e->inuse && !(e->client && e->client->pers.connected))
		{
			slot = i;
		}
	}

	if (!slot)
	{
		yq.dprintf("No room for a bot.\n");
		return false;
	}

	if (!bot_looks)
	{
		bot_looks_read();
	}

	std::vector<const bot_look_t *> free;

	for (const auto &l : *bot_looks)
	{
		bool used = false;

		for (const auto &b : *bots)
		{
			used = used || b.name == l.name;
		}

		if (name && name[0] ? !Q_strcasecmp(name, l.name.c_str()) : !used)
		{
			free.push_back(&l);
		}
	}

	const bot_look_t &look = free.empty() ? (*bot_looks)[irandom(static_cast<int>(bot_looks->size()))]
		: *free[irandom(static_cast<int>(free.size()))];
	bot_t b{};

	b.slot = slot;
	b.name = (name && name[0]) ? name : look.name;
	b.skin = look.skin;

	if (!bot_join(b))
	{
		return false;
	}

	bots->push_back(b);
	return true;
}

void bot_leave(size_t i)
{
	edict_t *e = &ge->edicts[(*bots)[i].slot];

	if (e->inuse && e->client)
	{
		ge->ClientDisconnect(e);
	}

	bots->erase(bots->begin() + i);
}

bool bots_command()
{
	const char *cmd = yq.argv(1);

	if (!Q_strcasecmp(cmd, "addbot"))
	{
		if (bot_add(yq.argv(2)) && bot_min->value)
		{
			yq.cvar_set("bot_minclients", std::to_string(std::max(static_cast<int>(bot_min->value), players(false))).c_str());
		}

		return true;
	}

	if (!Q_strcasecmp(cmd, "removebot"))
	{
		for (size_t i = bots->size(); i-- > 0;)
		{
			if (!yq.argv(2)[0] || !Q_strcasecmp(yq.argv(2), (*bots)[i].name.c_str()) || !Q_strcasecmp(yq.argv(2), "all"))
			{
				bot_leave(i);

				if (Q_strcasecmp(yq.argv(2), "all"))
				{
					break;
				}
			}
		}

		if (bot_min->value > players(false))
		{
			yq.cvar_set("bot_minclients", std::to_string(players(false)).c_str());
		}

		return true;
	}

	if (!Q_strcasecmp(cmd, "botlist"))
	{
		yq.dprintf("Bots: %.2f ms a frame, %.2f at most\n", bots_ms_all / std::max(bots_ms_frames, 1), bots_ms_most);
		bots_ms_all = bots_ms_most = 0;
		bots_ms_frames = 0;

		for (const auto &b : *bots)
		{
			const edict_t *e = &ge->edicts[b.slot];

			yq.dprintf("%-16s score %3d health %4d at %5d %5d %5d, stuck %d, %s, %s\n", b.name.c_str(), e->client->resp.score, e->health,
				static_cast<int>(e->s.origin.x), static_cast<int>(e->s.origin.y), static_cast<int>(e->s.origin.z), b.stuck,
				e->client->pers.weapon ? e->client->pers.weapon->use_name : "nothing",
				b.enemy ? "fighting" : b.goal_ent ? ge->edicts[b.goal_ent].classname : b.way.empty() ? "lost" : "walking");
		}

		return true;
	}

	return false;
}

/* ------------------------------------------------------------------ */
/* Where to go */

vec3_t bot_eye(const edict_t *e) { return e->s.origin + vec3_t{0, 0, static_cast<float>(e->viewheight)}; }

bool bot_friend(const edict_t *a, const edict_t *b)
{
	return G_TeamplayEnabled() && a->client->resp.ctf_team == b->client->resp.ctf_team;
}

float bot_wants(const bot_t &b, const edict_t *e, const edict_t *thing, const bot_skill_t &skill)
{
	const gitem_t *it = thing->item;
	const auto &have = e->client->pers.inventory;

	if (it->id == IT_FLAG1 || it->id == IT_FLAG2)
	{
		item_id_t mine = e->client->resp.ctf_team == CTF_TEAM1 ? IT_FLAG1 : IT_FLAG2, theirs = mine == IT_FLAG1 ? IT_FLAG2 : IT_FLAG1;

		if (it->id == theirs)
		{
			return have[theirs] ? 0.0f : 4000.0f;
		}

		// ours: to bring theirs to it, or if it was dropped
		return have[theirs] || thing->spawnflags.has(SPAWNFLAG_ITEM_DROPPED | SPAWNFLAG_ITEM_DROPPED_PLAYER) ? 9000.0f : 0.0f;
	}

	if (it->flags & IF_WEAPON)
	{
		for (const auto &w : BOT_WEAPONS)
		{
			if (w.id == it->id)
			{
				return have[it->id] ? (g_dm_weapons_stay->integer ? 0.0f : 60.0f) : 300.0f + w.worth * 8;
			}
		}

		return 100.0f;
	}

	if (it->flags & IF_AMMO)
	{
		for (const auto &w : BOT_WEAPONS)
		{
			const gitem_t *gun = GetItemByIndex(w.id);

			if (gun->ammo == it->id && have[w.id])
			{
				int most = e->client->pers.max_ammo[it->tag];

				return most > 0 ? 350.0f * std::max(0.0f, 1.0f - static_cast<float>(have[it->id]) / most) : 0.0f;
			}
		}

		return 40.0f;
	}

	if (it->id >= IT_HEALTH_SMALL && it->id <= IT_HEALTH_MEGA)
	{
		if (it->id == IT_HEALTH_MEGA)
		{
			return skill.items ? 1000.0f : 300.0f;
		}

		return e->health < 100 ? (100 - e->health) * (it->id == IT_HEALTH_SMALL ? 3.0f : 12.0f) : it->id == IT_HEALTH_SMALL ? 20.0f : 0.0f;
	}

	if (it->flags & IF_ARMOR)
	{
		return it->id == IT_ARMOR_BODY ? 900.0f : it->id == IT_ARMOR_COMBAT ? 600.0f : it->id == IT_ARMOR_JACKET ? 350.0f : 60.0f;
	}

	if (it->flags & (IF_POWERUP | IF_TECH))
	{
		return skill.items ? 1500.0f : 200.0f;
	}

	return 0.0f;
}

bool bot_way_to(bot_t &b, int node, const vec3_t &goal)
{
	if (nav->cost[node] == INFINITY)
	{
		return false;
	}

	b.way = nav_way(node);
	b.goal = goal;
	b.step = 0;
	b.jumping = b.running = false;
	b.step_time = level.time;

	// not back to the place that was just left
	if (b.way.size() > 1)
	{
		vec3_t at = ge->edicts[b.slot].s.origin, a = nav->nodes[b.way[0]].pos, c = nav->nodes[b.way[1]].pos;
		const nav_link_t *l = nav_link_between(b.way[0], b.way[1]);

		if (l && l->type == LINK_WALK && (at - a).dot(c - a) > 0 && fabsf(at.z - 24 - a.z) < 40)
		{
			b.step = 1;
		}
	}

	return true;
}

void bot_choose(bot_t &b, const edict_t *e, const bot_skill_t &skill)
{
	nav_asker_t who{nullptr, true};
	int start = nav_closest(e->s.origin, who);

	b.think_way = level.time + random_time(4_sec, 7_sec);
	b.way.clear();
	b.goal_ent = 0;

	if (start < 0)
	{
		b.think_way = level.time + 1_sec;
		return;
	}

	nav_search(start, -1, who);

	float best = 0;
	int best_node = -1, best_ent = 0;
	vec3_t best_pos;

	for (uint32_t i = 1; i < ge->num_edicts; i++)
	{
		const edict_t *t = &ge->edicts[i];

		if (!t->inuse || !t->item || t->solid != SOLID_TRIGGER || (t->svflags & SVF_NOCLIENT))
		{
			continue;
		}

		auto avoid = b.avoid.find(i);

		if (avoid != b.avoid.end() && avoid->second > level.time)
		{
			continue;
		}

		float want = bot_wants(b, e, t, skill);

		if (want <= 0)
		{
			continue;
		}

		auto known = nav->things.find(i);

		if (known == nav->things.end() || known->second.first != t->s.origin)
		{
			known = nav->things.insert_or_assign(i, std::make_pair(t->s.origin, nav_closest(t->s.origin + vec3_t{0, 0, 16}, who))).first;
		}

		int node = known->second.second;

		if (node < 0 || nav->cost[node] == INFINITY)
		{
			continue;
		}

		want /= nav->cost[node] + 250.0f;

		if (want > best)
		{
			best = want;
			best_node = node;
			best_ent = i;
			best_pos = t->s.origin;
		}
	}

	// after somebody: the last place where the enemy was, if there is nothing much better to do
	if (b.enemy && b.lost > level.time && best < 1.2f && e->health > 40)
	{
		int node = nav_closest(b.enemy_pos, who);

		if (node >= 0 && bot_way_to(b, node, b.enemy_pos))
		{
			b.think_way = level.time + 2_sec;
			return;
		}
	}

	if (best_node >= 0 && bot_way_to(b, best_node, best_pos))
	{
		b.goal_ent = best_ent;
		b.goal_spawn = ge->edicts[best_ent].spawn_count;
		return;
	}

	// anywhere
	for (int tries = 0; tries < 20; tries++)
	{
		int node = irandom(static_cast<int>(nav->nodes.size()));

		if (nav->cost[node] > 300 && bot_way_to(b, node, nav->nodes[node].pos + vec3_t{0, 0, 24}))
		{
			return;
		}
	}
}

/* ------------------------------------------------------------------ */
/* Who to shoot */

bool bot_sees(const edict_t *e, const edict_t *o)
{
	vec3_t eye = bot_eye(e);
	const contents_t mask = MASK_OPAQUE;

	return i_inPVS(eye, o->s.origin, true) &&
		(i_trace(eye, nullptr, nullptr, bot_eye(o), e, mask).fraction == 1.0f || i_trace(eye, nullptr, nullptr, o->s.origin, e, mask).fraction == 1.0f);
}

void bot_look_around(bot_t &b, edict_t *e, const bot_skill_t &skill)
{
	int best = 0;
	float best_dist = 4000;
	vec3_t forward;

	AngleVectors(b.view, forward, nullptr, nullptr);

	for (int i = 1; i <= num_pclients; i++)
	{
		const edict_t *o = &ge->edicts[i];

		if (i == b.slot || !o->inuse || !o->client || !o->client->pers.spawned || o->health <= 0 || o->solid == SOLID_NOT ||
			o->client->resp.spectator || (o->flags & FL_NOTARGET) || bot_friend(e, o))
		{
			continue;
		}

		vec3_t d = o->s.origin - e->s.origin;
		float dist = d.length();
		bool known = i == b.enemy && b.lost > level.time;
		bool angry = e->client->last_attacker_time + 1_sec > level.time && e->client->last_attacker_time > 0_ms;

		if (o->client->invisible_time > level.time && dist > 200)
		{
			continue;
		}

		if (!known && !angry && dist > 250 && forward.dot(d.normalized()) < cosf(DEG2RAD(skill.sight)))
		{
			continue;
		}

		dist *= known ? 0.7f : 1.0f; // it does not change its mind so easily

		if (dist < best_dist && bot_sees(e, o))
		{
			best_dist = dist;
			best = i;
		}
	}

	if (!best)
	{
		return;
	}

	if (best != b.enemy || b.seen_last + 2_sec < level.time)
	{
		b.seen_since = level.time;
		b.error = {crandom() * skill.error, crandom() * skill.error * 1.5f, 0};
	}

	b.enemy = best;
	b.seen_last = level.time;
	b.lost = level.time + 6_sec;
	b.enemy_pos = ge->edicts[best].s.origin;
}

const bot_weapon_t *bot_weapon(const edict_t *e, item_id_t id)
{
	for (const auto &w : BOT_WEAPONS)
	{
		if (w.id == id)
		{
			return &w;
		}
	}

	return nullptr;
}

void bot_choose_weapon(bot_t &b, edict_t *e, float dist)
{
	const auto &have = e->client->pers.inventory;
	const bot_weapon_t *best = nullptr;
	float worth = 0;

	if (b.weapon_next > level.time)
	{
		return;
	}

	for (const auto &w : BOT_WEAPONS)
	{
		const gitem_t *it = GetItemByIndex(w.id);

		if (!have[w.id] || (it->ammo && have[it->ammo] < std::max(it->quantity, 1)))
		{
			continue;
		}

		float v = w.worth;

		if (dist < w.least || dist > w.most)
		{
			v *= 0.2f;
		}

		if (w.splash && e->waterlevel >= WATER_WAIST)
		{
			v *= 0.5f;
		}

		if (e->client->pers.weapon && e->client->pers.weapon->id == w.id)
		{
			v *= 1.25f;
		}

		if (v > worth)
		{
			worth = v;
			best = &w;
		}
	}

	if (best && (!e->client->pers.weapon || e->client->pers.weapon->id != best->id) && !e->client->newweapon)
	{
		ge->Bot_SetWeapon(e, best->id, false);
		b.weapon_next = level.time + 2_sec;
	}
}

/* ------------------------------------------------------------------ */
/* One frame */

float bot_turn(float from, float to, float most)
{
	float d = remainderf(to - from, 360.0f);

	return from + std::clamp(d, -most, most);
}

/* is there a floor to step on, that does not burn? */
bool bot_safe(const edict_t *e, const vec3_t &dir)
{
	vec3_t to = e->s.origin + dir * 56.0f;
	trace_t t = i_trace(e->s.origin, &e->mins, &e->maxs, to, e, MASK_PLAYERSOLID);

	if (t.fraction < 0.5f)
	{
		return false;
	}

	trace_t down = i_trace(t.endpos, &e->mins, &e->maxs, t.endpos - vec3_t{0, 0, 80}, e, MASK_PLAYERSOLID | CONTENTS_LAVA | CONTENTS_SLIME);

	if (down.fraction == 1.0f || (down.contents & (CONTENTS_LAVA | CONTENTS_SLIME)))
	{
		return false;
	}

	// nor a place from which the next step is into it
	vec3_t far = e->s.origin + dir * 96.0f;

	return i_trace(e->s.origin, nullptr, nullptr, far, e, MASK_SOLID).fraction < 1.0f ||
		!(i_trace(far, nullptr, nullptr, far - vec3_t{0, 0, 256}, e, MASK_SOLID | CONTENTS_LAVA | CONTENTS_SLIME).contents & (CONTENTS_LAVA | CONTENTS_SLIME));
}

struct bot_move_t { vec3_t to; bool jump, crouch, wait, swim, ladder, slow, leap; vec3_t from, dir; };

bool bot_floor(const edict_t *e, const vec3_t &p)
{
	trace_t t = i_trace(p, &PLAYER_MINS, &PLAYER_MAXS, p - vec3_t{0, 0, 24}, e, MASK_PLAYERSOLID);

	return !t.startsolid && t.fraction < 1.0f;
}

/* would a jump that way end on a floor? */
bool bot_lands(const edict_t *e, const vec3_t &dir)
{
	for (float far : {110.0f, 170.0f, 230.0f})
	{
		vec3_t to = e->s.origin + dir * far;

		if (i_trace(e->s.origin, nullptr, nullptr, to, e, MASK_SOLID).fraction < 1.0f)
		{
			return true;
		}

		trace_t t = i_trace(to, nullptr, nullptr, to - vec3_t{0, 0, 120}, e, MASK_SOLID | CONTENTS_LAVA | CONTENTS_SLIME);

		if (t.fraction == 1.0f || (t.contents & (CONTENTS_LAVA | CONTENTS_SLIME)))
		{
			return false;
		}
	}

	return true;
}

/* lava or slime at the next step: what a push or its own speed can take it into */
bool bot_burns(const edict_t *e, const vec3_t &dir)
{
	for (float far : {28.0f, 52.0f})
	{
		vec3_t to = e->s.origin + dir * far;

		if (i_trace(e->s.origin, nullptr, nullptr, to, e, MASK_SOLID).fraction < 1.0f)
		{
			return false;
		}

		if (i_trace(to, nullptr, nullptr, to - vec3_t{0, 0, 256}, e, MASK_SOLID | CONTENTS_LAVA | CONTENTS_SLIME).contents & (CONTENTS_LAVA | CONTENTS_SLIME))
		{
			return true;
		}
	}

	return false;
}

/* The place to walk to now; false when there is none. */
bool bot_follow(bot_t &b, edict_t *e, bot_move_t &m)
{
	while (true)
	{
		if (b.step > b.way.size() || b.way.empty())
		{
			return false;
		}

		bool last = b.step == b.way.size();
		vec3_t to = last ? b.goal : nav->nodes[b.way[b.step]].pos + vec3_t{0, 0, 24};
		vec3_t d = to - e->s.origin;
		float flat = sqrtf(d.x * d.x + d.y * d.y);
		const nav_link_t *l = (b.step > 0 && !last) ? nav_link_between(b.way[b.step - 1], b.way[b.step]) : nullptr;
		const nav_traversal_t *t = (l && l->traversal >= 0) ? &nav->traversals[l->traversal] : nullptr;
		float near = last ? 20.0f : std::clamp(static_cast<float>(nav->nodes[b.way[b.step]].radius), 16.0f, 28.0f);

		if (flat < near && fabsf(d.z) < (e->waterlevel >= WATER_WAIST ? 40.0f : 56.0f))
		{
			b.step++;
			b.step_time = level.time;
			b.jumping = b.running = false;

			if (last)
			{
				b.way.clear();
				return false;
			}

			continue;
		}

		m.to = to;
		m.swim = e->waterlevel >= WATER_WAIST;

		// along the line between the two places, which was drawn to be safe, and not straight from wherever it is
		if (l && (l->type == LINK_WALK || l->type == LINK_CROUCH))
		{
			vec3_t from = nav->nodes[b.way[b.step - 1]].pos + vec3_t{0, 0, 24}, line = to - from;

			line.z = 0;

			float length = line.length();

			if (length > 48.0f)
			{
				line *= 1.0f / length;

				vec3_t done = e->s.origin - from;
				float along = std::clamp(done.x * line.x + done.y * line.y, 0.0f, length);
				float off = fabsf(done.x * line.y - done.y * line.x), ahead = std::min(along + (off > 24.0f ? 24.0f : 64.0f), length);

				m.to = from + (to - from) * (ahead / length);
			}
		}

		if (!last && (nav->nodes[b.way[b.step]].flags & NODE_CROUCH))
		{
			m.crouch = true;
		}

		if (!l)
		{
			return true;
		}

		switch (l->type)
		{
			case LINK_CROUCH:
				m.crouch = true;
				break;
			case LINK_LONG_JUMP: case LINK_MANUAL_LONG: case LINK_BARRIER: case LINK_MANUAL_BARRIER: case LINK_PIVOT:
			{
				if (!t)
				{
					m.jump = d.z > 18.0f && flat < 90.0f;
					break;
				}

				vec3_t start = t->start + vec3_t{0, 0, 24}, end = t->end + vec3_t{0, 0, 24}, dir = end - start, from = e->s.origin - start;

				dir.z = from.z = 0;

				float gap = dir.length();

				dir.normalize();

				if (b.jumping)
				{
					if (e->groundentity && level.time - b.jumped > 250_ms)
					{
						if ((e->s.origin - end).length() > 64.0f)
						{
							// short of it: from here there may be another way
							b.way.clear();
							b.think_way = 0_ms;
							return false;
						}
					}

					m.to = end;
					break;
				}

				if (!e->groundentity)
				{
					m.to = start;
					break;
				}

				// from behind, in line, and running if it is far
				float along = from.dot(dir), side = fabsf(from.x * dir.y - from.y * dir.x);
				vec3_t behind = start - dir * 56.0f;
				bool room = !nav_burns(start, behind) && bot_floor(e, behind);

				if (gap > 90.0f && room && !b.running)
				{
					vec3_t to_it = behind - e->s.origin;

					to_it.z = 0;
					m.to = behind;

					if (to_it.length() < 24.0f)
					{
						b.running = true;
					}
					else
					{
						m.slow = to_it.length() < 60.0f;
						break;
					}
				}

				// moving across it, it would land beside the other end
				float across = fabsf(e->velocity.x * dir.y - e->velocity.y * dir.x);

				if (side > 20.0f || along > 12.0f || (across > 70.0f && along > -20.0f))
				{
					b.running = false;
					m.to = start;

					if (from.length() < 24.0f)
					{
						m.to = room ? behind : start - dir * 8.0f;
						m.slow = true;
					}
					break;
				}

				m.to = end;
				m.leap = true;
				m.from = start;
				m.dir = dir;
				break;
			}
			case LINK_LADDER:
				m.ladder = true;
				break;
			case LINK_ELEVATOR: case LINK_TRAIN:
			{
				const edict_t *lift = l->edict >= 0 ? nav->edicts[l->edict].ent : nullptr;

				if (lift && e->groundentity == lift)
				{
					// up with it; off when it is there
					m.wait = d.z > 24.0f;
					m.to = m.wait ? (lift->absmin + lift->absmax) * 0.5f : to;
				}
				else if (lift && d.z > 24.0f)
				{
					m.to = (lift->absmin + lift->absmax) * 0.5f;

					if (lift->absmax.z > e->absmin.z + 24.0f)
					{
						// it is up there: wait where it was called from, not under it
						vec3_t from = nav->nodes[b.way[b.step - 1]].pos + vec3_t{0, 0, 24}, away = from - e->s.origin;

						m.to = from;
						m.wait = sqrtf(away.x * away.x + away.y * away.y) < 32.0f;
					}
				}
				break;
			}
			default:
				break;
		}

		return true;
	}
}

void bot_think(bot_t &b)
{
	edict_t *e = &ge->edicts[b.slot];
	const bot_skill_t &skill = BOT_SKILLS[std::clamp(static_cast<int>(bot_skill->value), 0, 5)];
	const float frame = rgi.frame_time_s;
	button_t buttons = BUTTON_NONE;
	bot_move_t m{};
	bool moving = false, fighting = false;
	vec3_t look = b.view;

	if (level.intermissiontime || e->client->awaiting_respawn)
	{
		// the people decide when to go on
	}
	else if (e->deadflag)
	{
		b.fire_flip = !b.fire_flip;
		b.way.clear();
		b.think_way = 0_ms;
		b.enemy = 0;
		b.avoid.clear();
		b.moved = level.time;

		if (b.fire_flip && level.time > e->client->respawn_time + 500_ms)
		{
			buttons |= BUTTON_ATTACK;
		}
	}
	else
	{
		bool map = nav_get() != nullptr;

		if ((e->s.origin - b.last_pos).length() > 200) // it has just appeared somewhere else
		{
			b.way.clear();
			b.think_way = 0_ms;
			b.view = e->client->v_angle;
			look = b.view;
		}

		bot_look_around(b, e, skill);

		const edict_t *o = b.enemy ? &ge->edicts[b.enemy] : nullptr;

		if (o && (!o->inuse || !o->client || o->health <= 0 || b.lost < level.time))
		{
			b.enemy = 0;
			o = nullptr;
		}

		fighting = o && b.seen_last == level.time;

		// the thing it wanted: taken?
		if (b.goal_ent)
		{
			const edict_t *t = &ge->edicts[b.goal_ent];

			if (!t->inuse || t->spawn_count != b.goal_spawn || t->solid != SOLID_TRIGGER)
			{
				b.goal_ent = 0;
				b.think_way = 0_ms;
			}
			else if (b.way.empty())
			{
				b.avoid[b.goal_ent] = level.time + 10_sec; // there, and it did not get it
				b.think_way = 0_ms;
			}
		}

		if (map && (b.way.empty() ? b.think_way < level.time + 3_sec : b.think_way < level.time) && (e->groundentity || e->waterlevel))
		{
			bot_choose(b, e, skill);
		}

		moving = map && bot_follow(b, e, m);

		// stuck: open what is in the way, jump, and then try another one
		if ((e->s.origin - b.last_pos).length() > 6 || m.wait || !moving)
		{
			b.moved = level.time;
		}

		if (moving && !m.leap && !b.running && level.time - b.moved > 600_ms)
		{
			m.jump = irandom(3) == 0;
		}

		if ((e->s.origin - b.anchor).length() > 72.0f || fighting)
		{
			b.anchor = e->s.origin;
			b.anchored = level.time;
		}

		bool nowhere = level.time - b.anchored > 9_sec; // waiting for a lift that does not come, or running in circles

		if (nowhere)
		{
			b.anchored = level.time;
		}

		if (moving && (nowhere || level.time - b.moved > 1500_ms || level.time - b.step_time > (m.wait || m.ladder ? 12_sec : 6_sec)))
		{
			if (b.step > 0 && b.step < b.way.size())
			{
				const nav_link_t *l = nav_link_between(b.way[b.step - 1], b.way[b.step]);

				if (l)
				{
					if (l->edict >= 0 && nav->edicts[l->edict].ent && nav->edicts[l->edict].ent->inuse && irandom(2) == 0)
					{
						ge->Bot_TriggerEdict(e, nav->edicts[l->edict].ent);
					}

					const_cast<nav_link_t *>(l)->blocked_until = static_cast<int>(frame_count) + (nowhere ? 900 : 150);
				}
			}
			else if (b.goal_ent)
			{
				b.avoid[b.goal_ent] = level.time + 20_sec;
			}

			b.way.clear();
			b.think_way = 0_ms;
			b.moved = level.time;
			b.stuck++;
			b.wander_until = 0_ms;
			moving = false;
		}

		// no way to anywhere from here: walk about until there is one
		if (!moving && !fighting)
		{
			if (b.wander_until < level.time || !bot_safe(e, b.wander))
			{
				for (int tries = 0; tries < 8; tries++)
				{
					float yaw = frandom(0, 2 * PIf);

					b.wander = {cosf(yaw), sinf(yaw), 0};

					if (bot_safe(e, b.wander))
					{
						break;
					}
				}

				b.wander_until = level.time + random_time(500_ms, 2_sec);
			}

			m = {};
			m.to = e->s.origin + b.wander * 100.0f;
			m.jump = irandom(20) == 0;
			moving = true;
		}

		b.last_pos = e->s.origin;

		if (fighting)
		{
			vec3_t eye = bot_eye(e), at = o->s.origin;
			float dist = (at - eye).length();

			bot_choose_weapon(b, e, dist);

			const bot_weapon_t *w = e->client->pers.weapon ? bot_weapon(e, e->client->pers.weapon->id) : nullptr;
			float speed = w ? w->speed : 0;

			if (speed && skill.lead)
			{
				vec3_t ahead = o->velocity * std::min(dist / speed, 1.0f);

				if (!o->groundentity)
				{
					ahead.z -= 0.5f * level.gravity * powf(std::min(dist / speed, 1.0f), 2.0f) * (o->waterlevel ? 0.0f : 1.0f);
				}

				trace_t t = i_trace(at, &o->mins, &o->maxs, at + ahead, o, MASK_SOLID);

				at = t.startsolid ? at : t.endpos;
			}

			if (w && w->splash && !w->lob && o->groundentity && e->s.origin.z > o->s.origin.z - 24)
			{
				vec3_t feet = at + vec3_t{0, 0, o->mins.z + 4};

				if (i_trace(eye, nullptr, nullptr, feet, e, MASK_SOLID).fraction == 1.0f)
				{
					at = feet;
				}
			}
			else if (i_trace(eye, nullptr, nullptr, at, e, MASK_SOLID).fraction < 1.0f)
			{
				at = bot_eye(o);
			}

			look = vectoangles(at - eye);

			if (w && w->lob)
			{
				look.x -= std::min(dist * 0.02f, 18.0f);
			}

			// the longer it looks, the better it aims
			float known = (level.time - b.seen_since).seconds();
			float off = std::max(0.15f, 1.0f - known / skill.settle);

			look += b.error * off;

			if (irandom(8) == 0)
			{
				b.error = {crandom() * skill.error, crandom() * skill.error * 1.5f, 0};
			}

			float wide = dist < 200 ? 14.0f : 6.0f + off * 4.0f;
			bool on = fabsf(remainderf(look.y - b.view.y, 360)) < wide && fabsf(remainderf(look.x - b.view.x, 360)) < wide;

			if (on && known > skill.react && w && !(w->splash && dist < 110))
			{
				vec3_t forward;

				AngleVectors(b.view, forward, nullptr, nullptr);

				// not into a wall in its own face, nor through a friend
				trace_t t = i_trace(eye, nullptr, nullptr, eye + forward * std::min(dist, 2000.0f), e, MASK_PROJECTILE);
				bool good = t.ent && t.ent->client && !bot_friend(e, t.ent);

				if (good || (t.fraction * std::min(dist, 2000.0f) > (w->splash ? 130.0f : 48.0f) && !(t.ent && t.ent->client)))
				{
					buttons |= BUTTON_ATTACK;
				}
			}

			if (skill.items && b.item_next < level.time)
			{
				const auto &have = e->client->pers.inventory;

				b.item_next = level.time + 1_sec;

				for (item_id_t i : {IT_ITEM_QUAD, IT_ITEM_DOUBLE, IT_ITEM_QUADFIRE, IT_ITEM_INVULNERABILITY, IT_ITEM_SPHERE_HUNTER,
					IT_ITEM_SPHERE_DEFENDER, IT_ITEM_SPHERE_VENGEANCE, IT_ITEM_INVISIBILITY})
				{
					if (have[i])
					{
						ge->Bot_UseItem(e, i);
						b.item_next = level.time + 8_sec;
						break;
					}
				}
			}

			// what it walks to is worth more than dancing only if it is close or needed
			bool going = moving && (m.jump || m.leap || b.running || b.jumping || m.ladder || m.wait || m.swim || !e->groundentity || (b.goal_ent && e->health < 50));

			if (!going && skill.dodge)
			{
				vec3_t to_him = o->s.origin - e->s.origin, right;

				to_him.z = 0;
				to_him.normalize();
				right = {to_him.y, -to_him.x, 0};

				if (b.strafe_until < level.time || !bot_safe(e, right * b.strafe))
				{
					b.strafe = b.strafe > 0 ? -1.0f : 1.0f;
					b.strafe_until = level.time + random_time(400_ms, 1400_ms);
				}

				float best = w && w->splash ? 450.0f : w && w->id == IT_WEAPON_RAILGUN ? 700.0f : 250.0f;
				vec3_t dir = right * b.strafe + to_him * (dist > best + 100 ? 0.8f : dist < best - 100 ? -0.6f : 0.0f);

				dir.normalize();

				if (!bot_safe(e, dir))
				{
					dir = bot_safe(e, right * b.strafe) ? right * b.strafe : vec3_t{};
				}

				if (dir)
				{
					m = {};
					m.to = e->s.origin + dir * 100.0f;
					moving = true;

					if (skill.jump && e->groundentity && b.jump_next < level.time && bot_lands(e, dir))
					{
						m.jump = true;
						b.jump_next = level.time + random_time(1500_ms, 5_sec);
					}
				}
				else
				{
					moving = false;
				}

				b.moved = level.time; // it is not stuck, it fights
				b.step_time = level.time;
			}
		}
		else if (moving)
		{
			look = vectoangles(m.to - e->s.origin);
			look.x = (m.swim || m.ladder) ? look.x : 0;
		}
	}

	// its own speed is taking it into the lava: against it
	if (e->groundentity && !e->deadflag && !m.jump && !m.leap && !b.jumping)
	{
		vec3_t speed = e->velocity;

		speed.z = 0;

		if (speed.length() > 60.0f && bot_burns(e, speed.normalized()))
		{
			vec3_t dir = m.to - e->s.origin;

			dir.z = 0;

			if (!moving || bot_burns(e, dir.normalized()) || dir.dot(speed) > 0.7f * dir.length() * speed.length())
			{
				m = {};
				m.to = e->s.origin - speed.normalized() * 60.0f;
				moving = true;
			}
		}
	}

	// In steps, as a person's machine would send them.
	const int steps = 4;

	for (int i = 0; i < steps; i++)
	{
		usercmd_t cmd{};
		float part = frame / steps;

		b.view.y = bot_turn(b.view.y, look.y, (fighting ? skill.turn : 360.0f) * part);
		b.view.x = bot_turn(b.view.x, remainderf(look.x, 360), (fighting ? skill.turn * 0.7f : 240.0f) * part);
		b.view.x = std::clamp(remainderf(b.view.x, 360), -85.0f, 85.0f);
		b.view.z = 0;

		cmd.msec = static_cast<byte>(rgi.frame_time_ms / steps);
		cmd.buttons = buttons;
		cmd.server_frame = frame_count;

		// the game adds delta_angles, which it changes when somebody appears or is turned around
		for (int k = 0; k < 3; k++)
		{
			Vm(cmd.angles)[k] = V(b.view)[k] - V(e->client->ps.pmove.delta_angles)[k];
		}

		if (moving && !m.wait)
		{
			vec3_t d = m.to - e->s.origin;
			float yaw = atan2f(d.y, d.x) - DEG2RAD(b.view.y), flat = sqrtf(d.x * d.x + d.y * d.y);
			float speed = m.slow ? 120.0f : flat > 24 || m.jump ? 300.0f : 160.0f;

			if (flat > 4)
			{
				cmd.forwardmove = cosf(yaw) * speed;
				cmd.sidemove = -sinf(yaw) * speed;
			}

			if (m.leap && !b.jumping)
			{
				vec3_t from = e->s.origin - m.from;

				if (from.x * m.dir.x + from.y * m.dir.y > -10.0f)
				{
					cmd.buttons |= BUTTON_JUMP;
					b.jumping = true;
					b.jumped = level.time;
				}
			}
			else if (m.jump && i > 0)
			{
				cmd.buttons |= BUTTON_JUMP;
			}
			else if (m.crouch)
			{
				cmd.buttons |= BUTTON_CROUCH;
			}

			if (m.swim || m.ladder)
			{
				if (d.z > 12)
				{
					cmd.buttons |= BUTTON_JUMP;
				}
				else if (d.z < -12)
				{
					cmd.buttons |= BUTTON_CROUCH;
				}
			}
		}
		else if (e->waterlevel == WATER_UNDER && !e->deadflag)
		{
			cmd.buttons |= BUTTON_JUMP; // for air
		}

		ge->ClientThink(e, &cmd);

		if (!e->inuse || !e->client->pers.connected)
		{
			return;
		}
	}
}

/* Before every frame of the game. */
void bots_frame()
{
	if (!bots_allowed())
	{
		return;
	}

	int people = 0;

	for (int i = 1; i <= num_pclients; i++)
	{
		people += ge->edicts[i].inuse && ge->edicts[i].client && ge->edicts[i].client->pers.spawned && !is_bot(&ge->edicts[i]);
	}

	if (!people)
	{
		return; // nobody has come in yet
	}

	for (auto &b : *bots)
	{
		if (!b.playing)
		{
			bot_join(b); // another map
		}
	}

	if (bot_count_next < level.time || bot_count_next > level.time + 2_sec)
	{
		int want = std::min(static_cast<int>(bot_min->value), num_pclients), now = players(false);

		bot_count_next = level.time + 1_sec;

		if (now < want)
		{
			bot_add(nullptr);
		}
		else if (now > want && want > 0 && !bots->empty())
		{
			bot_leave(bots->size() - 1);
		}
	}

	double began = now_ms();

	for (auto &b : *bots)
	{
		if (b.playing && ge->edicts[b.slot].inuse)
		{
			bot_think(b);
		}
	}

	began = now_ms() - began;
	bots_ms_most = std::max(bots_ms_most, began);
	bots_ms_all += began;
	bots_ms_frames++;
}

/* A person comes in where a bot was. */
void bots_make_room(int slot)
{
	for (size_t i = 0; i < bots->size(); i++)
	{
		if ((*bots)[i].slot == slot)
		{
			bot_leave(i);
			return;
		}
	}
}

void bots_new_map()
{
	bot_count_next = 0_ms;

	for (auto &b : *bots)
	{
		b.playing = false;
	}
}
