// Based on UZDoom's posix/sdl/i_gui.cpp.
// Copyright 2008-2016 Marisa Heit
// Copyright 2017-2025 GZDoom Maintainers and Contributors
// Copyright 2025-2026 UZDoom Maintainers and Contributors
// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// i_gui.cpp - Switch 2: no system cursor.
#include "basics.h"
class FGameTexture;
bool I_SetCursor(FGameTexture *cursorpic)
{
	return false;
}
