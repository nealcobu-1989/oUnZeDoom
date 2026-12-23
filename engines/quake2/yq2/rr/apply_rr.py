#!/usr/bin/env python3
# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# apply_rr.py YQ2_DIR - Quake II re-release features that Yamagi Quake II Remaster (pinned commit, see ../../pins.sh)
# does not have yet, written as plain changes to its game and client code (no Switch-only code, so they can go
# upstream as they are). The game logic is ported from id Software's re-release game source (Copyright (c) ZeniMax
# Media Inc., GPL-2.0) through its C port q2pro-rerelease-dll (Andrey Nazarov, GPL-2.0); the health bar drawing
# from Q2PRO's client (Andrey Nazarov, GPL-2.0). Each change replaces one exact piece of text and is marked "RRFEAT",
# so running it again changes nothing. Copies this folder's new files into the tree. Prints ALL_OK last.
# Cinematic subtitles (cl_subtitles.c) are our own code.
import os
import shutil
import sys

ROOT = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
fails = 0


def read(path):
    with open(os.path.join(ROOT, path), encoding='utf-8', newline='') as f:
        return f.read()


def write(path, s):
    with open(os.path.join(ROOT, path), 'w', encoding='utf-8', newline='') as f:
        f.write(s)


def rep(path, old, new, tag):
    global fails
    s = read(path)
    if tag in s:
        return
    if s.count(old) != 1:
        print(f'FAIL {path}: {tag} ({s.count(old)} matches)')
        fails += 1
        return
    write(path, s.replace(old, new))
    print(f'ok   {path}: {tag}')


def rep_span(path, start, end, new, tag):
    """Replaces the text from START up to and including END (each found once)."""
    global fails
    s = read(path)
    if tag in s:
        return
    a = s.find(start)
    if a < 0 or s.count(start) != 1:
        print(f'FAIL {path}: {tag} (start: {s.count(start)} matches)')
        fails += 1
        return
    b = s.find(end, a)
    if b < 0:
        print(f'FAIL {path}: {tag} (end not found)')
        fails += 1
        return
    write(path, s[:a] + new + s[b + len(end):])
    print(f'ok   {path}: {tag}')


def copy(name, dest):
    shutil.copyfile(os.path.join(HERE, name), os.path.join(ROOT, dest))
    print(f'ok   {dest}: copied')


# ------------------------------------------------------------------------------------------------ new files

# target_healthbar, func_eye, info_world_text, target_poi and the info_landmark transitions.
copy('g_rr_entities.c', 'src/game/g_rr_entities.c')
rep('CMakeLists.txt', '\t${GAME_SRC_DIR}/g_target.c\n',
    '\t${GAME_SRC_DIR}/g_target.c\n\t# RRFEAT build\n\t${GAME_SRC_DIR}/g_rr_entities.c\n', 'RRFEAT build')
s = read('Makefile')
if 'g_rr_entities' not in s:
    write('Makefile', s.replace('\tsrc/game/g_target.o \\\n', '\tsrc/game/g_target.o \\\n\tsrc/game/g_rr_entities.o \\\n', 1))
    print('ok   Makefile: RRFEAT build')

# Arachnid and Shambler: the frame numbers counted from 1 (and the Shambler's list had a stand18 the model has not
# got), so every animation played one frame late and the Arachnid's death ran past the model's last frame. The
# numbers now come from the re-release's own frame lists.
copy('arachnid.h', 'src/game/monster/arachnid/arachnid.h')
copy('shambler.h', 'src/game/monster/shambler/shambler.h')

# ------------------------------------------------------------------------------------------------ game: declarations

rep('src/game/header/local.h', '#define FRAMETIME 0.1\n',
    '#define FRAMETIME 0.1\n\n'
    '/* RRFEAT defs: ReRelease target_healthbar (g_rr_entities.c) */\n'
    '#define MAX_HEALTH_BARS 2\n'
    '#define STAT_HEALTH_BARS 31 /* two bars, a byte each: 0 hidden, 1 dead, 2..255 health */\n'
    '#define CS_HEALTH_BAR_NAME (CS_GENERAL + MAX_GENERAL - 1)\n',
    'RRFEAT defs')
