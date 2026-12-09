// Based on UZDoom's posix/sdl/i_input.cpp, posix/sdl/i_joystick.cpp.
// Copyright 2005-2016 Marisa Heit
// Copyright 2010-2016 Christoph Oelckers
// Copyright 2017-2025 GZDoom Maintainers and Contributors
// Copyright 2025-2026 UZDoom Maintainers and Contributors
// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_input.cpp - Switch 2: controllers, gyro, rumble and keyboard (replaces SDL's i_input.cpp and i_joystick.cpp)
#include <math.h>
#include <string.h>
#include <time.h>

#include "basics.h"
#include "c_buttons.h"
#include "c_cvars.h"
#include "d_eventbase.h"
#include "d_gui.h"
#include "engineerrors.h"
#include "i_interface.h"
#include "keydef.h"
#include "m_haptics.h"
#include "m_joy.h"
#include "tarray.h"
#include "v_video.h"
#include "dikeys.h"
#include "nx_hal.h"
#include <ctype.h>

bool GUICapture;

CVAR(Bool, use_mouse, true, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CUSTOM_CVARD(Int, joykey_stop_conflict, 0, CVAR_ARCHIVE|CVAR_GLOBALCONFIG, "unused on Switch")
{
	if (self < -1) self = -1;
	else if (self > 2) self = 2;
}

// Gyro: 0 off, 1 always, 2 only while ZL is held
CVAR(Int, nx_gyro, 1, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR(Float, nx_gyro_sens_x, 1.5f, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR(Float, nx_gyro_sens_y, 1.2f, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR(Bool, nx_gyro_invert_x, false, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR(Bool, nx_gyro_invert_y, false, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
// Turn axis: 0 = yaw, 1 = roll (steering-wheel style), 2 = both added
CVAR(Int, nx_gyro_turn_axis, 0, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR(Float, nx_gyro_deadzone, 1.0f, CVAR_ARCHIVE|CVAR_GLOBALCONFIG) // degrees/s
// Face buttons: 0 = by label (A confirms, Switch style), 1 = by position (Xbox style)
CVAR(Int, nx_abxy, 0, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)

EXTERN_CVAR(Bool, use_joystick)

static const EAxisCodes ControllerAxisCodes[][2] =
{
	{ AXIS_CODE_PAD_LTHUMB_RIGHT, AXIS_CODE_PAD_LTHUMB_LEFT },
	{ AXIS_CODE_PAD_LTHUMB_DOWN, AXIS_CODE_PAD_LTHUMB_UP },
	{ AXIS_CODE_PAD_RTHUMB_RIGHT, AXIS_CODE_PAD_RTHUMB_LEFT },
	{ AXIS_CODE_PAD_RTHUMB_DOWN, AXIS_CODE_PAD_RTHUMB_UP },
	{ AXIS_CODE_PAD_LTRIGGER, AXIS_CODE_NULL },
	{ AXIS_CODE_PAD_RTRIGGER, AXIS_CODE_NULL }
};

enum { AX_LX, AX_LY, AX_RX, AX_RY, AX_LT, AX_RT, AX_COUNT };

class NXJoystick : public IJoystickConfig
{
public:
	NXJoystick()
	{
		for (int i = 0; i < AX_COUNT; i++) Axes.Push({});
		SetDefaultConfig();
		M_LoadJoystickConfig(this);
	}
	~NXJoystick()
	{
		if (SettingsChanged) M_SaveJoystickConfig(this);
	}

	FString GetName() override { return nxhal_pad_name(); }
	float GetSensitivity() override { return Multiplier; }
	void SetSensitivity(float scale) override { SettingsChanged = true; Multiplier = scale; }
	bool HasHaptics() override { return true; }
	float GetHapticsStrength() override { return HapticsStrength; }
	void SetHapticsStrength(float s) override { SettingsChanged = true; HapticsStrength = clamp(s, 0.f, 2.f); }
	int GetNumAxes() override { return AX_COUNT; }
	float GetAxisDeadZone(int a) override { return Axes[a].DeadZone; }
	const char *GetAxisName(int a) override { return Axes[a].Name.GetChars(); }
	float GetAxisScale(int a) override { return Axes[a].Multiplier; }
	float GetAxisDigitalThreshold(int a) override { return Axes[a].DigitalThreshold; }
	EJoyCurve GetAxisResponseCurve(int a) override { return Axes[a].ResponseCurvePreset; }
	float GetAxisResponseCurvePoint(int a, int p) override { return unsigned(p) < 4 ? Axes[a].ResponseCurve.pts[p] : 0; }
	void SetAxisDeadZone(int a, float z) override { SettingsChanged = true; Axes[a].DeadZone = clamp(z, 0.f, 1.f); }
	void SetAxisScale(int a, float s) override { SettingsChanged = true; Axes[a].Multiplier = s; }
	void SetAxisDigitalThreshold(int a, float t) override { SettingsChanged = true; Axes[a].DigitalThreshold = t; }
	void SetAxisResponseCurve(int a, EJoyCurve preset) override
	{
		if (preset >= NUM_JOYCURVE || preset < JOYCURVE_CUSTOM) return;
		SettingsChanged = true;
		Axes[a].ResponseCurvePreset = preset;
		if (preset != JOYCURVE_CUSTOM) Axes[a].ResponseCurve = JOYCURVE[preset];
	}
	void SetAxisResponseCurvePoint(int a, int p, float v) override
	{
		if (unsigned(p) < 4) { SettingsChanged = true; Axes[a].ResponseCurvePreset = JOYCURVE_CUSTOM; Axes[a].ResponseCurve.pts[p] = v; }
	}
	bool GetEnabled() override { return Enabled; }
	void SetEnabled(bool e) override { SettingsChanged = true; Enabled = e; }
	bool AllowsEnabledInBackground() override { return false; }
	bool GetEnabledInBackground() override { return false; }
	void SetEnabledInBackground(bool) override {}
	bool IsSensitivityDefault() override { return Multiplier == JOYSENSITIVITY_DEFAULT; }
	bool IsHapticsStrengthDefault() override { return HapticsStrength == JOYHAPSTRENGTH_DEFAULT; }
	bool IsAxisDeadZoneDefault(int a) override { return Axes[a].DeadZone == JOYDEADZONE_DEFAULT; }
	bool IsAxisScaleDefault(int a) override { return Axes[a].Multiplier == JOYSENSITIVITY_DEFAULT; }
	bool IsAxisDigitalThresholdDefault(int a) override { return Axes[a].DigitalThreshold == DefaultThreshold(a); }
	bool IsAxisResponseCurveDefault(int a) override { return Axes[a].ResponseCurvePreset == JOYCURVE_DEFAULT; }
	FString GetIdentifier() override { return "NX:0"; }

	static float DefaultThreshold(int a)
	{
		switch (a)
		{
		case AX_LX: case AX_RX: return JOYTHRESH_STICK_X;
		case AX_LY: case AX_RY: return JOYTHRESH_STICK_Y;
		default: return JOYTHRESH_TRIGGER;
		}
	}

	void SetDefaultConfig() override
	{
		static const char *names[AX_COUNT] = { "Left Stick X", "Left Stick Y", "Right Stick X", "Right Stick Y", "ZL", "ZR" };
		for (int i = 0; i < AX_COUNT; i++)
		{
			Axes[i].Name = names[i];
			Axes[i].Value = 0;
			Axes[i].ButtonValue = 0;
			Axes[i].DeadZone = JOYDEADZONE_DEFAULT;
			Axes[i].Multiplier = JOYSENSITIVITY_DEFAULT;
			Axes[i].DigitalThreshold = DefaultThreshold(i);
			Axes[i].ResponseCurvePreset = JOYCURVE_DEFAULT;
			Axes[i].ResponseCurve = JOYCURVE[JOYCURVE_DEFAULT];
		}
	}

	void AddAxes(float joyaxes[NUM_AXIS_CODES])
	{
		for (int i = 0; i < AX_COUNT; ++i)
		{
			float v = float(Axes[i].Value * Multiplier * Axes[i].Multiplier);
			int code = AXIS_CODE_NULL;
			if (v > 0.0f) code = ControllerAxisCodes[i][0];
			else if (v < 0.0f) code = ControllerAxisCodes[i][1];
			if (code != AXIS_CODE_NULL) joyaxes[code] += fabsf(v);
		}
	}

	void Thumbstick(int i1, int i2, double v1, double v2, int base)
	{
		uint8_t buttonstate;
		Joy_ManageThumbstick(&v1, &v2, Axes[i1].DeadZone, Axes[i2].DeadZone,
			Axes[i1].DigitalThreshold, Axes[i2].DigitalThreshold,
			Axes[i1].ResponseCurve, Axes[i2].ResponseCurve, &buttonstate);
		Axes[i1].Value = v1;
		Axes[i2].Value = v2;
		Joy_GenerateButtonEvents(Axes[i1].ButtonValue, buttonstate, 4, base);
		Axes[i1].ButtonValue = buttonstate;
	}

	void Trigger(int i, double v, int base)
	{
		uint8_t buttonstate;
		v = Joy_ManageSingleAxis(v, Axes[i].DeadZone, Axes[i].DigitalThreshold, Axes[i].ResponseCurve, &buttonstate);
		Axes[i].Value = v;
		Joy_GenerateButtonEvents(Axes[i].ButtonValue, buttonstate, 1, base);
		Axes[i].ButtonValue = buttonstate;
	}

	void ProcessInput(const nx_pad &p)
	{
		Thumbstick(AX_LX, AX_LY, p.lx, p.ly, KEY_PAD_LTHUMB_RIGHT);
		Thumbstick(AX_RX, AX_RY, p.rx, p.ry, KEY_PAD_RTHUMB_RIGHT);
		Trigger(AX_LT, (p.buttons & NXB_ZL) ? 1.0 : 0.0, KEY_PAD_LTRIGGER);
		Trigger(AX_RT, (p.buttons & NXB_ZR) ? 1.0 : 0.0, KEY_PAD_RTRIGGER);
	}

	void Rumble(float high_freq, float low_freq)
	{
		nxhal_rumble(low_freq * HapticsStrength, high_freq * HapticsStrength);
	}

	struct AxisInfo
	{
		FString Name;
		float DeadZone;
		float Multiplier;
		float DigitalThreshold;
		EJoyCurve ResponseCurvePreset;
		CubicBezier ResponseCurve;
		double Value;
		uint8_t ButtonValue;
	};
	TArray<AxisInfo> Axes;
	float Multiplier = JOYSENSITIVITY_DEFAULT;
	float HapticsStrength = JOYHAPSTRENGTH_DEFAULT;
	bool Enabled = true;
	bool SettingsChanged = false;
};

static NXJoystick *Pad;
static uint32_t OldButtons;

// Digital buttons -> engine keys
static void PostButtons(uint32_t now)
{
	struct Map { uint32_t bit; int key_letter; int key_position; };
	static const Map map[] =
	{
		{ NXB_A, KEY_PAD_A, KEY_PAD_B },
		{ NXB_B, KEY_PAD_B, KEY_PAD_A },
		{ NXB_X, KEY_PAD_X, KEY_PAD_Y },
		{ NXB_Y, KEY_PAD_Y, KEY_PAD_X },
		{ NXB_L, KEY_PAD_LSHOULDER, KEY_PAD_LSHOULDER },
		{ NXB_R, KEY_PAD_RSHOULDER, KEY_PAD_RSHOULDER },
		{ NXB_PLUS, KEY_PAD_START, KEY_PAD_START },
		{ NXB_MINUS, KEY_PAD_BACK, KEY_PAD_BACK },
		{ NXB_LSTICK, KEY_PAD_LTHUMB, KEY_PAD_LTHUMB },
		{ NXB_RSTICK, KEY_PAD_RTHUMB, KEY_PAD_RTHUMB },
		{ NXB_UP, KEY_PAD_DPAD_UP, KEY_PAD_DPAD_UP },
		{ NXB_DOWN, KEY_PAD_DPAD_DOWN, KEY_PAD_DPAD_DOWN },
		{ NXB_LEFT, KEY_PAD_DPAD_LEFT, KEY_PAD_DPAD_LEFT },
		{ NXB_RIGHT, KEY_PAD_DPAD_RIGHT, KEY_PAD_DPAD_RIGHT },
		{ NXB_SL, KEY_PAD_PADDLE1, KEY_PAD_PADDLE1 },
		{ NXB_SR, KEY_PAD_PADDLE2, KEY_PAD_PADDLE2 },
	};
	uint32_t changed = now ^ OldButtons;
	if (!changed) return;
	for (const Map &m : map)
	{
		if (changed & m.bit)
		{
			event_t ev = {};
			ev.type = (now & m.bit) ? EV_KeyDown : EV_KeyUp;
			ev.data1 = nx_abxy ? m.key_position : m.key_letter;
			if (use_joystick && Pad && Pad->Enabled) D_PostEvent(&ev);
		}
	}
	OldButtons = now;
}

// Gyro -> view, like a precise mouse
static uint64_t LastGyroTick;
static double GyroRestX, GyroRestY;

static uint64_t Ticks() { uint64_t t; asm volatile("mrs %0, cntpct_el0":"=r"(t)); return t; }
static uint64_t TickFreq() { uint64_t f; asm volatile("mrs %0, cntfrq_el0":"=r"(f)); return f; }

static void GyroTick(const nx_pad &p)
{
	uint64_t now = Ticks();
	double dt = LastGyroTick ? double(now - LastGyroTick) / double(TickFreq()) : 0.0;
	LastGyroTick = now;
	if (dt <= 0.0 || dt > 0.1) return;

	if (nx_gyro == 0 || GUICapture) { GyroRestX = GyroRestY = 0; return; }
	if (nx_gyro == 2 && !(p.buttons & NXB_ZL)) { GyroRestX = GyroRestY = 0; return; }

	float yaw, pitch, roll;
	if (!nxhal_read_gyro(&yaw, &pitch, &roll)) return;

	float turn = nx_gyro_turn_axis == 1 ? -roll : (nx_gyro_turn_axis == 2 ? yaw - roll : yaw);
	float dz = nx_gyro_deadzone;
	if (fabsf(turn) < dz) turn = 0;
	if (fabsf(pitch) < dz) pitch = 0;
	if (turn == 0 && pitch == 0) return;

	// degrees -> engine angle units (65536 = 360), / 16 (the engine multiplies mouse input by 16)
	const double unitsPerDeg = 65536.0 / 360.0 / 16.0;
	double dx = -turn * dt * nx_gyro_sens_x * unitsPerDeg;
	double dy = pitch * dt * nx_gyro_sens_y * unitsPerDeg;
	if (nx_gyro_invert_x) dx = -dx;
	if (nx_gyro_invert_y) dy = -dy;

	// Keep the remainder so slow turns are not lost to rounding.
	dx += GyroRestX; dy += GyroRestY;
	double ix = trunc(dx * 16.0) / 16.0, iy = trunc(dy * 16.0) / 16.0;
	GyroRestX = dx - ix; GyroRestY = dy - iy;
	if (ix == 0 && iy == 0) return;

	event_t ev = {};
	ev.type = EV_Mouse;
	ev.x = float(ix);
	ev.y = float(iy);
	D_PostEvent(&ev);
}

// USB or Bluetooth keyboard (handy for the engine console)
static uint8_t OldKeys[32];

// Keyboard HID usage codes -> engine DIK codes (and a character for text input)
static int HidToGameKey(int hid, uint32_t mods, int *ch)
{
	*ch = 0;
	bool shift = (mods & (1 << 1)) != 0; // HidKeyboardModifier_Shift
	static const uint8_t letters[26] = {
		DIK_A, DIK_B, DIK_C, DIK_D, DIK_E, DIK_F, DIK_G, DIK_H, DIK_I, DIK_J, DIK_K, DIK_L, DIK_M,
		DIK_N, DIK_O, DIK_P, DIK_Q, DIK_R, DIK_S, DIK_T, DIK_U, DIK_V, DIK_W, DIK_X, DIK_Y, DIK_Z };
	static const uint8_t digits[10] = { DIK_1, DIK_2, DIK_3, DIK_4, DIK_5, DIK_6, DIK_7, DIK_8, DIK_9, DIK_0 };
	if (hid >= 0x04 && hid <= 0x1d) { int c = 'a' + hid - 0x04; *ch = shift ? c - 32 : c; return letters[hid - 0x04]; }
	if (hid >= 0x1e && hid <= 0x27)
	{
		static const char dg[] = "1234567890", sh[] = "!@#$%^&*()";
		*ch = shift ? sh[hid - 0x1e] : dg[hid - 0x1e];
		return digits[hid - 0x1e];
	}
	if (hid >= 0x3a && hid <= 0x45) return DIK_F1 + (hid - 0x3a) + (hid >= 0x44 ? (DIK_F11 - DIK_F1 - 10) : 0);
	switch (hid)
	{
	case 0x28: return DIK_RETURN;
	case 0x29: return DIK_ESCAPE;
	case 0x2a: return DIK_BACK;
	case 0x2b: return DIK_TAB;
	case 0x2c: *ch = ' '; return DIK_SPACE;
	case 0x2d: *ch = shift ? '_' : '-'; return DIK_MINUS;
	case 0x2e: *ch = shift ? '+' : '='; return DIK_EQUALS;
	case 0x2f: *ch = shift ? '{' : '['; return DIK_LBRACKET;
	case 0x30: *ch = shift ? '}' : ']'; return DIK_RBRACKET;
	case 0x33: *ch = shift ? ':' : ';'; return DIK_SEMICOLON;
	case 0x34: *ch = shift ? '"' : '\''; return DIK_APOSTROPHE;
	case 0x35: return DIK_GRAVE;
	case 0x36: *ch = shift ? '<' : ','; return DIK_COMMA;
	case 0x37: *ch = shift ? '>' : '.'; return DIK_PERIOD;
	case 0x38: *ch = shift ? '?' : '/'; return DIK_SLASH;
	case 0x4f: return DIK_RIGHT;
	case 0x50: return DIK_LEFT;
	case 0x51: return DIK_DOWN;
	case 0x52: return DIK_UP;
	case 0xe0: return DIK_LCONTROL;
	case 0xe1: return DIK_LSHIFT;
	case 0xe2: return DIK_LMENU;
	default: return 0;
	}
}

static void KeyboardTick()
{
	uint8_t keys[16];
	uint32_t mods;
	int n = nxhal_read_keyboard(keys, 16, &mods);
	uint8_t now[32] = {};
	for (int i = 0; i < n; i++) now[keys[i] / 8] |= 1 << (keys[i] % 8);
	for (int k = 0; k < 256; k++)
	{
		bool was = OldKeys[k / 8] & (1 << (k % 8)), is = now[k / 8] & (1 << (k % 8));
		if (was == is) continue;
		int ch;
		int gk = HidToGameKey(k, mods, &ch);
		if (!gk) continue;
		event_t ev = {};
		if (GUICapture)
		{
			ev.type = EV_GUI_Event;
			ev.subtype = is ? EV_GUI_KeyDown : EV_GUI_KeyUp;
			switch (gk)
			{
			case DIK_RETURN: ev.data1 = GK_RETURN; break;
			case DIK_ESCAPE: ev.data1 = GK_ESCAPE; break;
			case DIK_BACK: ev.data1 = GK_BACKSPACE; break;
			case DIK_TAB: ev.data1 = GK_TAB; break;
			case DIK_UP: ev.data1 = GK_UP; break;
			case DIK_DOWN: ev.data1 = GK_DOWN; break;
			case DIK_LEFT: ev.data1 = GK_LEFT; break;
			case DIK_RIGHT: ev.data1 = GK_RIGHT; break;
			default: ev.data1 = ch ? toupper(ch) : 0; break;
			}
			if (!ev.data1 && !(is && ch)) continue;
			D_PostEvent(&ev);
			if (is && ch)
			{
				event_t c = {};
				c.type = EV_GUI_Event;
				c.subtype = EV_GUI_Char;
				c.data1 = ch;
				D_PostEvent(&c);
			}
		}
		else
		{
			ev.type = is ? EV_KeyDown : EV_KeyUp;
			ev.data1 = gk;
			ev.data2 = ch;
			D_PostEvent(&ev);
		}
	}
	memcpy(OldKeys, now, sizeof OldKeys);
}

// ------------------------------------------------------------------ engine interface

static void I_CheckGUICapture()
{
	bool wantCapt = sysCallbacks.WantGuiCapture && sysCallbacks.WantGuiCapture();
	if (wantCapt != GUICapture)
	{
		GUICapture = wantCapt;
		if (wantCapt) buttonMap.ResetButtonStates();
	}
}

void I_SetMouseCapture() {}
void I_ReleaseMouseCapture() {}

static nx_pad CurrentPad;

void I_GetEvent()
{
	nxhal_read_pad(&CurrentPad);
	PostButtons(CurrentPad.buttons);
	KeyboardTick();
}

void I_StartTic()
{
	if (!nxhal_applet_loop())
		throw CExitEvent(0);
	I_CheckGUICapture();
	I_GetEvent();
	GyroTick(CurrentPad);
	Joy_RumbleTick();
}

void I_StartFrame()
{
	if (use_joystick && Pad && Pad->Enabled)
		Pad->ProcessInput(CurrentPad);
}

void I_StartupJoysticks()
{
	nxhal_input_init();
	if (!Pad) Pad = new NXJoystick();
}

void I_ShutdownInput()
{
	nxhal_rumble(0, 0);
	delete Pad;
	Pad = nullptr;
}

void I_GetJoysticks(TArray<IJoystickConfig *> &sticks)
{
	sticks.Clear();
	if (Pad)
	{
		M_LoadJoystickConfig(Pad);
		sticks.Push(Pad);
	}
}

void I_GetAxes(float axes[NUM_AXIS_CODES])
{
	for (int i = 0; i < NUM_AXIS_CODES; ++i) axes[i] = 0.0f;
	if (use_joystick && Pad && Pad->Enabled) Pad->AddAxes(axes);
}

void I_Rumble(double high_freq, double low_freq, double left_trig, double right_trig)
{
	if (!use_joystick || !Pad || !Pad->Enabled) return;
	Pad->Rumble(float(high_freq), float(low_freq));
}

void I_JoyConsumeEvent(int instanceID, event_t *event)
{
	D_PostEvent(event);
}

IJoystickConfig *I_UpdateDeviceList()
{
	return NULL;
}
