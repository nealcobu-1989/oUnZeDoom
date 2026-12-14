// Copyright 2026 UZDoom for Switch 2 contributors (copied from oUnZeDoom for the Quake II port, see CREDITS)
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_ui.h - small software 2D renderer for the Switch 2 launcher:
// RGBA images (stb_image), alpha blending and FreeType text into a libnx framebuffer.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace nxui
{
struct Image
{
	int w = 0, h = 0;
	std::vector<uint32_t> px;   // premultiplied RGBA, R in the low byte
	bool ok() const { return w > 0; }
};

enum FontId { FONT_TITLE, FONT_GOTHIC, FONT_BODY, FONT_MONO, FONT_COUNT };

struct Color { uint8_t r, g, b, a; };

bool Init(const char *assetDir);          // opens the framebuffer and loads fonts
void Shutdown();                          // closes the framebuffer (before Vulkan starts)
bool LoadImage(Image &img, const char *file);

void BeginFrame();                        // grabs the back buffer
void EndFrame();                          // presents it
void Blit(const Image &img, int x, int y, float alpha = 1.f);
void FillRect(int x, int y, int w, int h, Color c);
void Line(int x0, int y0, int x1, int y1, int thick, Color c);
int  Text(FontId f, int size, int x, int y, const std::string &s, Color c);   // returns width
int  TextWidth(FontId f, int size, const std::string &s);
std::string Ellipsize(FontId f, int size, const std::string &s, int maxw);
// Which of the console's fonts draws the letters Chinese, Japanese and Korean share.
enum CjkStyle { CJK_NONE, CJK_JA, CJK_ZH, CJK_KO };
void SetCjkStyle(CjkStyle style);
// The largest size from size down to minSize at which s fits in maxw.
int FitSize(FontId f, int size, const std::string &s, int maxw, int minSize);
int  Width();
int  Height();
}