rep('src/game/header/local.h', '\tqboolean is_n64;\n\tqboolean story_active;\n} level_locals_t;',
    '\tqboolean is_n64;\n\tqboolean story_active;\n\n'
    '\t/* RRFEAT level: ReRelease target_healthbar */\n\tedict_t *health_bar_entities[MAX_HEALTH_BARS];\n'
    '} level_locals_t;',
    'RRFEAT level')
rep('src/game/header/local.h', '\t/* ReRelease landmark */\n\tconst char* landmark_name;\n};',
    '\t/* ReRelease landmark */\n\tconst char* landmark_name;\n'
    '\tvec3_t landmark_rel_pos; /* RRFEAT client: position relative to the landmark, un-rotated */\n'
    '\tqboolean landmark_free_fall; /* the first landing after a level change does no damage */\n'
    '\tfloat landmark_noise_time; /* and makes no noise until this time */\n};',
    'RRFEAT client')
rep('src/game/header/local.h', '\tint weight;//JABot\n} spawn_temp_t;',
    '\tint weight;//JABot\n\n'
    '\t/* RRFEAT st: ReRelease func_eye */\n\tchar *vision_cone;\n\tvec3_t eye_position;\n} spawn_temp_t;',
    'RRFEAT st')
rep('src/game/header/local.h', 'void monster_dabeam(edict_t *self);\n',
    'void monster_dabeam(edict_t *self);\n'
    '/* RRFEAT protos: g_rr_entities.c */\n'
    'void dabeam_hit(edict_t *self);\n'
    'int RR_HealthBarStat(void);\n'
    'void RR_HealthBarRetarget(const edict_t *from, edict_t *to);\n'
    'void RR_LandmarkStore(edict_t *activator, const edict_t *landmark);\n'
    'qboolean RR_TryLandmarkSpawn(const edict_t *ent, vec3_t origin, vec3_t angles);\n'
    'void RR_LandmarkRestoreVelocity(edict_t *ent);\n',
    'RRFEAT protos')

rep('src/game/header/local.h', '\tint last_node;\n\tfloat last_update;\n};',
    '\tint last_node;\n\tfloat last_update;\n\n'
    '\t/* RRFEAT spawncount: ReRelease, tells apart the entities that used the same slot */\n'
    '\tint spawn_count;\n};',
    'RRFEAT spawncount')
rep('src/game/header/local.h', '#define AI_BLOCKED 0x04000000 ',
    '#define AI_DOUBLE_TROUBLE 0x08000000        /* RRFEAT doubletrouble: Jorg, whose health bar goes on to the Makron */\n'
    '#define AI_BLOCKED 0x04000000 ',
    'RRFEAT doubletrouble')

# ------------------------------------------------------------------------------------------------ game: tables

T = 'src/game/savegame/tables/'
rep(T + 'stfields.h', '{"radius", STOFS(radius), F_FLOAT},\n',
    '{"radius", STOFS(radius), F_FLOAT},\n'
    '{"vision_cone", STOFS(vision_cone), F_LRAWSTRING}, /* RRFEAT stfields */\n'
    '{"eye_position", STOFS(eye_position), F_VECTOR},\n',
    'RRFEAT stfields')
rep(T + 'levelfields.h', '{"sound_entity", LLOFS(sound_entity), F_EDICT},\n',
    '{"sound_entity", LLOFS(sound_entity), F_EDICT},\n'
    '{"health_bar_entities0", LLOFS(health_bar_entities[0]), F_EDICT}, /* RRFEAT levelfields */\n'
    '{"health_bar_entities1", LLOFS(health_bar_entities[1]), F_EDICT},\n',
    'RRFEAT levelfields')
# landmark_name needs nothing here: upstream's clientfields.h saves it as a string already. (Listed a second time, the
# save wrote its length over the pointer and then read that length as an address: a crash at every level change that
# goes through a landmark, base1 to base2 the first.)
rep(T + 'spawnfunc_decs.h', 'void SP_info_landmark ( edict_t * self ) ;\n',
    'void SP_info_landmark ( edict_t * self ) ;\n'
    '/* RRFEAT spawndecs */\n'
    'void SP_func_eye ( edict_t * self ) ;\n'
    'void SP_info_world_text ( edict_t * self ) ;\n'
    'void SP_target_healthbar ( edict_t * self ) ;\n'
    'void SP_target_poi ( edict_t * self ) ;\n',
    'RRFEAT spawndecs')
