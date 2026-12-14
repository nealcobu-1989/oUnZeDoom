/* libounze - controllers, motion sensors, rumble and keyboard.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#include <switch.h>
#include <string.h>
#include "ounze/ounze.h"

static PadState s_pad;
static bool s_ready;
static HidSixAxisSensorHandle s_six_handheld, s_six_pro, s_six_pair[2];
static HidVibrationDeviceHandle s_vib_handheld[2], s_vib_pro[2], s_vib_pair[2];
static bool s_vib_handheld_ok, s_vib_pro_ok, s_vib_pair_ok;

void ounze_input_init(void)
{
	if (s_ready) return;
	padConfigureInput(1, HidNpadStyleSet_NpadStandard);
	padInitializeDefault(&s_pad);
	hidInitializeKeyboard();
	if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&s_six_handheld, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld)))
		hidStartSixAxisSensor(s_six_handheld);
	if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&s_six_pro, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey)))
		hidStartSixAxisSensor(s_six_pro);
	if (R_SUCCEEDED(hidGetSixAxisSensorHandles(s_six_pair, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual)))
	{
		hidStartSixAxisSensor(s_six_pair[0]);
		hidStartSixAxisSensor(s_six_pair[1]);
	}
	s_vib_handheld_ok = R_SUCCEEDED(hidInitializeVibrationDevices(s_vib_handheld, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld));
	s_vib_pro_ok = R_SUCCEEDED(hidInitializeVibrationDevices(s_vib_pro, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey));
	s_vib_pair_ok = R_SUCCEEDED(hidInitializeVibrationDevices(s_vib_pair, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual));
	s_ready = true;
	ounze_log("Controllers ready (rumble: handheld %d, pro %d, joy-con pair %d)\n", s_vib_handheld_ok, s_vib_pro_ok, s_vib_pair_ok);
}

static int style_now(void)
{
	u32 hh = hidGetNpadStyleSet(HidNpadIdType_Handheld);
	u32 p1 = hidGetNpadStyleSet(HidNpadIdType_No1);
	if (p1 & HidNpadStyleTag_NpadFullKey) return OUNZE_PAD_PRO;
	if (p1 & HidNpadStyleTag_NpadJoyDual) return OUNZE_PAD_JOYCON_PAIR;
	if (hh & HidNpadStyleTag_NpadHandheld) return OUNZE_PAD_HANDHELD;
	if (p1) return OUNZE_PAD_OTHER;
	return OUNZE_PAD_NONE;
}

const char *ounze_pad_name(void)
{
	switch (style_now())
	{
	case OUNZE_PAD_HANDHELD: return OUNZE_SYSTEM_NAME " (handheld)";
	case OUNZE_PAD_PRO: return "Pro Controller";
	case OUNZE_PAD_JOYCON_PAIR: return "Joy-Con";
	default: return "Switch controller";
	}
}

static float axis(s32 v)
{
	float f = (float)v / 32767.f;
	return f > 1.f ? 1.f : f < -1.f ? -1.f : f;
}

void ounze_pad_read(ounze_pad *o)
{
	memset(o, 0, sizeof *o);
	if (!s_ready) return;
	padUpdate(&s_pad);
	u64 b = padGetButtons(&s_pad);
	static const struct { u64 hid; uint32_t ours; } map[] = {
		{ HidNpadButton_A, OUNZE_B_A }, { HidNpadButton_B, OUNZE_B_B }, { HidNpadButton_X, OUNZE_B_X },
		{ HidNpadButton_Y, OUNZE_B_Y }, { HidNpadButton_StickL, OUNZE_B_LSTICK }, { HidNpadButton_StickR, OUNZE_B_RSTICK },
		{ HidNpadButton_L, OUNZE_B_L }, { HidNpadButton_R, OUNZE_B_R }, { HidNpadButton_ZL, OUNZE_B_ZL },
		{ HidNpadButton_ZR, OUNZE_B_ZR }, { HidNpadButton_Plus, OUNZE_B_PLUS }, { HidNpadButton_Minus, OUNZE_B_MINUS },
		{ HidNpadButton_Left, OUNZE_B_LEFT }, { HidNpadButton_Up, OUNZE_B_UP }, { HidNpadButton_Right, OUNZE_B_RIGHT },
		{ HidNpadButton_Down, OUNZE_B_DOWN },
		{ HidNpadButton_LeftSL | HidNpadButton_RightSL, OUNZE_B_SL }, { HidNpadButton_LeftSR | HidNpadButton_RightSR, OUNZE_B_SR },
	};
	for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
		if (b & map[i].hid) o->buttons |= map[i].ours;
	HidAnalogStickState l = padGetStickPos(&s_pad, 0), r = padGetStickPos(&s_pad, 1);
	o->lx = axis(l.x); o->ly = -axis(l.y);
	o->rx = axis(r.x); o->ry = -axis(r.y);
	o->connected = padIsConnected(&s_pad);
	o->style = style_now();
}

uint32_t ounze_pad_menu(void)
{
	static uint32_t last;
	static uint64_t repeat_at;
	ounze_pad p;
	ounze_pad_read(&p);
	uint32_t held = p.buttons;
	if (p.ly < -0.6f) held |= OUNZE_B_UP;
	if (p.ly > 0.6f) held |= OUNZE_B_DOWN;
	if (p.lx < -0.6f) held |= OUNZE_B_LEFT;
	if (p.lx > 0.6f) held |= OUNZE_B_RIGHT;
	uint32_t down = held & ~last;
	const uint32_t dirs = OUNZE_B_UP | OUNZE_B_DOWN | OUNZE_B_LEFT | OUNZE_B_RIGHT;
	uint64_t now = ounze_time_ns();
	if (down & dirs) repeat_at = now + 400000000ull;
	else if ((held & dirs) && now >= repeat_at) { down |= held & dirs; repeat_at = now + 90000000ull; }
	last = held;
	return down;
}

bool ounze_gyro_read(float *yaw, float *pitch, float *roll)
{
	HidSixAxisSensorHandle h;
	switch (style_now())
	{
	case OUNZE_PAD_HANDHELD: h = s_six_handheld; break;
	case OUNZE_PAD_PRO: h = s_six_pro; break;
	case OUNZE_PAD_JOYCON_PAIR: h = s_six_pair[1]; break;   /* the right Joy-Con aims */
	default: return false;
	}
	HidSixAxisSensorState st;
	if (hidGetSixAxisSensorStates(h, &st, 1) == 0) return false;
	/* angular_velocity is in turns per second */
	*pitch = st.angular_velocity.x * 360.f;
	*roll = st.angular_velocity.y * 360.f;
	*yaw = st.angular_velocity.z * 360.f;
	return true;
}

