/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * =======================================================================
 *
 * Yamagi Quake II Remaster's game interface (src/game/header/game.h and
 * what it uses of shared.h) under names of its own, for a C++ file that
 * also includes the re-release's game.h, which uses the same names for
 * other things. yq_abi_check.c compares it with the real one.
 *
 * =======================================================================
 */
#ifndef YQ_ABI_H
#define YQ_ABI_H

#include <stddef.h>

#define YQ_API_VERSION 4
#define YQ_MAX_EDICTS 2048
#define YQ_MAX_CLIENTS 256
#define YQ_MAX_MODELS 1024
#define YQ_MAX_SOUNDS 1024
#define YQ_MAX_IMAGES 256
#define YQ_MAX_LIGHTSTYLES 256
#define YQ_MAX_SHADOW_LIGHTS 256
#define YQ_MAX_ITEMS 512
#define YQ_MAX_GENERAL (YQ_MAX_CLIENTS * 2)
#define YQ_CS_STATUSBAR 5
#define YQ_CS_AIRACCEL 29
#define YQ_CS_STORY 32
#define YQ_CS_MODELS 34
#define YQ_CS_SOUNDS (YQ_CS_MODELS + YQ_MAX_MODELS)
#define YQ_CS_IMAGES (YQ_CS_SOUNDS + YQ_MAX_SOUNDS)
#define YQ_CS_LIGHTS (YQ_CS_IMAGES + YQ_MAX_IMAGES)
#define YQ_CS_SHADOWLIGHTS (YQ_CS_LIGHTS + YQ_MAX_LIGHTSTYLES)
#define YQ_CS_ITEMS (YQ_CS_SHADOWLIGHTS + YQ_MAX_SHADOW_LIGHTS)
#define YQ_CS_PLAYERSKINS (YQ_CS_ITEMS + YQ_MAX_ITEMS)
#define YQ_CS_GENERAL (YQ_CS_PLAYERSKINS + YQ_MAX_CLIENTS)
#define YQ_CS_TOTAL (YQ_CS_GENERAL + YQ_MAX_GENERAL)
#define YQ_MAX_STATS 32
#define YQ_MAX_XSTATS 64
#define YQ_MAX_ENT_CLUSTERS 16
#define YQ_MAXTOUCH 32

typedef float yq_vec3_t[3];
typedef int yq_bool;
typedef unsigned char yq_byte;

typedef struct { int number; yq_vec3_t origin, angles, old_origin; int modelindex, modelindex2, modelindex3, modelindex4;
	int frame, skinnum; unsigned int effects; int renderfx, solid, sound, event; } yq_entity_state_t;
typedef struct { yq_vec3_t scale; unsigned int effects, mesh; float alpha; } yq_entity_rrstate_t;
typedef struct { int pm_type; short origin[3], velocity[3]; yq_byte pm_flags, pm_time; short gravity, delta_angles[3]; } yq_pmove_state_t;
typedef struct { yq_pmove_state_t pmove; yq_vec3_t viewangles, viewoffset, kick_angles, gunangles, gunoffset; int gunindex, gunframe;
	float blend[4]; float fov; int rdflags; short stats[YQ_MAX_STATS]; } yq_player_state_t;
typedef struct { yq_byte msec, buttons; short angles[3], forwardmove, sidemove, upmove; yq_byte impulse, lightlevel; } yq_usercmd_t;
typedef struct { yq_vec3_t normal; float dist; yq_byte type, signbits, pad[2]; } yq_cplane_t;
typedef struct { char name[16]; int flags; char material[16]; } yq_csurface_t;
struct yq_edict_s;
typedef struct { yq_bool allsolid, startsolid; float fraction; yq_vec3_t endpos; yq_cplane_t plane; yq_csurface_t *surface; int contents;
	struct yq_edict_s *ent; } yq_trace_t;
typedef struct { yq_pmove_state_t s; yq_usercmd_t cmd; yq_bool snapinitial; int numtouch; struct yq_edict_s *touchents[YQ_MAXTOUCH];
	yq_vec3_t viewangles; float viewheight; yq_vec3_t mins, maxs; struct yq_edict_s *groundentity; int watertype, waterlevel;
	yq_trace_t (*trace)(yq_vec3_t start, yq_vec3_t mins, yq_vec3_t maxs, yq_vec3_t end); int (*pointcontents)(const yq_vec3_t point); } yq_pmove_t;
typedef struct yq_link_s { struct yq_link_s *prev, *next; } yq_link_t;
typedef struct yq_gclient_s { yq_player_state_t ps; int ping; short ps_rrstats[YQ_MAX_XSTATS]; } yq_gclient_t;
typedef struct yq_edict_s { yq_entity_state_t s; yq_gclient_t *client; yq_bool inuse; int linkcount; yq_link_t area; int num_clusters;
	int clusternums[YQ_MAX_ENT_CLUSTERS]; int headnode, areanum, areanum2, svflags; yq_vec3_t mins, maxs, absmin, absmax, size; int solid;
	int clipmask; struct yq_edict_s *owner; yq_entity_rrstate_t rrs; } yq_edict_t;