rep(T + 'spawnfunc_list.h', '{"info_landmark", SP_info_landmark},\n',
    '{"info_landmark", SP_info_landmark},\n'
    '/* RRFEAT spawnlist */\n'
    '{"func_eye", SP_func_eye},\n'
    '{"info_world_text", SP_info_world_text},\n'
    '{"target_healthbar", SP_target_healthbar},\n'
    '{"target_poi", SP_target_poi},\n',
    'RRFEAT spawnlist')
rep(T + 'gamefunc_decs.h', 'extern void target_earthquake_think (edict_t *);\n',
    'extern void target_earthquake_think (edict_t *);\n'
    '/* RRFEAT thinkdecs */\n'
    'extern void check_target_healthbar (edict_t *);\n'
    'extern void func_eye_think (edict_t *);\n'
    'extern void func_eye_setup (edict_t *);\n'
    'extern void info_world_text_think (edict_t *);\n',
    'RRFEAT thinkdecs')
rep(T + 'gamefunc_decs.h', 'extern void target_earthquake_use (edict_t *, edict_t *, edict_t *);\n',
    'extern void target_earthquake_use (edict_t *, edict_t *, edict_t *);\n'
    '/* RRFEAT usedecs */\n'
    'extern void use_target_healthbar (edict_t *, edict_t *, edict_t *);\n'
    'extern void info_world_text_use (edict_t *, edict_t *, edict_t *);\n'
    'extern void target_poi_use (edict_t *, edict_t *, edict_t *);\n',
    'RRFEAT usedecs')
rep(T + 'gamefunc_list.h', '\t{"target_earthquake_think", (byte *)target_earthquake_think},\n',
    '\t{"target_earthquake_think", (byte *)target_earthquake_think},\n'
    '\t/* RRFEAT thinklist */\n'
    '\t{"check_target_healthbar", (byte *)check_target_healthbar},\n'
    '\t{"func_eye_think", (byte *)func_eye_think},\n'
    '\t{"func_eye_setup", (byte *)func_eye_setup},\n'
    '\t{"info_world_text_think", (byte *)info_world_text_think},\n',
    'RRFEAT thinklist')
rep(T + 'gamefunc_list.h', '\t{"target_earthquake_use", (byte *)target_earthquake_use},\n',
    '\t{"target_earthquake_use", (byte *)target_earthquake_use},\n'
    '\t/* RRFEAT uselist */\n'
    '\t{"use_target_healthbar", (byte *)use_target_healthbar},\n'
    '\t{"info_world_text_use", (byte *)info_world_text_use},\n'
    '\t{"target_poi_use", (byte *)target_poi_use},\n',
    'RRFEAT uselist')

# Every save and level change linked the bots' navigation nodes of the whole map, twice, with thousands of traces (over a
# minute on a big community map, in a debug build), and every map load did it again from the file that left. That is for
# the deathmatch bots only: a bot added later still builds what it needs when it spawns (bot_spawn.c).
rep('src/game/savegame/savegame.c', '\t/* Store AI navigation data */\n\tAITools_SaveNodes();\n',
    '\t/* Store AI navigation data */\n\tif (deathmatch->value) /* RRFEAT no-sp-nav */\n\t{\n\t\tAITools_SaveNodes();\n\t}\n', 'RRFEAT no-sp-nav')
rep('src/game/bot/ai_main.c', '\t/* Load nodes */\n\tAI_InitNavigationData();\n',
    '\t/* Load nodes */\n\tif (deathmatch->value) /* RRFEAT no-sp-navload */\n\t{\n\t\tAI_InitNavigationData();\n\t}\n'
    '\telse\n\t{\n\t\tAI_CleanNodesAndLinks();\n\t\tnav.loaded = false;\n\t}\n', 'RRFEAT no-sp-navload')

# trigger_safe_fall, which community maps use.
rep(T + 'spawnfunc_decs.h', 'void SP_trigger_gravity( edict_t * self ) ;\n',
    'void SP_trigger_gravity( edict_t * self ) ;\nvoid SP_trigger_safe_fall( edict_t * self ) ; /* RRFEAT safefall-decs */\n', 'RRFEAT safefall-decs')
rep(T + 'spawnfunc_list.h', '{"trigger_gravity", SP_trigger_gravity},\n',
    '{"trigger_gravity", SP_trigger_gravity},\n{"trigger_safe_fall", SP_trigger_safe_fall}, /* RRFEAT safefall-list */\n', 'RRFEAT safefall-list')
