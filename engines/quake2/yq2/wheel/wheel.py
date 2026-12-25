# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# wheel.py - the re-release's weapon and item wheels and weapon carousel, for Yamagi Quake II Remaster (apply_yq2.py)
# and for the other games built in (apply_zaero.py). See cl_wheel.c and g_wheel.c.
import os
import shutil

HERE = os.path.dirname(os.path.abspath(__file__))


def game(root, rep, folder, cmds, num_items):
    s = open(os.path.join(HERE, 'g_wheel.c')).read()
    s = s.replace('NXWHEEL_NUM_ITEMS', num_items)
    open(os.path.join(root, folder, 'g_wheel.c'), 'w').write(s)
    rep(cmds, '\tif (level.intermissiontime)\n\t{\n\t\treturn;\n\t}\n\n\tif (Q_stricmp(cmd, "use") == 0)\n',
        '\tif (level.intermissiontime)\n\t{\n\t\treturn;\n\t}\n\n'
        '\t{ /* NXWHEEL game */\n\t\textern qboolean Wheel_Command(edict_t *ent, const char *cmd);\n\n'
        '\t\tif (Wheel_Command(ent, cmd))\n\t\t{\n\t\t\treturn;\n\t\t}\n\t}\n\n'
        '\tif (Q_stricmp(cmd, "use") == 0)\n', 'NXWHEEL game')


