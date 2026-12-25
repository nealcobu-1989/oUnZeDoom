/*
Copyright (C) 2026 oUnZe contributors (Switch 2 port)

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

// q2_input.c - controllers, gyro and keyboard for Q2PRO on Switch 2.
// - Buttons are keys (PAD_A ... PAD_DOWN, added to Q2PRO's key list by apply_q2.py), bound like any key and shown in
//   Q2PRO's key menu. In menus and the console they act as arrows, Enter and Escape instead.
// - The left stick moves and strafes in proportion to the tilt; the right stick and the gyro turn the view, in
//   degrees, straight into the view angles (nxq2_pad_move, called from CL_UpdateCmd).
// - A USB or Bluetooth keyboard works as on a PC (HID usage codes to Q2PRO keys).

#include "shared/shared.h"
#include "common/cmd.h"
#include "common/common.h"
#include "common/cvar.h"
#include "client.h"      // Q2PRO's src/client/client.h (cls, cl)
#include "system/system.h"

#include <math.h>
#include <time.h>

#include "q2_nx.h"

nxq2_options_t nxq2_opt = { 0, 0, 1, 1.0f, 0, 1.0f, 0, 1 };

static uint32_t s_prev;             // buttons held last frame (NXB_*)
static int s_menu_keys[32];         // the key each button sent when pressed, so its release matches
static uint64_t s_last_tick;
static float s_gyro_yaw, s_gyro_pitch;  // degrees turned since the last command
static int s_stick_dir, s_stick_next;   // left stick as arrows in menus: which, and when it repeats
static uint8_t s_kb_prev[256];

static cvar_t *nx_gyro, *nx_gyro_sens, *nx_invert_y, *nx_look_speed, *nx_stick_deadzone;
static cvar_t *cl_forwardspeed_v, *cl_sidespeed_v, *cl_run_v;

static void init_cvars(void);
static float deadzone(float v);
static bool in_menu(void);

static const struct { uint32_t bit; int key; } s_buttons[] = {
    { NXB_A, K_PAD_A }, { NXB_B, K_PAD_B }, { NXB_X, K_PAD_X }, { NXB_Y, K_PAD_Y },
    { NXB_L, K_PAD_L }, { NXB_R, K_PAD_R }, { NXB_ZL, K_PAD_ZL }, { NXB_ZR, K_PAD_ZR },
    { NXB_LSTICK, K_PAD_LSTICK }, { NXB_RSTICK, K_PAD_RSTICK },
    { NXB_PLUS, K_ESCAPE }, { NXB_MINUS, K_PAD_MINUS },
    { NXB_UP, K_PAD_UP }, { NXB_DOWN, K_PAD_DOWN }, { NXB_LEFT, K_PAD_LEFT }, { NXB_RIGHT, K_PAD_RIGHT },
    { NXB_SL, K_PAD_SL }, { NXB_SR, K_PAD_SR },
};

// The controller bindings, the ReRelease's own gamepad scheme (its default.cfg) by button position: ZR fires, ZL and
// the bottom button (B) jump, the right button (A) and a stick click crouch, the left button (Y) opens the field
// computer, the D-pad left/right change weapon. Q2PRO has no weapon and item wheels, so R/L change weapon, X uses
// the selected item, Minus opens the inventory and the D-pad up/down pick an item. nx_pad_layout counts the scheme:
// a config.cfg saved with an older one gets these bindings again once (see nxq2_after_config).
#define NXQ2_PAD_LAYOUT 2
static const char s_binds[] =
    "bind PAD_ZR +attack\n"
    "bind PAD_ZL +moveup\n"
    "bind PAD_B +moveup\n"
    "bind PAD_A +movedown\n"
    "bind PAD_Y \"cmd help\"\n"
    "bind PAD_X invuse\n"
    "bind PAD_L weapprev\n"
    "bind PAD_R weapnext\n"
    "bind PAD_LEFT weapprev\n"
    "bind PAD_RIGHT weapnext\n"
    "bind PAD_UP invnext\n"
    "bind PAD_DOWN invprev\n"
    "bind PAD_MINUS inven\n"
    "bind PAD_LSTICK +movedown\n"
    "bind PAD_RSTICK centerview\n"
    "bind PAD_SL weapprev\n"
    "bind PAD_SR weapnext\n";

// The settings a handheld needs. Run after default.cfg and before config.cfg, so the player's own bindings and
// settings (saved in config.cfg) win.
static const char s_defaults[] =
    "set cl_run 1\n"
    "set freelook 1\n"
    "set s_khz 48\n"
    "set s_driver nx\n"
    "set vid_driver nx\n"
    "set vid_fullscreen 1\n"
    "set gl_swapinterval 1\n";

void nxq2_exec_defaults(bool game_change)
{
    (void)game_change;
    Cbuf_AddText(&cmd_buffer, s_binds);
    Cbuf_AddText(&cmd_buffer, s_defaults);
    Cbuf_Execute(&cmd_buffer);
}

// After config.cfg: a config saved with an older controller scheme (or none) gets the current bindings once.
void nxq2_after_config(void)
{
    cvar_t *layout = Cvar_Get("nx_pad_layout", "0", CVAR_ARCHIVE);
    if (layout->integer >= NXQ2_PAD_LAYOUT)
        return;
    Com_Printf("Controller: the ReRelease button scheme (layout %d)\n", NXQ2_PAD_LAYOUT);
    Cbuf_AddText(&cmd_buffer, s_binds);
    Cbuf_Execute(&cmd_buffer);
    Cvar_SetInteger(layout, NXQ2_PAD_LAYOUT, FROM_CODE);
}

// The left stick's movement for the command sent to the server (CL_FinalizeCmd rebuilds it from the keys alone,
// so without this the player aimed and fired but never walked: console test).
void nxq2_pad_finalize(float *move)
{
    init_cvars();
    if (in_menu() || cls.state != ca_active)
        return;
    nx_pad p;
    nxhal_read_pad(&p);
    float run = cl_run_v->integer ? 2.0f : 1.0f;   // the stick click crouches now (ReRelease scheme)
    move[0] -= deadzone(p.ly) * cl_forwardspeed_v->value * run;
    move[1] += deadzone(p.lx) * cl_sidespeed_v->value * run;
}

static void init_cvars(void)
{
    if (nx_gyro)
        return;
    char v[32];
    Q_snprintf(v, sizeof(v), "%d", nxq2_opt.gyro);
    nx_gyro = Cvar_Get("nx_gyro", v, CVAR_ARCHIVE);             // 0 off, 1 always, 2 while ZL is held
    Q_snprintf(v, sizeof(v), "%.2f", nxq2_opt.gyro_sens);
    nx_gyro_sens = Cvar_Get("nx_gyro_sens", v, CVAR_ARCHIVE);
    Q_snprintf(v, sizeof(v), "%d", nxq2_opt.invert_y);
    nx_invert_y = Cvar_Get("nx_invert_y", v, CVAR_ARCHIVE);
    Q_snprintf(v, sizeof(v), "%.0f", 180.0f * nxq2_opt.stick_sens);
    nx_look_speed = Cvar_Get("nx_look_speed", v, CVAR_ARCHIVE); // degrees per second, stick fully tilted
    nx_stick_deadzone = Cvar_Get("nx_stick_deadzone", "0.15", CVAR_ARCHIVE);
    cl_forwardspeed_v = Cvar_Get("cl_forwardspeed", "200", 0);
    cl_sidespeed_v = Cvar_Get("cl_sidespeed", "200", 0);
    cl_run_v = Cvar_Get("cl_run", "1", CVAR_ARCHIVE);
    // The launcher's choices are applied every start (they override what config.cfg saved).
    Cvar_SetInteger(nx_gyro, nxq2_opt.gyro, FROM_CODE);
    Cvar_SetValue(nx_gyro_sens, nxq2_opt.gyro_sens, FROM_CODE);
    Cvar_SetInteger(nx_invert_y, nxq2_opt.invert_y, FROM_CODE);
    Cvar_SetValue(nx_look_speed, 180.0f * nxq2_opt.stick_sens, FROM_CODE);
}

static float deadzone(float v)
{
    float dz = nx_stick_deadzone ? nx_stick_deadzone->value : 0.15f;
    float a = fabsf(v);
    if (a <= dz)
        return 0;
    a = (a - dz) / (1 - dz);
    return v < 0 ? -a * a : a * a;  // squared: fine aim near the centre
}

static bool in_menu(void)
{
    return Key_GetDest() & (KEY_MENU | KEY_CONSOLE);
}

// In menus: A (B in the Xbox layout) confirms, the other goes back; the D-pad and the left stick are arrows.
static int menu_key(uint32_t bit)
{
    uint32_t ok = nxq2_opt.abxy ? NXB_B : NXB_A, back = nxq2_opt.abxy ? NXB_A : NXB_B;
    if (bit == ok) return K_ENTER;
    if (bit == back) return K_ESCAPE;
    switch (bit) {
    case NXB_UP: return K_UPARROW;
    case NXB_DOWN: return K_DOWNARROW;
    case NXB_LEFT: return K_LEFTARROW;
    case NXB_RIGHT: return K_RIGHTARROW;
    case NXB_PLUS: return K_ESCAPE;
    case NXB_Y: return K_BACKSPACE;
    case NXB_L: return K_PGUP;
    case NXB_R: return K_PGDN;
    default: return 0;
    }
}

static void buttons(const nx_pad *p, unsigned now)
{
    bool menu = in_menu();
    for (int i = 0; i < (int)q_countof(s_buttons); i++) {
        uint32_t bit = s_buttons[i].bit;
        bool down = p->buttons & bit, was = s_prev & bit;
        if (down && !was) {
            int key = menu ? menu_key(bit) : s_buttons[i].key;
            s_menu_keys[i] = key;
            if (key)
                Key_Event(key, true, now);
        } else if (!down && was) {
            if (s_menu_keys[i])
                Key_Event(s_menu_keys[i], false, now);
            s_menu_keys[i] = 0;
        }
    }
    s_prev = p->buttons;

    // the left stick as arrows in menus, repeating while held
    if (menu) {
        int dir = 0;
        if (p->ly < -0.6f) dir = K_UPARROW;
        else if (p->ly > 0.6f) dir = K_DOWNARROW;
        else if (p->lx < -0.6f) dir = K_LEFTARROW;
        else if (p->lx > 0.6f) dir = K_RIGHTARROW;
        if (dir != s_stick_dir) {
            if (s_stick_dir)
                Key_Event(s_stick_dir, false, now);
            s_stick_dir = dir;
            if (dir) {
                Key_Event(dir, true, now);
                s_stick_next = now + 400;
            }
        } else if (dir && (int)(now - s_stick_next) >= 0) {
            Key_Event(dir, true, now);
            s_stick_next = now + 120;
        }
    } else if (s_stick_dir) {
        Key_Event(s_stick_dir, false, now);
        s_stick_dir = 0;
    }
}

// HID keyboard usage codes (USB HID Usage Tables, page 7) to Q2PRO keys.
static int hid_to_key(int u, bool shift)
{
    if (u >= 0x04 && u <= 0x1d) return 'a' + (u - 0x04);
    if (u >= 0x1e && u <= 0x26) return '1' + (u - 0x1e);
    if (u == 0x27) return '0';
    if (u >= 0x3a && u <= 0x45) return K_F1 + (u - 0x3a);
    switch (u) {
    case 0x28: return K_ENTER;
    case 0x29: return K_ESCAPE;
    case 0x2a: return K_BACKSPACE;
    case 0x2b: return K_TAB;
    case 0x2c: return K_SPACE;
    case 0x2d: return '-';
    case 0x2e: return '=';
    case 0x2f: return '[';
    case 0x30: return ']';
    case 0x31: return '\\';
    case 0x33: return ';';
    case 0x34: return '\'';
    case 0x35: return shift ? '~' : '`';
    case 0x36: return ',';
    case 0x37: return '.';
    case 0x38: return '/';
    case 0x39: return K_CAPSLOCK;
    case 0x46: return K_PRINTSCREEN;
    case 0x47: return K_SCROLLOCK;
    case 0x48: return K_PAUSE;
    case 0x49: return K_INS;
    case 0x4a: return K_HOME;
    case 0x4b: return K_PGUP;
    case 0x4c: return K_DEL;
    case 0x4d: return K_END;
    case 0x4e: return K_PGDN;
    case 0x4f: return K_RIGHTARROW;
    case 0x50: return K_LEFTARROW;
    case 0x51: return K_DOWNARROW;
    case 0x52: return K_UPARROW;
    case 0x53: return K_NUMLOCK;
    case 0x54: return K_KP_SLASH;
    case 0x55: return K_KP_MULTIPLY;
    case 0x56: return K_KP_MINUS;
    case 0x57: return K_KP_PLUS;
    case 0x58: return K_KP_ENTER;
    case 0x59: return K_KP_END;
    case 0x5a: return K_KP_DOWNARROW;
    case 0x5b: return K_KP_PGDN;
    case 0x5c: return K_KP_LEFTARROW;
    case 0x5d: return K_KP_5;
    case 0x5e: return K_KP_RIGHTARROW;
    case 0x5f: return K_KP_HOME;
    case 0x60: return K_KP_UPARROW;
    case 0x61: return K_KP_PGUP;
    case 0x62: return K_KP_INS;
    case 0x63: return K_KP_DEL;
    case 0x64: return K_102ND;
    case 0x65: return K_MENU;
    case 0xe0: return K_LCTRL;
    case 0xe1: return K_LSHIFT;
    case 0xe2: return K_LALT;
    case 0xe3: return K_LWINKEY;
    case 0xe4: return K_RCTRL;
    case 0xe5: return K_RSHIFT;
    case 0xe6: return K_RALT;
    case 0xe7: return K_RWINKEY;
    default: return 0;
    }
}

static void keyboard(unsigned now)
{
    uint8_t keys[64], cur[256] = { 0 };
    uint32_t mods;
    int n = nxhal_read_keyboard(keys, (int)sizeof(keys), &mods);
    for (int i = 0; i < n; i++)
        cur[keys[i]] = 1;
    // modifiers come as bits; HID usages 0xe0..0xe7 in the same order (libnx: Control, Shift, Alt, Gui; left, right)
    static const uint32_t modbits[8] = { 1u << 0, 1u << 1, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 6, 1u << 7 };
    for (int i = 0; i < 8; i++)
        if (mods & modbits[i])
            cur[0xe0 + i] = 1;
    bool shift = cur[0xe1] || cur[0xe5];
    for (int u = 4; u < 256; u++) {
        if (cur[u] == s_kb_prev[u])
            continue;
        int key = hid_to_key(u, shift);
        if (key)
            Key_Event2(key, cur[u], now);
        s_kb_prev[u] = cur[u];
    }
}

void nxq2_pump_input(void)
{
    init_cvars();
    unsigned now = Sys_Milliseconds();
    nx_pad p;
    nxhal_read_pad(&p);
    buttons(&p, now);
    keyboard(now);

    // the gyro, integrated over the time since the last read
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t t = (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
    float dt = s_last_tick ? (t - s_last_tick) * 1e-9f : 0;
    s_last_tick = t;
    if (dt > 0.1f)
        dt = 0.1f;
    int mode = nx_gyro->integer;
    float yaw, pitch, roll;
    if (mode && (mode != 2 || (p.buttons & NXB_ZL)) && !in_menu() && nxhal_read_gyro(&yaw, &pitch, &roll)) {
        float s = nx_gyro_sens->value;
        if (fabsf(yaw) > 1.0f)      // degrees/s: hand tremor stays out
            s_gyro_yaw += yaw * dt * s;
        if (fabsf(pitch) > 1.0f)
            s_gyro_pitch += pitch * dt * s * (nx_invert_y->integer ? -1 : 1);
    }
}

void nxq2_pad_move(float *move, float *angles, int msec)
{
    init_cvars();
    if (in_menu() || cls.state != ca_active) {
        s_gyro_yaw = s_gyro_pitch = 0;
        return;
    }
    nx_pad p;
    nxhal_read_pad(&p);
    float run = cl_run_v->integer ? 2.0f : 1.0f;   // the stick click crouches now (ReRelease scheme)
    move[0] -= deadzone(p.ly) * cl_forwardspeed_v->value * run;
    move[1] += deadzone(p.lx) * cl_sidespeed_v->value * run;

    float speed = nx_look_speed->value * msec * 0.001f;
    angles[YAW] -= deadzone(p.rx) * speed;
    angles[PITCH] += deadzone(p.ry) * speed * (nx_invert_y->integer ? -1 : 1);

    angles[YAW] += s_gyro_yaw;
    angles[PITCH] -= s_gyro_pitch;
    s_gyro_yaw = s_gyro_pitch = 0;
}

void nxq2_input_shutdown(void)
{
    nxhal_rumble(0, 0);
}