rep(T + 'gamefunc_decs.h', 'extern void trigger_gravity_touch (edict_t *, edict_t *, const cplane_t *, const csurface_t *);\n',
    'extern void trigger_gravity_touch (edict_t *, edict_t *, const cplane_t *, const csurface_t *);\n'
    'extern void trigger_safe_fall_touch (edict_t *, edict_t *, const cplane_t *, const csurface_t *); /* RRFEAT safefall-touch */\n', 'RRFEAT safefall-touch')
rep(T + 'gamefunc_list.h', '\t{"trigger_gravity_touch", (byte *)trigger_gravity_touch},\n',
    '\t{"trigger_gravity_touch", (byte *)trigger_gravity_touch},\n\t{"trigger_safe_fall_touch", (byte *)trigger_safe_fall_touch}, /* RRFEAT safefall-func */\n', 'RRFEAT safefall-func')

# The level and client structs grew, so saves written before these changes cannot be read: give the save format a
# name of its own, so such a save is refused with a message instead of being read wrongly.
rep('src/game/savegame/savegame.c', '#define SAVEGAMEVER "YQ2-6"\n',
    '#define SAVEGAMEVER "YQ2-6RR2" /* RRFEAT savever */\n', 'RRFEAT savever')
rep('src/game/savegame/savegame.c', '\t\t{"YQ2-6", 6},\n',
    '\t\t{"YQ2-6RR2", 6}, /* RRFEAT savemap */\n', 'RRFEAT savemap')

# ------------------------------------------------------------------------------------------------ game: hooks

# target_healthbar: the status bar draws the bars when stat 31 is set (single player and coop).
rep('src/game/g_spawn.c', '\t\telse\n\t\t{\n\t\t\tgi.configstring(CS_STATUSBAR, single_statusbar);\n\t\t}\n',
    '\t\telse\n\t\t{\n'
    '\t\t\t/* RRFEAT statusbar: ReRelease boss health bars (target_healthbar) */\n'
    '\t\t\tstatic char statusbar[2048];\n\n'
    '\t\t\tsnprintf(statusbar, sizeof(statusbar), "%sif %d xv 0 yt 24 health_bars %d %d endif ",\n'
    '\t\t\t\tsingle_statusbar, STAT_HEALTH_BARS, STAT_HEALTH_BARS, CS_HEALTH_BAR_NAME);\n'
    '\t\t\tgi.configstring(CS_STATUSBAR, statusbar);\n'
    '\t\t}\n',
    'RRFEAT statusbar')
rep('src/game/player/hud.c',
    '\tif (ctf->value)\n\t{\n\t\tSetCTFStats(ent);\n\t}\n\telse\n\t{\n\t\tent->client->ps_rrstats[STAT_SPECTATOR] = 0;\n\t}\n}\n',
    '\tif (ctf->value)\n\t{\n\t\tSetCTFStats(ent);\n\t}\n\telse\n\t{\n\t\tent->client->ps_rrstats[STAT_SPECTATOR] = 0;\n\t}\n\n'
    '\t/* RRFEAT hudstat: ReRelease boss health bars */\n'
    '\tif (!deathmatch->value)\n\t{\n\t\tent->client->ps_rrstats[STAT_HEALTH_BARS] = RR_HealthBarStat();\n\t}\n}\n',
    'RRFEAT hudstat')
rep('src/game/g_utils.c',
    '\tG_ScreenFader_Remove(ed);\n\n\tmemset(ed, 0, sizeof(*ed));\n\ted->classname = "freed";\n',
    '\tG_ScreenFader_Remove(ed);\n\n'
    '\t{\n\t\t/* RRFEAT freespawncount: the next entity in this slot gets the next number */\n'
    '\t\tint spawn_count = ed->spawn_count + 1;\n\n'
    '\t\tmemset(ed, 0, sizeof(*ed));\n\t\ted->spawn_count = spawn_count;\n\t}\n'
    '\ted->classname = "freed";\n',
    'RRFEAT freespawncount')
rep('src/game/g_monster.c', '\tself->monsterinfo.aiflags &= AI_GOOD_GUY;\n',
    '\tself->monsterinfo.aiflags &= (AI_GOOD_GUY | AI_DOUBLE_TROUBLE); /* RRFEAT deathmask */\n', 'RRFEAT deathmask')