void ounze_rumble(float low, float high)
{
	HidVibrationValue v[2];
	low = low < 0.f ? 0.f : low > 1.f ? 1.f : low;
	high = high < 0.f ? 0.f : high > 1.f ? 1.f : high;
	for (int i = 0; i < 2; i++)
	{
		v[i].amp_low = low; v[i].freq_low = 160.f;
		v[i].amp_high = high; v[i].freq_high = 320.f;
	}
	switch (style_now())
	{
	case OUNZE_PAD_HANDHELD: if (s_vib_handheld_ok) hidSendVibrationValues(s_vib_handheld, v, 2); break;
	case OUNZE_PAD_PRO: if (s_vib_pro_ok) hidSendVibrationValues(s_vib_pro, v, 2); break;
	case OUNZE_PAD_JOYCON_PAIR: if (s_vib_pair_ok) hidSendVibrationValues(s_vib_pair, v, 2); break;
	default: break;
	}
}

int ounze_keyboard_read(uint8_t *keys, int max, uint32_t *mods)
{
	HidKeyboardState st;
	int n = 0;
	if (mods) *mods = 0;
	if (hidGetKeyboardStates(&st, 1) == 0) return 0;
	if (mods) *mods = (uint32_t)st.modifiers;
	for (int k = 4; k < 256 && n < max; k++)
		if (st.keys[k / 64] & (1ull << (k % 64))) keys[n++] = (uint8_t)k;
	return n;
}