typedef struct yq_cvar_s { char *name, *string, *latched_string; int flags; yq_bool modified; float value; struct yq_cvar_s *next;
	char *default_string; } yq_cvar_t;

typedef struct {
	void (*bprintf)(int printlevel, const char *fmt, ...);
	void (*dprintf)(const char *fmt, ...);
	void (*cprintf)(const yq_edict_t *ent, int printlevel, const char *fmt, ...);
	void (*centerprintf)(const yq_edict_t *ent, const char *fmt, ...);
	void (*sound)(const yq_edict_t *ent, int channel, int soundindex, float volume, float attenuation, float timeofs);
	void (*positioned_sound)(const yq_vec3_t origin, const yq_edict_t *ent, int channel, int soundindex, float volume, float attenuation, float timeofs);
	void (*configstring)(int num, const char *string);
	void (*error)(const char *fmt, ...);
	int (*modelindex)(const char *name);
	int (*soundindex)(const char *name);
	int (*imageindex)(const char *name);
	void (*setmodel)(yq_edict_t *ent, const char *name);
	yq_trace_t (*trace)(const yq_vec3_t start, const yq_vec3_t mins, const yq_vec3_t maxs, const yq_vec3_t end, const yq_edict_t *passent, int contentmask);
	int (*pointcontents)(const yq_vec3_t point);
	yq_bool (*inPVS)(yq_vec3_t p1, yq_vec3_t p2);
	yq_bool (*inPHS)(yq_vec3_t p1, yq_vec3_t p2);
	void (*SetAreaPortalState)(int portalnum, yq_bool open);
	yq_bool (*AreasConnected)(int area1, int area2);
	void (*linkentity)(yq_edict_t *ent);
	void (*unlinkentity)(yq_edict_t *ent);
	int (*BoxEdicts)(const yq_vec3_t mins, const yq_vec3_t maxs, yq_edict_t **list, int maxcount, int areatype);
	void (*Pmove)(yq_pmove_t *pmove);
	void (*multicast)(const yq_vec3_t origin, int to);
	void (*unicast)(const yq_edict_t *ent, yq_bool reliable);
	void (*WriteChar)(int c);
	void (*WriteByte)(int c);
	void (*WriteShort)(int c);
	void (*WriteLong)(int c);
	void (*WriteFloat)(float f);
	void (*WriteString)(const char *s);
	void (*WritePosition)(const yq_vec3_t pos);
	void (*WriteDir)(const yq_vec3_t pos);
	void (*WriteAngle)(float f);
	void *(*TagMalloc)(int size, int tag);
	void (*TagFree)(void *block);
	void (*FreeTags)(int tag);
	yq_cvar_t *(*cvar)(const char *var_name, const char *value, int flags);
	yq_cvar_t *(*cvar_set)(const char *var_name, const char *value);
	yq_cvar_t *(*cvar_forceset)(const char *var_name, const char *value);
	int (*argc)(void);
	char *(*argv)(int n);
	char *(*args)(void);
	void (*AddCommandString)(const char *text);
	void (*DebugGraph)(float value, int color);
	int (*LoadFile)(const char *name, void **buf);
	void (*FreeFile)(void *buf);
	const char *(*Gamedir)(void);
	void (*CreatePath)(const char *path);
	const char *(*GetConfigString)(int num);
	const void *(*GetModelInfo)(int index, int *num, float *mins, float *maxs);
	void (*GetModelFrameInfo)(int index, int num, float *mins, float *maxs);
	void (*PmoveEx)(yq_pmove_t *pmove, int *origin);
	void *(*TagRealloc)(void *ptr, size_t size, unsigned short tag);
	const char *(*LocalizationMessage)(const char *message, int *sound_index);
	const char *(*LocalizationUIMessage)(const char *message, const char *default_message);
	yq_trace_t (*clip)(const yq_edict_t *ent, const yq_vec3_t start, const yq_vec3_t mins, const yq_vec3_t maxs, const yq_vec3_t end, int contentmask);
} yq_import_t;

typedef struct {
	int apiversion;
	void (*Init)(void);
	void (*Shutdown)(void);
	void (*SpawnEntities)(const char *mapname, char *entstring, const char *spawnpoint);
	void (*WriteGame)(const char *filename, yq_bool autosave);
	void (*ReadGame)(const char *filename);
	void (*WriteLevel)(const char *filename);
	void (*ReadLevel)(const char *filename);
	yq_bool (*ClientConnect)(yq_edict_t *ent, char *userinfo);
	void (*ClientBegin)(yq_edict_t *ent);
	void (*ClientUserinfoChanged)(yq_edict_t *ent, char *userinfo);
	void (*ClientDisconnect)(yq_edict_t *ent);
	void (*ClientCommand)(yq_edict_t *ent);
	void (*ClientThink)(yq_edict_t *ent, yq_usercmd_t *cmd);
	void (*RunFrame)(void);
	void (*ServerCommand)(void);
	yq_edict_t *edicts;
	int edict_size, num_edicts, max_edicts;
} yq_export_t;

#endif
