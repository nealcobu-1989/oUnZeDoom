// Based on UZDoom's posix/sdl/st_start.cpp.
// Copyright 2005-2016 Marisa Heit
// Copyright 2005-2016 Christoph Oelckers
// Copyright 2017-2025 GZDoom Maintainers and Contributors
// Copyright 2025-2026 UZDoom Maintainers and Contributors
// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// st_start.cpp - Switch 2: the startup screen only writes to the log.
#include <stdio.h>
#include "basics.h"
#include "st_start.h"

class FNXStartupScreen : public FStartupScreen
{
public:
	FNXStartupScreen(int max_progress) : FStartupScreen(max_progress) {}
	void Progress(int amount = 1) override
	{
		CurPos = min(CurPos + amount, MaxPos);
	}
};

FStartupScreen *FStartupScreen::CreateInstance(int max_progress)
{
	return new FNXStartupScreen(max_progress);
}
