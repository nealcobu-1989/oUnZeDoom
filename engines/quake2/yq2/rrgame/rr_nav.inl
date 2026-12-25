/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * =======================================================================
 *
 * The re-release's navigation files (bots/navigation/<map>.nav): what
 * its compass, its monsters and its bots find their way with. The file
 * format is the one described by Paril in nav.c of Q2PRO's
 * rerelease-game branch; the search is our own. Part of rr_bridge.cpp.
 *
 * A map without a file (most of the community's) gets a coarse network
 * of its own, walked out from its starts and items, for the compass and
 * the bots; its monsters go without, as in the original.
 *
 * =======================================================================
 */

enum
{
	NODE_TELEPORTER = 1, NODE_PUSHER = 2, NODE_ELEVATOR = 4, NODE_LADDER = 8, NODE_UNDERWATER = 16, NODE_HAZARD = 32,
	NODE_FLOOR = 64, NODE_SOLID = 128, NODE_NO_MONSTERS = 256, NODE_CROUCH = 512, NODE_NO_POI = 1024, NODE_LIQUID = 2048,
	NODE_DOORS = 4096, NODE_DISABLED = 8192,
	NODE_CONDITIONAL = NODE_HAZARD | NODE_FLOOR | NODE_SOLID | NODE_LIQUID | NODE_DOORS
};

enum
{
	LINK_WALK, LINK_LONG_JUMP, LINK_TELEPORT, LINK_LEDGE, LINK_PUSHER, LINK_BARRIER, LINK_ELEVATOR, LINK_TRAIN,
	LINK_MANUAL_LONG, LINK_CROUCH, LINK_LADDER, LINK_MANUAL_BARRIER, LINK_PIVOT, LINK_ROCKET
};

struct nav_node_t { vec3_t pos; uint16_t flags; int16_t radius; int first, count; int checked; bool closed; };
struct nav_link_t { int target; uint8_t type, flags; int traversal; int edict; int blocked_until; };
struct nav_traversal_t { vec3_t funnel, start, end, ladder; };
struct nav_edict_t { int link, model; edict_t *ent; };

struct nav_t
{
	bool loaded = false, made = false; // made: by us, not from a file
	float heuristic = 1.0f;
	std::vector<nav_node_t> nodes;
	std::vector<nav_link_t> links;
	std::vector<nav_traversal_t> traversals;
	std::vector<nav_edict_t> edicts;
	std::vector<float> cost;
	std::vector<int> from;
	std::unordered_map<int, std::pair<vec3_t, int>> things; // the place next to each item, for the bots
	std::string map;
} *nav;

struct nav_reader_t
{
	const byte *p, *end;
	bool ok = true;

	template<typename T> T get()
	{
		T v{};

		if (static_cast<size_t>(end - p) < sizeof(T))
		{
			ok = false;
			return v;
		}

		memcpy(&v, p, sizeof(T));
		p += sizeof(T);
		return v;
	}

	vec3_t vec()
	{
		float x = get<float>(), y = get<float>(), z = get<float>();
		return {x, y, z};
	}
};

void nav_unload()
{
	delete nav;
	nav = nullptr;
}

bool nav_read(nav_t &n, const byte *data, int size)
{
	nav_reader_t r{data, data + size};

	if (r.get<uint32_t>() != 0x3356414e) // "NAV3"
	{
		return false;
	}

	int version = r.get<int32_t>(), nodes = r.get<int32_t>(), links = r.get<int32_t>(), traversals = r.get<int32_t>();

	n.heuristic = r.get<float>();

	if (version < 1 || version > 6 || nodes <= 0 || nodes > 32767 || links < 0 || links > 32767 || traversals < 0 || traversals > 32767)
	{
		return false;
	}

	n.nodes.resize(nodes);
	n.links.resize(links);
	n.traversals.resize(traversals);

	for (auto &o : n.nodes)
	{
		o.flags = r.get<uint16_t>();
		o.count = r.get<int16_t>();
		o.first = r.get<int16_t>();
		o.radius = r.get<int16_t>();
		o.checked = -1;
		o.closed = (o.flags & NODE_DISABLED) != 0;

		if (o.count < 0 || o.first < 0 || o.first + o.count > links)
		{
			return false;
		}
	}

	for (auto &o : n.nodes)
	{
		o.pos = r.vec();
	}

	for (auto &l : n.links)
	{
		l.target = r.get<int16_t>();
		l.type = r.get<uint8_t>();
		l.flags = r.get<uint8_t>();
		l.traversal = r.get<int16_t>();
		l.edict = -1;
		l.blocked_until = 0;

		if (l.target < 0 || l.target >= nodes || l.traversal >= traversals)
		{
			return false;
		}
	}

	for (auto &t : n.traversals)
	{
		t.funnel = r.vec();
		t.start = r.vec();
		t.end = r.vec();
		t.ladder = (version >= 4) ? r.vec() : vec3_t{};
	}

	int edicts = r.get<int32_t>();

	if (edicts < 0 || edicts > 32767)
	{
		return false;
	}

	for (int i = 0; i < edicts && r.ok; i++)
	{
		nav_edict_t e{};

		e.link = r.get<int16_t>();
		e.model = (version >= 2) ? r.get<int32_t>() : 0;
		r.vec();
		r.vec();

		if (e.link < 0 || e.link >= links)
		{
			return false;
		}

		n.links[e.link].edict = i;
		n.edicts.push_back(e);
	}

	return r.ok;
}

const contents_t NAV_SIGHT = CONTENTS_SOLID | CONTENTS_WINDOW | CONTENTS_PLAYERCLIP;

/* Walks the map in steps from where players and items are. */
struct nav_maker_t
{
	nav_t &n;
	std::unordered_map<uint64_t, std::vector<int>> grid;
	std::vector<std::vector<nav_link_t>> out;
	std::vector<int> open;

	static constexpr float STEP = 64.0f;
	static constexpr size_t MOST = 3000;

	static uint64_t key(const vec3_t &p)
	{
		auto c = [](float f) { return static_cast<uint64_t>(static_cast<int64_t>(floorf(f / STEP)) & 0xfffff); };
		return c(p.x) | (c(p.y) << 20) | (c(p.z) << 40);
	}

	int near(const vec3_t &p, float reach)
	{
		int best = -1;
		float dist = reach;

		for (int x = -1; x <= 1; x++)
		{
			for (int y = -1; y <= 1; y++)
			{
				for (int z = -1; z <= 1; z++)
				{
					auto it = grid.find(key(p + vec3_t{x * STEP, y * STEP, z * STEP}));

					if (it == grid.end())
					{
						continue;
					}

					for (int i : it->second)
					{
						vec3_t d = n.nodes[i].pos - p;

						if (fabsf(d.z) < 24.0f && d.length() < dist)
						{
							dist = d.length();
							best = i;
						}
					}
				}
			}
		}

		return best;
	}

	int add(const vec3_t &p, bool water)
	{
		nav_node_t o{};

		o.pos = p;
		o.radius = 32;
		o.flags = water ? NODE_UNDERWATER : 0;
		o.checked = -1;
		n.nodes.push_back(o);
		out.emplace_back();

		int i = static_cast<int>(n.nodes.size()) - 1;

		grid[key(p)].push_back(i);
		open.push_back(i);
		return i;
	}

	static bool swim(const vec3_t &p) { return (i_pointcontents(p) & CONTENTS_WATER) != 0; }

	/* down to the floor; false over lava, slime or nothing */
	static bool settle(vec3_t &p, float depth)
	{
		if (swim(p))
		{
			return true;
		}

		trace_t t = i_trace(p, &PLAYER_MINS, &PLAYER_MAXS, p - vec3_t{0, 0, depth}, nullptr, MASK_PLAYERSOLID & ~CONTENTS_PLAYER & ~CONTENTS_MONSTER);

		if (t.startsolid || t.fraction == 1.0f || t.plane.normal.z < 0.7f)
		{
			return !t.startsolid && swim(t.endpos);
		}

		p = t.endpos;
		return !(i_pointcontents(p - vec3_t{0, 0, 20}) & (CONTENTS_LAVA | CONTENTS_SLIME));
	}

	void link(int a, int b, int type)
	{
		if (a != b)
		{
			nav_link_t l{};

			l.target = b;
			l.type = type;
			l.flags = 3;
			l.traversal = -1;
			l.edict = -1;
			out[a].push_back(l);
		}
	}

	void grow(int i)
	{
		const contents_t mask = MASK_PLAYERSOLID & ~CONTENTS_PLAYER & ~CONTENTS_MONSTER;
		vec3_t at = n.nodes[i].pos;
		bool water = (n.nodes[i].flags & NODE_UNDERWATER) != 0;

		for (int d = 0; d < (water ? 10 : 8); d++)
		{
			vec3_t dir{};

			if (d < 8)
			{
				dir = {cosf(d * PIf / 4), sinf(d * PIf / 4), 0};
			}
			else
			{
				dir.z = d == 8 ? 1.0f : -1.0f;
			}

			for (int up = 0; up < 2; up++)
			{
				// a step, or a jump
				float height = (d >= 8) ? 0.0f : up ? 52.0f : 18.0f;
				trace_t rise = i_trace(at, &PLAYER_MINS, &PLAYER_MAXS, at + vec3_t{0, 0, height}, nullptr, mask);
				vec3_t top = rise.endpos;
				trace_t t = i_trace(top, &PLAYER_MINS, &PLAYER_MAXS, top + dir * STEP, nullptr, mask);

				if (t.startsolid || (t.fraction < 1.0f && !(t.ent && t.ent->solid == SOLID_BSP && t.ent != ge->edicts)))
				{
					continue; // a wall; doors and lifts are let through
				}

				vec3_t p = top + dir * STEP;

				if (!settle(p, height + 256.0f))
				{
					break;
				}

				float rose = p.z - at.z;
				int type = rose > 24.0f && !water ? LINK_BARRIER : rose < -24.0f && !water ? LINK_LEDGE : LINK_WALK;
				int to = near(p, STEP * 0.7f);

				if (to < 0)
				{
					if (n.nodes.size() >= MOST)
					{
						return;
					}

					to = add(p, swim(p));
				}

				link(i, to, type);
				break;
			}
		}
	}

	void run()
	{
		for (uint32_t i = 1; i < ge->num_edicts; i++)
		{
			edict_t *e = &ge->edicts[i];

			if (!e->inuse || !e->classname)
			{
				continue;
			}

			bool start = !strncmp(e->classname, "info_player", 11) || !strcmp(e->classname, "misc_teleporter_dest");

			if (!start && !e->item)
			{
				continue;
			}

			vec3_t p = e->s.origin + vec3_t{0, 0, start ? 10.0f : 9.0f};

			if (settle(p, 256.0f) && near(p, STEP * 0.7f) < 0)
			{
				add(p, swim(p));

				while (!open.empty() && n.nodes.size() < MOST)
				{
					int o = open.back();

					open.pop_back();
					grow(o);
				}
			}
		}

		// teleporters
		for (uint32_t i = 1; i < ge->num_edicts; i++)
		{
			edict_t *e = &ge->edicts[i];

			if (e->inuse && e->classname && e->target && (!strcmp(e->classname, "misc_teleporter") || !strcmp(e->classname, "trigger_teleport")))
			{
				edict_t *to = G_FindByString<&edict_t::targetname>(nullptr, e->target);
				vec3_t p = e->solid == SOLID_BSP || e->solid == SOLID_TRIGGER ? (e->absmin + e->absmax) * 0.5f : e->s.origin;
				int a = near(p + vec3_t{0, 0, 24}, 120.0f), b = to ? near(to->s.origin + vec3_t{0, 0, 24}, 120.0f) : -1;

				if (a >= 0 && b >= 0)
				{
					link(a, b, LINK_TELEPORT);
				}
			}
		}

		for (size_t i = 0; i < n.nodes.size(); i++)
		{
			n.nodes[i].pos.z -= 24; // on the floor, as in the files
			n.nodes[i].first = static_cast<int>(n.links.size());
			n.nodes[i].count = static_cast<int>(out[i].size());
			n.links.insert(n.links.end(), out[i].begin(), out[i].end());
		}
	}
};

/* On first use in a map: by then its entities are all there. */
nav_t *nav_get()
{
	if (nav && nav->map == level.mapname)
	{
		return nav->loaded ? nav : nullptr;
	}

	double began = now_ms();

	nav_unload();
	nav = new nav_t;
	nav->map = level.mapname;

	void *data = nullptr;
	std::string name = std::string("bots/navigation/") + level.mapname + ".nav";
	int size = yq.LoadFile(name.c_str(), &data);

	if (data)
	{
		nav->loaded = size > 0 && nav_read(*nav, static_cast<const byte *>(data), size);
		yq.FreeFile(data);

		if (!nav->loaded)
		{
			yq.dprintf("%s: not a navigation file that we can read\n", name.c_str());
		}
	}

	if (!nav->loaded)
	{
		std::string map = nav->map;

		*nav = nav_t{};
		nav->map = map;
		nav_maker_t maker{*nav};
		maker.run();
		nav->made = true;
		nav->loaded = nav->nodes.size() > 1;
	}

	for (auto &e : nav->edicts)
	{
		for (uint32_t i = 1; i < ge->num_edicts && !e.ent; i++)
		{
			edict_t *o = &ge->edicts[i];

			if (o->inuse && o->s.modelindex == e.model && o->solid == SOLID_BSP)
			{
				e.ent = o;
			}
		}
	}

	nav->cost.resize(nav->nodes.size());
	nav->from.resize(nav->nodes.size());
	yq.dprintf("Navigation: %d places, %d ways, %.0f ms%s\n", static_cast<int>(nav->nodes.size()), static_cast<int>(nav->links.size()), now_ms() - began,
		nav->made ? " (the map has no file; made here)" : "");
	return nav->loaded ? nav : nullptr;
}

/* Places that depend on what happens in the map: lifts that are away, doors, flooded or burning floors. */
bool nav_closed(nav_node_t &o)
{
	if (!(o.flags & NODE_CONDITIONAL) || (o.flags & NODE_DISABLED))
	{
		return o.closed;
	}

	int now = static_cast<int>(frame_count);

	if (o.checked >= 0 && now >= o.checked && now - o.checked < 5)
	{
		return o.closed;
	}

	o.checked = now;
	o.closed = false;

	vec3_t mins = PLAYER_MINS, maxs = {16, 16, (o.flags & NODE_CROUCH) ? 4.0f : 32.0f}, at = o.pos + vec3_t{0, 0, 24};

	if ((o.flags & NODE_SOLID) && i_trace(at, &mins, &maxs, at, nullptr, MASK_SOLID).startsolid)
	{
		o.closed = true;
	}
	else if ((o.flags & NODE_LIQUID) && !i_trace(at, &mins, &maxs, at, nullptr, MASK_WATER).startsolid)
	{
		o.closed = true;
	}
	else if ((o.flags & NODE_HAZARD) && i_trace(at, &mins, &maxs, at, nullptr, CONTENTS_SLIME | CONTENTS_LAVA).startsolid)
	{
		o.closed = true;
	}
	else if (o.flags & NODE_FLOOR)
	{
		vec3_t lo = {-16, -16, 0}, hi = {16, 16, 0};

		o.closed = i_trace(at, &lo, &hi, at - vec3_t{0, 0, 96}, nullptr, MASK_SOLID).fraction == 1.0f;
	}

	if (!o.closed && (o.flags & NODE_DOORS))
	{
		for (int i = o.first; i < o.first + o.count && !o.closed; i++)
		{
			int e = nav->links[i].edict;
			const edict_t *door = e >= 0 ? nav->edicts[e].ent : nullptr;

			o.closed = door && door->inuse && (door->svflags & SVF_DOOR) && (door->flags & FL_LOCKED);
		}
	}

	return o.closed;
}

/* Who asks: a monster, with what it can do, or somebody who can do everything (the compass, a bot). */
struct nav_asker_t
{
	const PathRequest *request; // null for a bot
	bool all;
};

bool nav_node_ok(nav_node_t &o, const nav_asker_t &who)
{
	if (o.flags & NODE_DISABLED)
	{
		return false;
	}

	if (who.all)
	{
		// the compass also shows the way through a door that is still closed
		return who.request ? !(o.flags & NODE_NO_POI) : !nav_closed(o);
	}

	if (o.flags & (NODE_NO_MONSTERS | NODE_CROUCH | NODE_LADDER | NODE_PUSHER | NODE_TELEPORTER))
	{
		return false;
	}

	PathFlags medium = who.request->pathFlags & (PathFlags::Walk | PathFlags::Water);

	if ((o.flags & NODE_UNDERWATER) ? medium == PathFlags::Walk : medium == PathFlags::Water)
	{
		return false;
	}

	if ((o.flags & NODE_ELEVATOR) && !(who.request->pathFlags & PathFlags::Elevator))
	{
		return false;
	}

	return !nav_closed(o);
}

bool nav_link_ok(const nav_node_t &o, const nav_link_t &l, const nav_asker_t &who)
{
	nav_node_t &to = nav->nodes[l.target];

	if (who.all)
	{
		if (!who.request && (l.type == LINK_ROCKET || l.blocked_until > static_cast<int>(frame_count)))
		{
			return false;
		}

		return nav_node_ok(to, who);
	}

	const PathRequest &r = *who.request;

	switch (l.type)
	{
		case LINK_WALK:
			break;
		case LINK_LEDGE:
			if (!(r.pathFlags & PathFlags::WalkOffLedge) ||
				(r.traversals.dropHeight > 0.0f && to.pos.z < o.pos.z - r.traversals.dropHeight))
			{
				return false;
			}
			break;
		case LINK_BARRIER:
			if (!(r.pathFlags & PathFlags::BarrierJump) ||
				(r.traversals.jumpHeight > 0.0f && to.pos.z > o.pos.z + r.traversals.jumpHeight))
			{
				return false;
			}
			break;
		case LINK_LONG_JUMP:
			if (!(r.pathFlags & PathFlags::LongJump))
			{
				return false;
			}
			break;
		case LINK_ELEVATOR:
			if (!(r.pathFlags & PathFlags::Elevator))
			{
				return false;
			}
			break;
		default:
			return false;
	}

	if (l.edict >= 0 && l.type != LINK_ELEVATOR)
	{
		return false;
	}

	return nav_node_ok(to, who);
}

/* Is there lava, slime or a deep hole on the straight line between two places? */
bool nav_burns(const vec3_t &p, const vec3_t &q)
{
	vec3_t d = q - p;
	int steps = static_cast<int>(sqrtf(d.x * d.x + d.y * d.y) / 32.0f);

	for (int i = 1; i < steps; i++)
	{
		vec3_t at = p + d * (static_cast<float>(i) / steps);
		trace_t t = i_trace(at, nullptr, nullptr, at - vec3_t{0, 0, 160}, nullptr, MASK_SOLID | CONTENTS_LAVA | CONTENTS_SLIME | CONTENTS_WATER);

		if (t.fraction == 1.0f || (t.contents & (CONTENTS_LAVA | CONTENTS_SLIME)))
		{
			return true;
		}
	}

	return false;
}

int nav_closest(const vec3_t &p, const nav_asker_t &who)
{
	float low = 64, high = 64, radius = 512;

	if (who.request)
	{
		const auto &s = who.request->nodeSearch;

		low = s.minHeight > 0 ? s.minHeight : low;
		high = s.maxHeight > 0 ? s.maxHeight : high;
		radius = s.radius > 0 ? s.radius : radius;
	}
	else
	{
		low = high = 192;
	}

	std::vector<std::pair<float, int>> found;

	for (size_t i = 0; i < nav->nodes.size(); i++)
	{
		nav_node_t &o = nav->nodes[i];
		vec3_t d = o.pos - p;

		if (d.z < -low || d.z > high || (!who.all && !nav_node_ok(o, who)) || (o.flags & NODE_DISABLED))
		{
			continue;
		}

		float flat = sqrtf(d.x * d.x + d.y * d.y);

		if (flat <= radius)
		{
			found.emplace_back(flat + fabsf(d.z), static_cast<int>(i));
		}
	}

	std::sort(found.begin(), found.end());

	for (size_t i = 0; i < found.size() && i < 24; i++)
	{
		vec3_t to = nav->nodes[found[i].second].pos + vec3_t{0, 0, 32};

		if (i_trace(p, nullptr, nullptr, to, nullptr, NAV_SIGHT).fraction == 1.0f && (who.request || !nav_burns(p, to)))
		{
			return found[i].second;
		}
	}

	return -1;
}

/* From a place to another, or (goal -1) to all of them: nav->cost and nav->from. */
bool nav_search(int start, int goal, const nav_asker_t &who)
{
	std::vector<std::pair<float, int>> heap; // the smallest on top

	std::fill(nav->cost.begin(), nav->cost.end(), INFINITY);
	nav->cost[start] = 0;
	nav->from[start] = -1;
	heap.emplace_back(0.0f, start);

	while (!heap.empty())
	{
		std::pop_heap(heap.begin(), heap.end(), std::greater<>{});

		auto [total, at] = heap.back();

		heap.pop_back();

		if (at == goal)
		{
			return true;
		}

		const nav_node_t &o = nav->nodes[at];
		float guess = goal >= 0 ? (nav->nodes[goal].pos - o.pos).length() * nav->heuristic : 0;

		if (total > nav->cost[at] + guess + 0.5f)
		{
			continue; // an older entry
		}

		for (int i = o.first; i < o.first + o.count; i++)
		{
			const nav_link_t &l = nav->links[i];

			if (!nav_link_ok(o, l, who))
			{
				continue;
			}

			const vec3_t &p = nav->nodes[l.target].pos;
			float c = nav->cost[at] + (l.type == LINK_TELEPORT ? 1.0f : (p - o.pos).length());

			if (l.type == LINK_ELEVATOR || l.type == LINK_TRAIN)
			{
				c += 300;
			}
			else if (!who.request && l.traversal >= 0)
			{
				c += 250; // a jump can go wrong
			}

			if (c < nav->cost[l.target])
			{
				nav->cost[l.target] = c;
				nav->from[l.target] = at;
				heap.emplace_back(c + (goal >= 0 ? (nav->nodes[goal].pos - p).length() * nav->heuristic : 0), l.target);
				std::push_heap(heap.begin(), heap.end(), std::greater<>{});
			}
		}
	}

	return false;
}

std::vector<int> nav_way(int goal)
{
	std::vector<int> way;

	for (int i = goal; i >= 0 && way.size() <= nav->nodes.size(); i = nav->from[i])
	{
		way.push_back(i);
	}

	std::reverse(way.begin(), way.end());
	return way;
}

const nav_link_t *nav_link_between(int a, int b)
{
	const nav_node_t &o = nav->nodes[a];

	for (int i = o.first; i < o.first + o.count; i++)
	{
		if (nav->links[i].target == b)
		{
			return &nav->links[i];
		}
	}

	return nullptr;
}

PathLinkType nav_link_type(int type)
{
	switch (type)
	{
		case LINK_LEDGE: return PathLinkType::WalkOffLedge;
		case LINK_LONG_JUMP: case LINK_MANUAL_LONG: return PathLinkType::LongJump;
		case LINK_BARRIER: case LINK_MANUAL_BARRIER: return PathLinkType::BarrierJump;
		case LINK_ELEVATOR: return PathLinkType::Elevator;
		default: return PathLinkType::Walk;
	}
}

bool i_GetPathToGoal(const PathRequest &r, PathInfo &info)
{
	nav_asker_t who{&r, r.nodeSearch.ignoreNodeFlags};

	auto done = [&](PathReturnCode code) { info.returnCode = code; return code < PathReturnCode::StartPathErrors; };
	auto point = [&](const vec3_t &p)
	{
		if (r.pathPoints.array && info.numPathPoints < r.pathPoints.count)
		{
			r.pathPoints.array[info.numPathPoints] = p;
		}

		info.numPathPoints++;
	};

	info = {};

	if (!nav_get() || (nav->made && !who.all))
	{
		return done(PathReturnCode::NoNavAvailable);
	}

	if (!(r.pathFlags & (PathFlags::Walk | PathFlags::Water)))
	{
		return done(PathReturnCode::MissingWalkOrSwimFlag);
	}

	if (!who.all)
	{
		if (i_pointcontents(r.start) & MASK_SOLID)
		{
			return done(PathReturnCode::InvalidStart);
		}

		if (i_pointcontents(r.goal) & MASK_SOLID)
		{
			return done(PathReturnCode::InvalidGoal);
		}
	}

	int start = nav_closest(r.start, who);

	if (start < 0)
	{
		return done(PathReturnCode::NoStartNode);
	}

	int goal = nav_closest(r.goal, who);

	if (goal < 0)
	{
		return done(PathReturnCode::NoGoalNode);
	}

	if (start == goal || (nav->nodes[goal].pos - r.start).length() <= r.moveDist)
	{
		point(r.goal);
		info.pathDistSqr = (r.goal - r.start).lengthSquared();
		info.firstMovePoint = info.secondMovePoint = r.goal;
		return done(PathReturnCode::ReachedGoal);
	}

	if (!nav_search(start, goal, who))
	{
		return done(PathReturnCode::NoPathFound);
	}

	std::vector<int> way = nav_way(goal);

	info.pathDistSqr = nav->cost[goal] * nav->cost[goal];

	if (who.all)
	{
		const float close = 64.0f;

		if ((nav->nodes[way[0]].pos - r.start).length() > close)
		{
			point(r.start);
		}

		for (size_t i = 0; i < way.size(); i++)
		{
			// one of our own networks has many more places than the compass can show
			if (!nav->made || i % 2 == 0)
			{
				point(nav->nodes[way[i]].pos);
			}
		}

		if ((nav->nodes[goal].pos - r.goal).length() > close)
		{
			point(r.goal);
		}

		return done(PathReturnCode::RawPathFound);
	}

	const nav_link_t *l = nav_link_between(way[0], way[1]);
	const nav_node_t &a = nav->nodes[way[0]], &b = nav->nodes[way[1]];
	size_t first = 0;
	vec3_t d = r.start - a.pos;

	if (l->type == LINK_WALK || l->type == LINK_CROUCH)
	{
		// at the first place already, or past it
		bool there = sqrtf(d.x * d.x + d.y * d.y) <= a.radius && fabsf(d.z) <= 64.0f;
		vec3_t ahead = b.pos - a.pos;

		if (there || d.dot(ahead) > 0)
		{
			first = 1;
		}
	}

	if (l->traversal >= 0 && !first)
	{
		info.firstMovePoint = nav->traversals[l->traversal].start;
		info.secondMovePoint = nav->traversals[l->traversal].end;
		info.pathLinkType = nav_link_type(l->type);
		return done(PathReturnCode::TraversalPending);
	}

	info.firstMovePoint = nav->nodes[way[first]].pos;
	info.secondMovePoint = first + 1 < way.size() ? nav->nodes[way[first + 1]].pos : vec3_t(r.goal);
	return done(PathReturnCode::InProgress);
}