rep('src/game/monster/boss3/boss31.c',
    '\tself->monsterinfo.currentmove = &jorg_move_stand;\n\tself->monsterinfo.scale = MODEL_SCALE;\n\n\twalkmonster_start(self);\n}',
    '\tself->monsterinfo.currentmove = &jorg_move_stand;\n\tself->monsterinfo.scale = MODEL_SCALE;\n\n\twalkmonster_start(self);\n'
    '\tself->monsterinfo.aiflags |= AI_DOUBLE_TROUBLE; /* RRFEAT jorgflag */\n}',
    'RRFEAT jorgflag')
# Jorg's bar goes over to the Makron he throws out (the re-release does the same in MakronToss).
rep('src/game/monster/boss3/boss32.c', '\tent->think = MakronSpawn;\n',
    '\tent->think = MakronSpawn;\n\tRR_HealthBarRetarget(self, ent); /* RRFEAT makronbar */\n', 'RRFEAT makronbar')

# info_landmark: store the position relative to the landmark at the exit, use it at the next map's spawn.
rep('src/game/g_target.c',
    '\t\t\t\tactivator->client->landmark_name = G_CopyString(self->target_ent->targetname, TAG_GAME);\n',
    '\t\t\t\tactivator->client->landmark_name = G_CopyString(self->target_ent->targetname, TAG_GAME);\n'
    '\t\t\t\tRR_LandmarkStore(activator, self->target_ent); /* RRFEAT landmark-store */\n',
    'RRFEAT landmark-store')
rep_span('src/game/player/client.c',
         '\tif (ent->client->landmark_name && ent->client->landmark_name[0])\n\t{\n\t\tconst edict_t* landmark',
         '\t\t\t\t\tvtos(landmark->s.origin));\n\t\t}\n\t}\n',
         '\t/* RRFEAT landmark-spawn: same spot relative to the landmark as at the exit */\n'
         '\tRR_TryLandmarkSpawn(ent, origin, angles);\n',
         'RRFEAT landmark-spawn')
rep('src/game/player/client.c', '\tVectorCopy(maxs, ent->maxs);\n\tVectorClear(ent->velocity);\n',
    '\tVectorCopy(maxs, ent->maxs);\n\tVectorClear(ent->velocity);\n'
    '\tRR_LandmarkRestoreVelocity(ent); /* RRFEAT landmark-velocity */\n',
    'RRFEAT landmark-velocity')

# The first landing after a level change (or a level start) does no damage and makes no noise, as in the ReRelease
# (p_view.c, p_weapon.c): RR_LandmarkRestoreVelocity hands out the ticket.
rep('src/game/player/view.c', '\tif (delta < 15)\n\t{\n\t\tent->s.event = EV_FOOTSTEP;',
    '\t/* RRFEAT freefall */\n\tif (ent->client->landmark_free_fall)\n\t{\n'
    '\t\tdelta = Q_min(30, delta);\n\t\tent->client->landmark_free_fall = false;\n'
    '\t\tent->client->landmark_noise_time = level.time + 0.1f;\n\t}\n\n'
    '\tif (delta < 15)\n\t{\n\t\tent->s.event = EV_FOOTSTEP;',
    'RRFEAT freefall')
rep('src/game/player/view.c', '\tP_FallingDamage(ent);\n\n\t/* apply all the damage taken this frame */',
    '\tP_FallingDamage(ent);\n\n'
    '\t/* RRFEAT freefall-ground */\n\tif (ent->client->landmark_free_fall && ent->groundentity)\n\t{\n'
    '\t\tent->client->landmark_free_fall = false;\n'
    '\t\tent->client->landmark_noise_time = level.time + 0.1f;\n\t}\n\n'
    '\t/* apply all the damage taken this frame */',
    'RRFEAT freefall-ground')
rep('src/game/player/weapon.c', '\tif (who->flags & FL_NOTARGET)\n\t{\n\t\treturn;\n\t}\n',
    '\tif (who->flags & FL_NOTARGET)\n\t{\n\t\treturn;\n\t}\n\n'
    '\t/* RRFEAT freefall-noise */\n'
    '\tif ((type == PNOISE_SELF) && (who->client->landmark_free_fall ||\n'
    '\t\t(who->client->landmark_noise_time >= level.time)))\n\t{\n\t\treturn;\n\t}\n',
    'RRFEAT freefall-noise')

