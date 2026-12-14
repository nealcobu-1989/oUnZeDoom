// Copyright 2026 UZDoom for Switch 2 contributors
// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_ui.cpp - software 2D renderer for the launcher (from oUnZeDoom's nx_ui.cpp; see nx_ui.h for what differs).
#include <switch.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>
#include "nx_ui.h"
#include "nx_hal.h"

#ifndef __SWITCH2__
#define NXUI_SDL 1
#include <SDL.h>
#endif

namespace nxui
{
static const int W = 1280, H = 720;
static uint32_t *s_px;
static uint32_t s_stride;           // in pixels
#ifdef NXUI_SDL
static SDL_Window *s_win;
static SDL_Renderer *s_ren;
static SDL_Texture *s_tex;
static std::vector<uint32_t> s_buf;
#else
static Framebuffer s_fb;
static bool s_fbOpen;
#endif
static FT_Library s_ft;

struct Glyph { int w, h, left, top, adv; std::vector<uint8_t> a; };
static std::map<uint64_t, Glyph> s_glyphs;

// The console's shared fonts (Standard, Simplified Chinese, extended Simplified, Traditional Chinese, Korean): every
// Switch has them in memory. The Standard font draws Latin, Cyrillic and Japanese.
static const int SHARED_COUNT = 5;
static FT_Face s_shared[SHARED_COUNT];
static bool s_plOpen;
static CjkStyle s_cjk = CJK_NONE;

static void LoadSharedFonts()
{
	if (R_FAILED(plInitialize(PlServiceType_User))) { nxhal_log("launcher: shared fonts unavailable\n"); return; }
	s_plOpen = true;
	static const PlSharedFontType types[SHARED_COUNT] = { PlSharedFontType_Standard, PlSharedFontType_ChineseSimplified,
		PlSharedFontType_ExtChineseSimplified, PlSharedFontType_ChineseTraditional, PlSharedFontType_KO };
	for (int i = 0; i < SHARED_COUNT; i++)
	{
		PlFontData fd;
		if (R_FAILED(plGetSharedFontByType(&fd, types[i])) ||
			FT_New_Memory_Face(s_ft, (const FT_Byte *)fd.address, FT_Long(fd.size), 0, &s_shared[i]))
		{
			s_shared[i] = nullptr;
			nxhal_log("launcher: shared font %d not loaded\n", i);
		}
	}
}

void SetCjkStyle(CjkStyle style)
{
	if (style == s_cjk) return;
	s_cjk = style;
	s_glyphs.clear();
}

// The face that draws cp: the language's own font first for the letters Chinese, Japanese and Korean share.
static FT_Face FaceFor(uint32_t cp)
{
	FT_Face chain[2 + SHARED_COUNT];
	int n = 0;
	if (s_cjk == CJK_ZH) { chain[n++] = s_shared[1]; chain[n++] = s_shared[2]; }
	if (s_cjk == CJK_KO) chain[n++] = s_shared[4];
	for (int i = 0; i < SHARED_COUNT; i++) chain[n++] = s_shared[i];
	for (int i = 0; i < n; i++) if (chain[i] && FT_Get_Char_Index(chain[i], cp)) return chain[i];
	return s_shared[0];
}

int Width() { return W; }
int Height() { return H; }

bool Init(const char *assetDir)
{
	(void)assetDir;
	if (FT_Init_FreeType(&s_ft)) return false;
	LoadSharedFonts();
	if (!s_shared[0]) return false;
#ifdef NXUI_SDL
	if (SDL_InitSubSystem(SDL_INIT_VIDEO) < 0) { nxhal_log("launcher: SDL video: %s\n", SDL_GetError()); return false; }
	s_win = SDL_CreateWindow("launcher", 0, 0, W, H, 0);
	s_ren = s_win ? SDL_CreateRenderer(s_win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
	s_tex = s_ren ? SDL_CreateTexture(s_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, W, H) : nullptr;
	if (!s_tex) { nxhal_log("launcher: SDL renderer: %s\n", SDL_GetError()); Shutdown(); return false; }
	s_buf.assign(size_t(W) * H, 0xff000000u);
#else
	if (R_FAILED(framebufferCreate(&s_fb, nwindowGetDefault(), W, H, PIXEL_FORMAT_RGBA_8888, 2)))
		return false;
	framebufferMakeLinear(&s_fb);
	s_fbOpen = true;
#endif
	return true;
}

void Shutdown()
{
#ifdef NXUI_SDL
	if (s_tex) SDL_DestroyTexture(s_tex);
	if (s_ren) SDL_DestroyRenderer(s_ren);
	if (s_win) SDL_DestroyWindow(s_win);
	if (s_win || s_ren) SDL_QuitSubSystem(SDL_INIT_VIDEO);
	s_tex = nullptr; s_ren = nullptr; s_win = nullptr;
	s_buf.clear(); s_buf.shrink_to_fit();
#else
	if (s_fbOpen) framebufferClose(&s_fb);
	s_fbOpen = false;
#endif
	s_glyphs.clear();
	for (int i = 0; i < SHARED_COUNT; i++) if (s_shared[i]) FT_Done_Face(s_shared[i]), s_shared[i] = nullptr;
	if (s_plOpen) plExit();
	s_plOpen = false;
	if (s_ft) FT_Done_FreeType(s_ft), s_ft = nullptr;
}

void BeginFrame()
{
#ifdef NXUI_SDL
	s_px = s_buf.data();
	s_stride = W;
#else
	u32 strideBytes;
	s_px = (uint32_t *)framebufferBegin(&s_fb, &strideBytes);
	s_stride = strideBytes / 4;
#endif
}

void EndFrame()
{
#ifdef NXUI_SDL
	SDL_UpdateTexture(s_tex, nullptr, s_buf.data(), W * 4);
	SDL_RenderClear(s_ren);
	SDL_RenderCopy(s_ren, s_tex, nullptr, nullptr);
	SDL_RenderPresent(s_ren);
#else
	framebufferEnd(&s_fb);
#endif
	s_px = nullptr;
}

static inline uint32_t Over(uint32_t dst, uint32_t src)
{
	uint32_t a = src >> 24;
	if (a == 255) return src;
	if (a == 0) return dst;
	uint32_t ia = 255 - a;
	uint32_t rb = ((dst & 0x00ff00ff) * ia >> 8) & 0x00ff00ff;
	uint32_t g = ((dst & 0x0000ff00) * ia >> 8) & 0x0000ff00;
	return ((src & 0x00ffffff) + rb + g) | 0xff000000;
}

static inline uint32_t Pack(Color c, uint32_t cov)   // premultiplied with coverage 0..255
{
	uint32_t a = c.a * cov / 255;
	return (c.r * a / 255) | ((c.g * a / 255) << 8) | ((c.b * a / 255) << 16) | (a << 24);
}

void Clear(Color c)
{
	if (!s_px) return;
	uint32_t p = Pack(c, 255) | 0xff000000u;
	for (int j = 0; j < H; j++)
		for (int i = 0; i < W; i++) s_px[size_t(j) * s_stride + i] = p;
}

void FillRect(int x, int y, int w, int h, Color c)
{
	if (!s_px) return;
	uint32_t p = Pack(c, 255);
	for (int j = y < 0 ? 0 : y; j < y + h && j < H; j++)
		for (int i = x < 0 ? 0 : x; i < x + w && i < W; i++)
			s_px[size_t(j) * s_stride + i] = Over(s_px[size_t(j) * s_stride + i], p);
}

void Line(int x0, int y0, int x1, int y1, int thick, Color c)
{
	if (x0 == x1) FillRect(x0 - thick / 2, y0 < y1 ? y0 : y1, thick, (y1 > y0 ? y1 - y0 : y0 - y1) + 1, c);
	else FillRect(x0 < x1 ? x0 : x1, y0 - thick / 2, (x1 > x0 ? x1 - x0 : x0 - x1) + 1, thick, c);
}

static uint32_t NextUtf8(const std::string &s, size_t &i)
{
	unsigned char c = s[i++];
	if (c < 0x80) return c;
	int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;
	uint32_t cp = c & (0x3f >> n);
	while (n-- && i < s.size()) cp = (cp << 6) | (s[i++] & 0x3f);
	return cp;
}

static const Glyph &GetGlyph(FontId f, int size, uint32_t cp)
{
	uint64_t key = (uint64_t(f) << 56) | (uint64_t(size) << 32) | cp;
	auto it = s_glyphs.find(key);
	if (it != s_glyphs.end()) return it->second;
	Glyph g{};
	FT_Face face = FaceFor(cp);
	FT_Set_Pixel_Sizes(face, 0, size);
	if (!FT_Load_Char(face, cp, FT_LOAD_RENDER))
	{
		FT_GlyphSlot gs = face->glyph;
		g.w = gs->bitmap.width; g.h = gs->bitmap.rows;
		g.left = gs->bitmap_left; g.top = gs->bitmap_top; g.adv = int(gs->advance.x >> 6);
		g.a.resize(size_t(g.w) * g.h);
		for (int r = 0; r < g.h; r++) memcpy(&g.a[size_t(r) * g.w], gs->bitmap.buffer + r * gs->bitmap.pitch, g.w);
	}
	return s_glyphs.emplace(key, std::move(g)).first->second;
}

int TextWidth(FontId f, int size, const std::string &s)
{
	int w = 0;
	for (size_t i = 0; i < s.size();) w += GetGlyph(f, size, NextUtf8(s, i)).adv;
	return w;
}

int Text(FontId f, int size, int x, int y, const std::string &s, Color c)
{
	// y is the top of the line; the baseline sits at y + ascent
	FT_Face face = s_shared[0];
	FT_Set_Pixel_Sizes(face, 0, size);
	int base = y + int(face->size->metrics.ascender >> 6);
	int pen = x;
	for (size_t i = 0; i < s.size();)
	{
		const Glyph &g = GetGlyph(f, size, NextUtf8(s, i));
		int gx = pen + g.left, gy = base - g.top;
		if (s_px)
			for (int r = 0; r < g.h; r++)
			{
				int py = gy + r;
				if (py < 0 || py >= H) continue;
				uint32_t *d = s_px + size_t(py) * s_stride;
				for (int q = 0; q < g.w; q++)
				{
					int px = gx + q;
					uint8_t cov = g.a[size_t(r) * g.w + q];
					if (cov && px >= 0 && px < W) d[px] = Over(d[px], Pack(c, cov));
				}
			}
		pen += g.adv;
	}
	return pen - x;
}

std::string Ellipsize(FontId f, int size, const std::string &s, int maxw)
{
	if (TextWidth(f, size, s) <= maxw) return s;
	std::string t = s;
	while (!t.empty() && TextWidth(f, size, t + "...") > maxw)
	{
		while (!t.empty())   // one whole UTF-8 letter
		{
			uint8_t c = uint8_t(t.back());
			t.pop_back();
			if ((c & 0xC0) != 0x80) break;
		}
	}
	return t + "...";
}

int FitSize(FontId f, int size, const std::string &s, int maxw, int minSize)
{
	while (size > minSize && TextWidth(f, size, s) > maxw) size -= 2;
	return size;
}
}
