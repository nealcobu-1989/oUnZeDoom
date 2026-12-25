# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# client.py - the engine's side of the re-release's own game code (apply_yq2.py): cl_rrgame.c, the player's moves with
# the game's rules, and the bots in the menu that starts a match.
import os
import shutil

HERE = os.path.dirname(os.path.abspath(__file__))


def patch(root, rep):
    for name in ('cl_rrgame.c', 'rr_client.h'):
        shutil.copyfile(os.path.join(HERE, name), os.path.join(root, 'src/client', name))
    rep('CMakeLists.txt', '\t${CLIENT_SRC_DIR}/cl_inventory.c\n',
        '\t${CLIENT_SRC_DIR}/cl_inventory.c\n\t${CLIENT_SRC_DIR}/cl_rrgame.c # NXRRC build\n', 'NXRRC build')
    rep('src/client/header/client.h', 'void CL_DrawInventory(void);\n',
        'void CL_DrawInventory(void);\n\n/* NXRRC decls: cl_rrgame.c */\nvoid CL_RRClear(void);\nvoid CL_RRRegister(void);\n'
        'void CL_AddHelpPath(qboolean first, const vec3_t origin, const vec3_t dir);\nvoid CL_AddMarkers(void);\n'
        'void CL_AddPOI(int id, int time, const vec3_t origin, int image, int color, int flags);\nvoid CL_DrawPOIs(void);\n', 'NXRRC decls')
    P = 'src/client/cl_parse.c'
    rep(P, '\t\t__func__, key, time, image, color, flags, pos[0], pos[1], pos[2]);\n',
        '\t\t__func__, key, time, image, color, flags, pos[0], pos[1], pos[2]);\n'
        '\tCL_AddPOI(key, time, pos, image, color, flags); /* NXRRC poi */\n', 'NXRRC poi')
    rep(P, '\t\t__func__, start, pos[0], pos[1], pos[2], dir[0], dir[1], dir[2]);\n',
        '\t\t__func__, start, pos[0], pos[1], pos[2], dir[0], dir[1], dir[2]);\n'
        '\tCL_AddHelpPath(start != 0, pos, dir); /* NXRRC help-path */\n', 'NXRRC help-path')
    T = 'src/client/cl_tempentities.c'
    rep(T, '\tcl_mod_powerscreen = R_RegisterModel("models/items/armor/effect/tris.md2");\n',
        '\tcl_mod_powerscreen = R_RegisterModel("models/items/armor/effect/tris.md2");\n\tCL_RRRegister(); /* NXRRC register */\n', 'NXRRC register')
    rep(T, '\tCL_ClearTEntModelVars();\n\tCL_ClearTEntSoundVars();\n',
        '\tCL_RRClear(); /* NXRRC clear */\n\tCL_ClearTEntModelVars();\n\tCL_ClearTEntSoundVars();\n', 'NXRRC clear')
    rep(T, '\tCL_AddExplosions();\n\tCL_AddLasers();\n',
        '\tCL_AddExplosions();\n\tCL_AddMarkers(); /* NXRRC markers */\n\tCL_AddLasers();\n', 'NXRRC markers')
    rep('src/client/cl_screen.c', '\t\t\tSCR_DrawStats();\n\t\t\tSCR_DrawSpeed();\n',
        '\t\t\tCL_DrawPOIs(); /* NXRRC draw */\n\t\t\tSCR_DrawStats();\n\t\t\tSCR_DrawSpeed();\n', 'NXRRC draw')
    # A player's name comes with its skin: only the name, when it is written on the screen.
    rep('src/client/cl_screen.c', '\t\t\tDraw_StringScaled(x, y, scale, false, cl.configstrings[index]);\n\t\t\tcontinue;\n',
        '\t\t\tif (index >= CS_PLAYERSKINS && index < CS_PLAYERSKINS + MAX_CLIENTS) /* NXRRC player-name */\n\t\t\t{\n'
        '\t\t\t\tchar name[64];\n\n\t\t\t\tQ_strlcpy(name, cl.configstrings[index], sizeof(name));\n'
        '\t\t\t\tname[strcspn(name, "\\\\")] = 0;\n\t\t\t\tDraw_StringScaled(x, y, scale, false, name);\n\t\t\t\tcontinue;\n\t\t\t}\n\n'
        '\t\t\tDraw_StringScaled(x, y, scale, false, cl.configstrings[index]);\n\t\t\tcontinue;\n', 'NXRRC player-name')
    # The player's moves.
    C = 'src/client/cl_prediction.c'
    rep(C, '#include "header/client.h"\n', '#include "header/client.h"\n#include "rr_client.h" /* NXRRC include */\n\n'
        'const rr_client_t *CL_GameMoves(void);\n', 'NXRRC include')
    rep(C, '\t/* run frames */\n\twhile (++ack <= current)\n',
        '\t/* NXRRC begin: the game code\'s own moves, when it runs here */\n\tconst rr_client_t *rr = CL_GameMoves();\n\n'
        '\tif (rr && !rr->predict_begin(cl.playernum, &pm.s, origin))\n\t{\n\t\trr = NULL;\n\t}\n\n'
        '\t/* run frames */\n\twhile (++ack <= current)\n', 'NXRRC begin')
    rep(C, '\t\tPmoveEx(&pm, origin);\n',
        '\t\tif (rr) /* NXRRC step */\n\t\t{\n\t\t\trr->predict_step(&pm, origin);\n\t\t\tPM_ClientWater(&pm);\n\t\t}\n\t\telse\n\t\t{\n'
        '\t\t\tPmoveEx(&pm, origin);\n\t\t}\n', 'NXRRC step')
    rep('src/common/header/common.h', 'void PmoveEx(pmove_t *pmove, int *origin);\n',
        'void PmoveEx(pmove_t *pmove, int *origin);\nvoid PM_ClientWater(pmove_t *pmove); /* NXRRC water-decl */\n', 'NXRRC water-decl')
    rep('src/common/pmove.c', '/* Old version of pmove */\n',
        '/* NXRRC water: the sound under water, for moves made elsewhere */\nvoid\nPM_ClientWater(pmove_t *pmove)\n{\n\tpm = pmove;\n'
        '#if !defined(DEDICATED_ONLY)\n\tPM_UpdateUnderwaterSfx();\n#endif\n}\n\n/* Old version of pmove */\n', 'NXRRC water')
    # What the game code offers.
    G = 'src/server/sv_game.c'
    rep(G, 'void\nSV_ShutdownGameProgs(void)\n',
        '/* NXRRC api: from the game code that is running, while it runs a map; NULL if it offers nothing */\n'
        'static const void *game_client_api;\n\nconst void *\nSV_GameClientAPI(void)\n{\n'
        '\treturn (ge && sv.state == ss_game) ? game_client_api : NULL;\n}\n\nvoid\nSV_ShutdownGameProgs(void)\n', 'NXRRC api')
    rep(G, '\tge->Shutdown();\n\tSys_UnloadGame();\n\tge = NULL;\n}\n',
        '\tgame_client_api = NULL; /* NXRRC api-end */\n\tge->Shutdown();\n\tSys_UnloadGame();\n\tge = NULL;\n}\n', 'NXRRC api-end')
    rep(G, '\tge->Init();\n\n\tCom_Printf("------------------------------------\\n\\n");\n',
        '\t{ /* NXRRC api-start */\n\t\textern void *Sys_GetGameSymbol(const char *name);\n'
        '\t\tconst void *(*api)(void) = (const void *(*)(void))Sys_GetGameSymbol("RRClientAPI");\n\n'
        '\t\tgame_client_api = api ? api() : NULL;\n\t}\n\n\tge->Init();\n\n\tCom_Printf("------------------------------------\\n\\n");\n', 'NXRRC api-start')
    rep('src/backends/unix/system.c', 'void *\nSys_GetGameAPI(void *parms)\n',
        '/* NXRRC symbol */\nvoid *\nSys_GetGameSymbol(const char *name)\n{\n\treturn game_library ? dlsym(game_library, name) : NULL;\n}\n\n'
        'void *\nSys_GetGameAPI(void *parms)\n', 'NXRRC symbol')
    # Bots, in the menu that starts a match.
    M = 'src/client/menu/menu.c'
    rep(M, 'static menulist_s s_rules_box;\n',
        'static menulist_s s_rules_box;\nstatic menulist_s s_bots_box; /* NXRRC bots-vars */\nstatic menulist_s s_botskill_box;\n', 'NXRRC bots-vars')
    rep(M, '\tCvar_SetValue("maxclients", ClampCvar(0, maxclients, maxclients));\n',
        '\tif (!Q_stricmp(Cvar_VariableString("nx_gamecode"), "id")) /* NXRRC bots-start */\n\t{\n'
        '\t\tconst int bots = (s_rules_box.curvalue == 1) ? 0 : s_bots_box.curvalue;\n\n'
        '\t\tCvar_SetValue("bot_minclients", bots ? bots + 1 : 0);\n\t\tCvar_SetValue("bot_skill", s_botskill_box.curvalue);\n\n'
        '\t\tif (maxclients < bots + 1)\n\t\t{\n\t\t\tmaxclients = bots + 1;\n\t\t}\n\t}\n\n'
        '\tCvar_SetValue("maxclients", ClampCvar(0, maxclients, maxclients));\n', 'NXRRC bots-start')
    rep(M, '\ty += 18;\n\ts_hostname_field.generic.type = MTYPE_FIELD;\n',
        '\tif (!Q_stricmp(Cvar_VariableString("nx_gamecode"), "id")) /* NXRRC bots-items */\n\t{\n'
        '\t\tstatic const char *bot_counts[] = {"none", "1", "2", "3", "4", "5", "6", "7", NULL};\n'
        '\t\tstatic const char *bot_skills[] = {"practice", "easy", "medium", "hard", "expert", "nightmare", NULL};\n\n'
        '\t\ty += 18;\n\t\ts_bots_box.generic.type = MTYPE_SPINCONTROL;\n\t\ts_bots_box.generic.name = "bots";\n'
        '\t\ts_bots_box.generic.x = 0;\n\t\ts_bots_box.generic.y = y;\n\t\ts_bots_box.itemnames = bot_counts;\n'
        '\t\ts_bots_box.curvalue = ClampCvar(0, 7, Cvar_VariableValue("bot_minclients") - 1);\n\n'
        '\t\ty += 10;\n\t\ts_botskill_box.generic.type = MTYPE_SPINCONTROL;\n\t\ts_botskill_box.generic.name = "bot skill";\n'
        '\t\ts_botskill_box.generic.x = 0;\n\t\ts_botskill_box.generic.y = y;\n\t\ts_botskill_box.itemnames = bot_skills;\n'
        '\t\ts_botskill_box.curvalue = Cvar_VariableString("bot_skill")[0] ? ClampCvar(0, 5, Cvar_VariableValue("bot_skill")) : 2;\n\t}\n\n'
        '\ty += 18;\n\ts_hostname_field.generic.type = MTYPE_FIELD;\n', 'NXRRC bots-items')
    rep(M, '\t\t\ts_rules_box.curvalue = 2;\n',
        '\t\t\ts_rules_box.curvalue = !Q_stricmp(Cvar_VariableString("nx_gamecode"), "id") ? 0 : 2; /* NXRRC rules */\n', 'NXRRC rules')
    rep(M, '\tMenu_AddItem(&s_startserver_menu, &s_hostname_field);\n',
        '\tif (!Q_stricmp(Cvar_VariableString("nx_gamecode"), "id")) /* NXRRC bots-add */\n\t{\n'
        '\t\tMenu_AddItem(&s_startserver_menu, &s_bots_box);\n\t\tMenu_AddItem(&s_startserver_menu, &s_botskill_box);\n\t}\n\n'
        '\tMenu_AddItem(&s_startserver_menu, &s_hostname_field);\n', 'NXRRC bots-add')