# ------------------------------------------------------------------------------------------------ game: Guardian

# The Guardian's laser started from a point worked out with the forward/right offsets swapped and from angles
# towards the enemy, not from the cannon on the model, and drew towards the map's origin for its first frame. Now
# as the re-release (m_guardian.c): from the cannon (the flash offsets, alternating), aimed at the enemy, 15 damage
# a frame. The blaster gets the re-release's aim, damage (3) and speed (1100).
G = 'src/game/monster/guardian/guardian.c'
rep_span(G, 'static void\nguardian_laser_fire(edict_t *self)\n{\n', '\tmonster_dabeam(ent);\n}\n',
         'static void\nguardian_laser_fire(edict_t *self)\n{\n'
         '\t/* RRFEAT guardian-laser: as the ReRelease (m_guardian.c, Copyright (c) ZeniMax Media Inc.) */\n'
         '\tvec3_t forward, right, start, target;\n'
         '\tedict_t *ent;\n\n'
         '\tif (!self || !self->enemy)\n\t{\n\t\treturn;\n\t}\n\n'
         '\tgi.sound(self, CHAN_WEAPON, sound_laser, 1.f, ATTN_NORM, 0.f);\n\n'
         '\tAngleVectors(self->s.angles, forward, right, NULL);\n'
         '\tM_ProjectFlashSource(self, laser_positions[self->s.frame & 1], forward, right, start);\n\n'
         '\t/* aim where the enemy was a little earlier */\n'
         '\tVectorMA(self->enemy->s.origin, -0.3f, self->enemy->velocity, target);\n'
         '\tVectorSubtract(target, start, forward);\n'
         '\tVectorNormalize(forward);\n'
         '\tforward[0] += crandk() * 0.02f;\n'
         '\tforward[1] += crandk() * 0.02f;\n'
         '\tVectorNormalize(forward);\n\n'
         '\tent = G_Spawn();\n'
         '\tVectorCopy(start, ent->s.origin);\n'
         '\tvectoangles(forward, ent->s.angles);\n'
         '\tent->owner = self;\n'
         '\tent->dmg = 15;\n\n'
         '\t/* no enemy: monster_dabeam takes the direction from the angles */\n'
         '\tmonster_dabeam(ent);\n'
         '\t/* trace now, so the beam has its end point in the frame it is sent */\n'
         '\tdabeam_hit(ent);\n}\n',
         'RRFEAT guardian-laser')
rep_span(G, 'static void\nguardian_fire_blaster(edict_t *self)\n{\n',
         '\tmonster_fire_blaster(self, start, forward, 2, 1000, id, (self->s.frame % 4) ? 0 : EF_HYPERBLASTER);\n',
         'static void\nguardian_fire_blaster(edict_t *self)\n{\n'
         '\t/* RRFEAT guardian-blaster: as the ReRelease (m_guardian.c, Copyright (c) ZeniMax Media Inc.) */\n'
         '\tvec3_t forward, right, up;\n'
         '\tvec3_t start;\n'
         '\tint id = MZ2_GUARDIAN_BLASTER;\n\n'
         '\tif (!self->enemy || !self->enemy->inuse)\n\t{\n'
         '\t\tself->monsterinfo.nextframe = FRAME_atk1_spin13;\n\t\treturn;\n\t}\n\n'
         '\tAngleVectors(self->s.angles, forward, right, up);\n'
         '\tM_ProjectFlashSource(self, monster_flash_offset[id], forward, right, start);\n'
         '\tPredictAim(self->enemy, start, 1000, false, crandk() * 0.1f, forward, NULL);\n'
         '\tVectorMA(forward, crandk() * 0.02f, right, forward);\n'
         '\tVectorMA(forward, crandk() * 0.02f, up, forward);\n'
         '\tVectorNormalize(forward);\n\n'
         '\tmonster_fire_blaster(self, start, forward, 3, 1100, id, (self->s.frame % 4) ? 0 : EF_HYPERBLASTER);\n',
         'RRFEAT guardian-blaster')

# The Guardian's heat-seeking rockets (and its blind fire with them), as in the ReRelease.
with open(os.path.join(HERE, 'guardian_rockets.c.in'), encoding='utf-8') as f:
    rockets = f.read()
