/*
 * Compiled with Yamagi Quake II Remaster: yq_abi.h has to match its game
 * interface, or the build stops here.
 */
#include "../../common/header/shared.h"
#include "../header/game.h"
#include "yq_abi.h"

#define SIZE(a, b) _Static_assert(sizeof(a) == sizeof(b), "yq_abi.h: size of " #b)
#define OFF(a, b, f) _Static_assert(offsetof(a, f) == offsetof(b, f), "yq_abi.h: " #b "." #f)

SIZE(entity_state_t, yq_entity_state_t); OFF(entity_state_t, yq_entity_state_t, skinnum); OFF(entity_state_t, yq_entity_state_t, event);
SIZE(entity_rrstate_t, yq_entity_rrstate_t); OFF(entity_rrstate_t, yq_entity_rrstate_t, alpha);
SIZE(pmove_state_t, yq_pmove_state_t); OFF(pmove_state_t, yq_pmove_state_t, delta_angles);
SIZE(player_state_t, yq_player_state_t); OFF(player_state_t, yq_player_state_t, blend); OFF(player_state_t, yq_player_state_t, stats);
SIZE(usercmd_t, yq_usercmd_t); OFF(usercmd_t, yq_usercmd_t, upmove);
SIZE(cplane_t, yq_cplane_t); SIZE(csurface_t, yq_csurface_t); OFF(csurface_t, yq_csurface_t, material);
SIZE(trace_t, yq_trace_t); OFF(trace_t, yq_trace_t, contents); OFF(trace_t, yq_trace_t, ent);
SIZE(pmove_t, yq_pmove_t); OFF(pmove_t, yq_pmove_t, viewheight); OFF(pmove_t, yq_pmove_t, trace);
SIZE(gclient_t, yq_gclient_t); OFF(gclient_t, yq_gclient_t, ps_rrstats);
SIZE(edict_t, yq_edict_t); OFF(edict_t, yq_edict_t, area); OFF(edict_t, yq_edict_t, svflags); OFF(edict_t, yq_edict_t, owner); OFF(edict_t, yq_edict_t, rrs);
SIZE(cvar_t, yq_cvar_t); OFF(cvar_t, yq_cvar_t, value);
SIZE(game_import_t, yq_import_t); OFF(game_import_t, yq_import_t, trace); OFF(game_import_t, yq_import_t, BoxEdicts); OFF(game_import_t, yq_import_t, WriteAngle);
OFF(game_import_t, yq_import_t, args); OFF(game_import_t, yq_import_t, GetConfigString); OFF(game_import_t, yq_import_t, clip);
SIZE(game_export_t, yq_export_t); OFF(game_export_t, yq_export_t, ClientThink); OFF(game_export_t, yq_export_t, max_edicts);
_Static_assert(GAME_API_VERSION == YQ_API_VERSION && MAX_EDICTS == YQ_MAX_EDICTS && MAX_CONFIGSTRINGS == YQ_CS_TOTAL &&
	CUSTOM_PLAYER_MODEL == YQ_MAX_MODELS - 1 && CS_STORY == YQ_CS_STORY && CS_MODELS == YQ_CS_MODELS && CS_ITEMS == YQ_CS_ITEMS && CS_GENERAL == YQ_CS_GENERAL &&
	CS_AIRACCEL == YQ_CS_AIRACCEL && MULTICAST_PVS == 2 && MULTICAST_PVS_R == 5 && MAXTOUCH == YQ_MAXTOUCH, "yq_abi.h: constants");