def client(root, rep):
    shutil.copyfile(os.path.join(HERE, 'cl_wheel.c'), os.path.join(root, 'src/client/cl_wheel.c'))
    rep('CMakeLists.txt', '\t${CLIENT_SRC_DIR}/cl_inventory.c\n',
        '\t${CLIENT_SRC_DIR}/cl_inventory.c\n\t${CLIENT_SRC_DIR}/cl_wheel.c # NXWHEEL build-client\n', 'NXWHEEL build-client')
    rep('CMakeLists.txt', '\t${GAME_SRC_DIR}/g_target.c\n',
        '\t${GAME_SRC_DIR}/g_target.c\n\t${GAME_SRC_DIR}/g_wheel.c # NXWHEEL build-game\n', 'NXWHEEL build-game')
    rep('src/client/header/client.h', 'void CL_DrawInventory(void);\n',
        'void CL_DrawInventory(void);\n\n/* NXWHEEL decls: cl_wheel.c */\nvoid CL_WheelInit(void);\nvoid CL_WheelFrame(void);\n'
        'void CL_WheelDraw(void);\nqboolean CL_WheelStick(float x, float y);\nqboolean CL_WheelMouse(float x, float y);\n'
        'float CL_WheelTimeScale(void);\n', 'NXWHEEL decls')
    rep('src/client/cl_main.c', '\tCL_InitLocal();\n', '\tCL_InitLocal();\n\tCL_WheelInit(); /* NXWHEEL init */\n', 'NXWHEEL init')
    rep('src/client/cl_main.c', '\tif (renderframe)\n\t{\n\t\tVID_CheckChanges();\n',
        '\tif (renderframe)\n\t{\n\t\tCL_WheelFrame(); /* NXWHEEL frame */\n\t\tVID_CheckChanges();\n', 'NXWHEEL frame')
    rep('src/client/cl_screen.c', '\t\t\tSCR_DrawNet();\n\t\t\tSCR_CheckDrawCenterString();\n',
        '\t\t\tCL_WheelDraw(); /* NXWHEEL draw */\n\n\t\t\tSCR_DrawNet();\n\t\t\tSCR_CheckDrawCenterString();\n', 'NXWHEEL draw')
    # Slow motion: the world and the player's moves, not the frame rate.
    rep('src/client/cl_input.c', '\tcmd->msec = ms;\n\n\t// Update frame time for the next call\n',
        '\tif (CL_WheelTimeScale() < 1.0f) /* NXWHEEL msec */\n\t{\n\t\tms = (int)(ms * CL_WheelTimeScale() + 0.5f);\n\t}\n\n'
        '\tcmd->msec = ms;\n\n\t// Update frame time for the next call\n', 'NXWHEEL msec')
    rep('src/common/frame.c', '\trenderdelta += usec;\n\tclienttimedelta += usec;\n\tservertimedelta += usec;\n',
        '\trenderdelta += usec;\n\n\t{ /* NXWHEEL time: whole milliseconds, which is all that the clocks count in */\n'
        '\t\textern float CL_WheelTimeScale(void);\n\t\tstatic float rest;\n\t\tconst float scale = CL_WheelTimeScale();\n\n'
        '\t\tif (scale < 1.0f)\n\t\t{\n\t\t\trest += usec * scale;\n\t\t\tusec = (int)(rest / 1000.0f) * 1000;\n\t\t\trest -= usec;\n\t\t}\n\t}\n\n'
        '\tclienttimedelta += usec;\n\tservertimedelta += usec;\n', 'NXWHEEL time')
    # The right stick, the mouse and the gyro.
    M = 'src/client/input/sdl2.c'
    rep(M, '\tIN_UpdateExtraSpeed(cls.rframetime, outer_threshold, &joy);\n\n',
        '\tif (CL_WheelStick(joy.right.x, joy.right.y)) /* NXWHEEL stick */\n\t{\n\t\tjoy.right.x = joy.right.y = 0.0f;\n\t}\n\n'
        '\tIN_UpdateExtraSpeed(cls.rframetime, outer_threshold, &joy);\n\n', 'NXWHEEL stick')
    rep(M, '\told_mouse_x = mouse_x;\n\told_mouse_y = mouse_y;\n',
        '\told_mouse_x = mouse_x;\n\told_mouse_y = mouse_y;\n\n\tconst qboolean nx_wheel = CL_WheelMouse(mouse_x, mouse_y); /* NXWHEEL mouse */\n\n'
        '\tif (nx_wheel)\n\t{\n\t\tmouse_x = mouse_y = 0;\n\t}\n', 'NXWHEEL mouse')
    rep(M, '\t\tif (gyro_in.x || gyro_in.y)\n\t\t{\n\t\t\tconst float factor = cls.rframetime',
        '\t\tif ((gyro_in.x || gyro_in.y) && !nx_wheel) /* NXWHEEL gyro */\n\t\t{\n\t\t\tconst float factor = cls.rframetime', 'NXWHEEL gyro')
    # A text command left in the queue at a level change was taken for the start of a Heretic 2 demo's server, and the
    # game dropped to the console ("Server returned version ..."). 11 is svc_stufftext here.
    rep('src/client/cl_parse.c', '\t\t\telse if (cmd == 0x0b)\n\t\t\t{\n\t\t\t\tcls.serverProtocol = PROTOCOL_H2DEMO_VERSION;\n\t\t\t}\n',
        '\t\t\t/* NXWHEEL no-h2demo */\n', 'NXWHEEL no-h2demo')
    # A picture at any size, tinted and see-through.
    rep('src/client/vid/header/ref.h', '\tvoid 	(EXPORT *DrawPicScaledCol) (int x,',
        '\tvoid	(EXPORT *DrawPicTint) (float x, float y, float w, float h, const char *pic,\n'
        '\t\tfloat r, float g, float b, float a); /* NXWHEEL ref-tint */\n\tvoid 	(EXPORT *DrawPicScaledCol) (int x,', 'NXWHEEL ref-tint')
    rep('src/client/vid/header/ref.h', 'void Draw_StretchPic(int x, int y, int w, int h, const char *name);\n',
        'void Draw_StretchPic(int x, int y, int w, int h, const char *name);\n'
        'void Draw_PicTint(float x, float y, float w, float h, const char *name,\n\tfloat r, float g, float b, float a); /* NXWHEEL draw-tint-decl */\n',
        'NXWHEEL draw-tint-decl')
    rep('src/client/vid/vid.c', 'void\nDraw_PicScaled(int x, int y, const char *pic, float factor)\n',
        '/* NXWHEEL draw-tint */\nvoid\nDraw_PicTint(float x, float y, float w, float h, const char *name,\n\tfloat r, float g, float b, float a)\n{\n'
        '\tif (ref_active && re.DrawPicTint)\n\t{\n\t\tre.DrawPicTint(x, y, w, h, name, r, g, b, a);\n\t}\n}\n\n'
        'void\nDraw_PicScaled(int x, int y, const char *pic, float factor)\n', 'NXWHEEL draw-tint')
    V = 'src/client/refresh/vk/'
    rep(V + 'vk_main.c', '\trefexport.DrawPicScaledCol = RE_Draw_PicScaledCol;\n',
        '\trefexport.DrawPicScaledCol = RE_Draw_PicScaledCol;\n\t{ /* NXWHEEL vk-export */\n'
        '\t\textern void RE_Draw_PicTint(float x, float y, float w, float h, const char *name, float r, float g, float b, float a);\n'
        '\t\trefexport.DrawPicTint = RE_Draw_PicTint;\n\t}\n', 'NXWHEEL vk-export')
    rep(V + 'vk_draw.c', 'void\nRE_Draw_PicScaled(int x, int y, const char *name, float scale, const char *alttext)\n',
        '/* NXWHEEL vk-tint */\nvoid\nRE_Draw_PicTint(float x, float y, float w, float h, const char *name,\n\tfloat r, float g, float b, float a)\n{\n'
        '\tconst image_t *vk;\n\n\tif (!vk_frameStarted || !(vk = R_FindPic(name, (findimage_t)Vk_FindImage)))\n\t{\n\t\treturn;\n\t}\n\n'
        '\tif (vk->scrap)\n\t{\n\t\tVk_Scrap_Upload();\n\t}\n\n'
        '\tQVk_DrawTexRectTinted(x / vid.width, y / vid.height, w / vid.width, h / vid.height,\n'
        '\t\tvk->sl, vk->tl, vk->sh - vk->sl, vk->th - vk->tl,\n'
        '\t\tr * 1.5f, g * 1.5f, b * 1.5f, a, /* as bright as gl3_intensity_2D makes it in OpenGL */\n\t\t&vk->vk_texture);\n}\n\n'
        'void\nRE_Draw_PicScaled(int x, int y, const char *name, float scale, const char *alttext)\n', 'NXWHEEL vk-tint')
    # The shader of tinted pictures cuts out what is under two thirds of opacity (basic_tinted.vert, in this folder).
    for name, to in (('basic_tinted.vert', 'stuff/shaders/'), ('basic_tinted_vert.c', V + 'spirv/')):
        shutil.copyfile(os.path.join(HERE, name), os.path.join(root, to, name))
    G = 'src/client/refresh/gl3/'
    rep(G + 'gl3_main.c', '\tre.DrawPicScaledCol = GL3_Draw_PicScaledCol;\n',
        '\tre.DrawPicScaledCol = GL3_Draw_PicScaledCol;\n\t{ /* NXWHEEL gl3-export */\n'
        '\t\textern void GL3_Draw_PicTint(float x, float y, float w, float h, const char *name, float r, float g, float b, float a);\n'
        '\t\tre.DrawPicTint = GL3_Draw_PicTint;\n\t}\n', 'NXWHEEL gl3-export')
    rep(G + 'gl3_draw.c', 'void\nGL3_Draw_PicScaledCol(int x, int y,',
        '/* NXWHEEL gl3-tint */\nvoid\nGL3_Draw_PicTint(float x, float y, float w, float h, const char *name,\n\tfloat r, float g, float b, float a)\n{\n'
        '\tconst gl3image_t *gl = R_FindPic(name, (findimage_t)GL3_FindImage);\n\n\tif (!gl)\n\t{\n\t\treturn;\n\t}\n\n'
        '\tif (gl->scrap)\n\t{\n\t\tGL3_Scrap_Upload();\n\t}\n\n'
        '\tGL3_DrawCurrent2Dbatch(); /* what was drawn before goes first, without this blending */\n'
        '\tgl3state.uniCommonData.color = HMM_Vec4(r, g, b, a);\n\tGL3_UpdateUBOCommon();\n'
        '\tglEnable(GL_BLEND);\n\tglBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);\n'
        '\tGL3_UseProgram(gl3state.si2Dtinted.shaderProgram);\n\tGL3_Bind(gl->texnum);\n'
        '\tdrawTexturedRectangleNow(x, y, w, h, gl->sl, gl->tl, gl->sh, gl->th);\n'
        '\tglDisable(GL_BLEND);\n\tgl3state.uniCommonData.color = HMM_Vec4(1, 1, 1, 1);\n\tGL3_UpdateUBOCommon();\n}\n\n'
        'void\nGL3_Draw_PicScaledCol(int x, int y,', 'NXWHEEL gl3-tint')
    # See-through pictures come with an alpha under 1; the crosshair and the bloom keep the cut-out.
    rep(G + 'gl3_shaders.c', '\t\t\tif (texel.a <= 0.666)\n\t\t\t\tdiscard;\n\n\t\t\t// apply color tint\n\t\t\ttexel.rgb *= color.rgb;\n',
        '\t\t\t// NXWHEEL gl3-shader: an alpha under 1 asks for blending\n'
        '\t\t\tif (texel.a <= (color.a < 1.0 ? 0.01 : 0.666))\n\t\t\t\tdiscard;\n\n'
        '\t\t\ttexel.a *= color.a;\n\n\t\t\t// apply color tint\n\t\t\ttexel.rgb *= color.rgb;\n', 'NXWHEEL gl3-shader')
    # The controller's menu.
    A = 'src/client/menu/menu.c'
    s = open(os.path.join(root, A), encoding='latin-1').read()
    if 'NXWHEEL menu' not in s:
        old = '\t{"weapnext", "next weapon"},\n\t{"weapprev", "previous weapon"},\n'
        if s.count(old) != 3:
            raise SystemExit('NXWHEEL menu: %d' % s.count(old))
        s = s.replace(old, '\t{"+wheel", "weapon wheel"}, /* NXWHEEL menu */\n\t{"+wheel2", "item wheel"},\n'
                           '\t{"cl_weapnext", "next weapon (list)"},\n\t{"cl_weapprev", "previous weapon (list)"},\n' + old)
        open(os.path.join(root, A), 'w', encoding='latin-1').write(s)