rep_span(G, 'void\nguardian_attack(edict_t *self)\n{\n',
         '\t\tself->monsterinfo.currentmove = &guardian_move_atk1_in;\n\t}\n}\n', rockets, 'RRFEAT guardian-rockets')
rep(G, '\tsound_laser = gi.soundindex("weapons/laser2.wav");\n',
    '\tsound_laser = gi.soundindex("weapons/laser2.wav");\n'
    '\tsound_pew = gi.soundindex("makron/blaster.wav"); /* RRFEAT guardian-precache */\n', 'RRFEAT guardian-precache')
rep(G, '\tself->monsterinfo.attack = guardian_attack;\n',
    '\tself->monsterinfo.attack = guardian_attack;\n'
    '\tself->monsterinfo.blindfire = true; /* RRFEAT guardian-blindfire */\n', 'RRFEAT guardian-blindfire')
rep(G, '\tself->monsterinfo.currentmove = &guardian_move_run;\n}',
    '\tself->monsterinfo.aiflags &= ~AI_MANUAL_STEERING; /* RRFEAT guardian-steering: rockets fired blind */\n'
    '\tself->monsterinfo.currentmove = &guardian_move_run;\n}', 'RRFEAT guardian-steering')
rep(T + 'gamefunc_decs.h', 'extern void guardian_die (edict_t *, edict_t *, edict_t *, int, const vec3_t);\n',
    'extern void guardian_die (edict_t *, edict_t *, edict_t *, int, const vec3_t);\n'
    'extern void guardian_heat_die (edict_t *, edict_t *, edict_t *, int, const vec3_t); /* RRFEAT heatdecs */\n'
    'extern void heat_guardian_think (edict_t *);\n', 'RRFEAT heatdecs')
rep(T + 'gamefunc_list.h', '\t{"guardian_die", (byte *)guardian_die},\n',
    '\t{"guardian_die", (byte *)guardian_die},\n'
    '\t{"guardian_heat_die", (byte *)guardian_heat_die}, /* RRFEAT heatdie */\n', 'RRFEAT heatdie')
rep(T + 'gamefunc_list.h', '\t{"target_earthquake_think", (byte *)target_earthquake_think},\n',
    '\t{"target_earthquake_think", (byte *)target_earthquake_think},\n'
    '\t{"heat_guardian_think", (byte *)heat_guardian_think}, /* RRFEAT heatthink */\n', 'RRFEAT heatthink')
rep(T + 'gamemmove_decs.h', 'extern mmove_t guardian_move_atk1_in;\n',
    'extern mmove_t guardian_move_atk1_in;\nextern mmove_t guardian_move_rocket; /* RRFEAT rocketmmove */\n',
    'RRFEAT rocketmmove')
rep(T + 'gamemmove_list.h', '{"guardian_move_atk1_in", &guardian_move_atk1_in},\n',
    '{"guardian_move_atk1_in", &guardian_move_atk1_in},\n'
    '{"guardian_move_rocket", &guardian_move_rocket}, /* RRFEAT rocketmmovelist */\n', 'RRFEAT rocketmmovelist')

# ------------------------------------------------------------------------------------------------ client

# Subtitles for the cinematics (the ReRelease's video/<name>[_<code>].srt), in the "language" cvar's language.
copy('cl_subtitles.c', 'src/client/cl_subtitles.c')
rep('CMakeLists.txt', '\t${CLIENT_SRC_DIR}/cl_cin.c\n',
    '\t${CLIENT_SRC_DIR}/cl_cin.c\n\t# RRFEAT subtitles-build\n\t${CLIENT_SRC_DIR}/cl_subtitles.c\n', 'RRFEAT subtitles-build')
s = read('Makefile')
if 'cl_subtitles' not in s:
    write('Makefile', s.replace('\tsrc/client/cl_cin.o \\\n', '\tsrc/client/cl_cin.o \\\n\tsrc/client/cl_subtitles.o \\\n', 1))
    print('ok   Makefile: RRFEAT subtitles-build')
rep('src/client/header/screen.h', 'void SCR_FinishCinematic(void);\n',
    'void SCR_FinishCinematic(void);\n'
    '/* RRFEAT subtitles-decl: cl_subtitles.c */\n'
    'void SCR_LoadSubtitles(const char *name);\n'
    'void SCR_FreeSubtitles(void);\n'
    'void SCR_DrawSubtitles(int time, int x, int y, int w, int h);\n', 'RRFEAT subtitles-decl')
