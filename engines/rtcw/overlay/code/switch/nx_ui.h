// Copyright 2026 UZDoom for Switch 2 contributors
// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_ui.h - small software 2D renderer for the launcher: alpha blending and FreeType text into a pixel buffer.
// From oUnZeDoom's nx_ui.h. Differences: no images, the text uses only the console's own shared fonts (nothing ships
// with the port), and the picture reaches the screen through a libnx framebuffer (Switch 2, as in oUnZeDoom) or an
// SDL texture (original Switch, where the window must stay usable for the game's OpenGL afterwards).
#pragma once
#include <stdint.h>
#include <string>

namespace nxui
{
enum FontId { FONT_TITLE, FONT_GOTHIC, FONT_BODY, FONT_MONO, FONT_COUNT };

struct Color { uint8_t r, g, b, a; };

bool Init(const char *assetDir);          // opens the screen and loads fonts (assetDir: unused, kept for the API)
void Shutdown();                          // closes the screen (before the game's renderer starts)

void BeginFrame();
void EndFrame();
void Clear(Color c);
void FillRect(int x, int y, int w, int h, Color c);
void Line(int x0, int y0, int x1, int y1, int thick, Color c);
int  Text(FontId f, int size, int x, int y, const std::string &s, Color c);   // returns width
int  TextWidth(FontId f, int size, const std::string &s);
std::string Ellipsize(FontId f, int size, const std::string &s, int maxw);
enum CjkStyle { CJK_NONE, CJK_JA, CJK_ZH, CJK_KO };
void SetCjkStyle(CjkStyle style);
int FitSize(FontId f, int size, const std::string &s, int maxw, int minSize);
int  Width();
int  Height();
}