rep('src/client/cl_cin.c', 'void\nSCR_StopCinematic(void)\n{\n\tcl.cinematictime = 0; /* done */\n',
    'void\nSCR_StopCinematic(void)\n{\n\tcl.cinematictime = 0; /* done */\n\tSCR_FreeSubtitles(); /* RRFEAT subtitles-free */\n',
    'RRFEAT subtitles-free')
rep('src/client/cl_cin.c', '\t\t\tcin.video_type = video_av;\n\t\t\treturn;\n',
    '\t\t\tcin.video_type = video_av;\n\t\t\tSCR_LoadSubtitles(namewe); /* RRFEAT subtitles-load */\n\t\t\treturn;\n',
    'RRFEAT subtitles-load')
rep('src/client/cl_cin.c', '\tDraw_StretchRaw(x, y, w, h, cin.width, cin.height, cin.pic, cin.color_bits);\n',
    '\tDraw_StretchRaw(x, y, w, h, cin.width, cin.height, cin.pic, cin.color_bits);\n'
    '\tSCR_DrawSubtitles(cls.realtime - cl.cinematictime, x, Q_max(y, 0), w, Q_min(h, viddef.height)); /* RRFEAT subtitles-draw */\n',
    'RRFEAT subtitles-draw')

# "health_bars <stat> <configstring>": the boss name, centred, and up to two bars under it (from Q2PRO's
# SCR_DrawHealthBar, by Andrey Nazarov).
rep('src/client/cl_screen.c', 'static void\nSCR_ExecuteLayoutString(char *s)\n',
    '/* RRFEAT healthbar-draw: one bar, value 1..255 (0 hidden) */\n'
    'static void\nSCR_DrawHealthBar(int x, int y, int value, float scale)\n{\n'
    '\tint bar_width, w, h;\n\tfloat percent;\n\n'
    '\tif (!value)\n\t{\n\t\treturn;\n\t}\n\n'
    '\tbar_width = 320 / 3 * scale;\n'
    '\tpercent = (value - 1) / 254.0f;\n'
    '\tw = bar_width * percent + 0.5f;\n'
    '\th = CHAR_SIZE / 2 * scale;\n\n'
    '\tx -= bar_width / 2;\n'
    '\tDraw_Fill(x, y, w, h, 240);\n'
    '\tDraw_Fill(x + w, y, bar_width - w, h, 4);\n}\n\n'
    'static void\nSCR_ExecuteLayoutString(char *s)\n',
    'RRFEAT healthbar-draw')
rep('src/client/cl_screen.c', '\t\tif (!strcmp(token, "cstring"))\n',
    '\t\t/* RRFEAT healthbar-token: ReRelease boss health bars */\n'
    '\t\tif (!strcmp(token, "health_bars"))\n\t\t{\n'
    '\t\t\tint index, value;\n\n'
    '\t\t\ttoken = COM_Parse(&s);\n'
    '\t\t\tindex = (int)strtol(token, (char **)NULL, 10);\n'
    '\t\t\tvalue = ((index >= 0) && (index < MAX_XSTATS)) ? cl.frame.playerstate.stats[index] : 0;\n\n'
    '\t\t\ttoken = COM_Parse(&s);\n'
    '\t\t\tindex = (int)strtol(token, (char **)NULL, 10);\n\n'
    '\t\t\tif ((index >= 0) && (index < MAX_CONFIGSTRINGS))\n\t\t\t{\n'
    '\t\t\t\t/* the name may be a localisation key ("$...") */\n'
    '\t\t\t\tDrawHUDStringScaled(SV_LocalizationMessage(cl.configstrings[index], NULL), x, y, 320, false, scale);\n\t\t\t}\n\n'
    '\t\t\tSCR_DrawHealthBar(x + 160 * scale, y + (CHAR_SIZE + 4) * scale, value & 0xff, scale);\n'
    '\t\t\tSCR_DrawHealthBar(x + 160 * scale, y + (CHAR_SIZE + 12) * scale, (value >> 8) & 0xff, scale);\n'
    '\t\t\tcontinue;\n\t\t}\n\n'
    '\t\tif (!strcmp(token, "cstring"))\n',
    'RRFEAT healthbar-token')

print('ALL_OK' if not fails else f'{fails} FAILED')
sys.exit(1 if fails else 0)
