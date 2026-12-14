// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_ui.cpp - software 2D renderer for the Switch 2 launcher.
// Copied from oUnZeDoom for the vkQuake port (see nx_hal.h); stb_image is compiled here.
#include <switch.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>
// Our own copy of stb_image (vkQuake compiles its copy static, inside content/image.c).
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "third_party/stb_image.h"
#include "nx_ui.h"
#include "nx_hal.h"

namespace nxui
{
static Framebuffer s_fb;
static bool s_fbOpen;
static uint32_t *s_px;
static uint32_t s_stride;           // in pixels
static const int W = 1920, H = 1080;
static FT_Library s_ft;
static FT_Face s_face[FONT_COUNT];
static std::vector<unsigned char> s_fontData[FONT_COUNT];

struct Glyph { int w, h, left, top, adv; std::vector<uint8_t> a; };
static std::map<uint64_t, Glyph> s_glyphs;

// Letters our fonts lack (Cyrillic in the title fonts, Chinese, Japanese) come from the next face that has them:
// Noto Sans (Cyrillic), M PLUS 1 Code (Japanese), then the console's own shared fonts, which every Switch has in
// memory (Standard, Simplified, extended Simplified, Traditional Chinese and Korean), so nothing big ships with us.
static const int SHARED_COUNT = 5;
static FT_Face s_shared[SHARED_COUNT];
static bool s_sharedTried, s_plOpen;
static CjkStyle s_cjk = CJK_NONE;

static void LoadSharedFonts()
{
	if (s_sharedTried) return;
	s_sharedTried = true;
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

// The face that draws cp: the font's own, else the first fallback that has the letter.
static FT_Face FaceFor(FontId f, uint32_t cp)
{
	if (cp < 0x80 || FT_Get_Char_Index(s_face[f], cp)) return s_face[f];
	if (cp >= 0x2E80) LoadSharedFonts();   // CJK: the first such letter opens the console's fonts
	FT_Face chain[2 + 2 + 2 * SHARED_COUNT];
	int n = 0;
	chain[n++] = s_face[FONT_BODY];
	// The letters Chinese, Japanese and Korean share are drawn the way the language in use draws them, with the
	// console's own font for it; Japanese uses its Standard font, the one the console's menus use.
	if (s_cjk == CJK_JA) chain[n++] = s_shared[0];
	if (s_cjk == CJK_ZH) { chain[n++] = s_shared[1]; chain[n++] = s_shared[2]; }
	if (s_cjk == CJK_KO) { chain[n++] = s_shared[4]; chain[n++] = s_shared[0]; }
	chain[n++] = s_face[FONT_MONO];
	for (int i = 0; i < SHARED_COUNT; i++) chain[n++] = s_shared[i];
	for (int i = 0; i < n; i++) if (chain[i] && FT_Get_Char_Index(chain[i], cp)) return chain[i];
	return s_face[f];
}

int Width() { return W; }
int Height() { return H; }

static bool ReadFile(const std::string &path, std::vector<unsigned char> &out)
{
	FILE *f = fopen(path.c_str(), "rb");
	if (!f) return false;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	out.resize(n > 0 ? n : 0);
	bool ok = n > 0 && fread(out.data(), 1, n, f) == size_t(n);
	fclose(f);
	return ok;
}

static std::string s_dir;

bool LoadImage(Image &img, const char *file)
{
	std::vector<unsigned char> data;
	if (!ReadFile(s_dir + file, data)) { nxhal_log("launcher: missing %s\n", file); return false; }
	int w, h, n;
	unsigned char *p = stbi_load_from_memory(data.data(), int(data.size()), &w, &h, &n, 4);
	if (!p) return false;
	img.w = w; img.h = h; img.px.resize(size_t(w) * h);
	for (int i = 0; i < w * h; i++)
	{
		uint32_t r = p[i * 4], g = p[i * 4 + 1], b = p[i * 4 + 2], a = p[i * 4 + 3];
		r = r * a / 255; g = g * a / 255; b = b * a / 255;   // premultiply
		img.px[i] = r | (g << 8) | (b << 16) | (a << 24);
	}
	stbi_image_free(p);
	return true;
}

bool Init(const char *assetDir)
{
	s_dir = assetDir;
	static const char *fonts[FONT_COUNT] = { "Cinzel-ExtraBold.ttf", "NewRocker-Regular.ttf", "noto-sans.ttf", "MPLUS1Code-Bold.ttf" };
	if (FT_Init_FreeType(&s_ft)) return false;
	for (int i = 0; i < FONT_COUNT; i++)
	{
		if (!ReadFile(s_dir + fonts[i], s_fontData[i]) ||
			FT_New_Memory_Face(s_ft, s_fontData[i].data(), FT_Long(s_fontData[i].size()), 0, &s_face[i]))
		{
			nxhal_log("launcher: font %s failed\n", fonts[i]);
			return false;
		}
	}
	if (R_FAILED(framebufferCreate(&s_fb, nwindowGetDefault(), W, H, PIXEL_FORMAT_RGBA_8888, 2)))
		return false;
	framebufferMakeLinear(&s_fb);
	s_fbOpen = true;
	return true;
}

void Shutdown()
{
	if (s_fbOpen) framebufferClose(&s_fb);
	s_fbOpen = false;
	s_glyphs.clear();
	for (int i = 0; i < FONT_COUNT; i++) if (s_face[i]) FT_Done_Face(s_face[i]), s_face[i] = nullptr;
	for (int i = 0; i < SHARED_COUNT; i++) if (s_shared[i]) FT_Done_Face(s_shared[i]), s_shared[i] = nullptr;
	if (s_plOpen) plExit();
	s_plOpen = s_sharedTried = false;
	if (s_ft) FT_Done_FreeType(s_ft), s_ft = nullptr;
	for (auto &d : s_fontData) { d.clear(); d.shrink_to_fit(); }
}

void BeginFrame()
{
	u32 strideBytes;
	s_px = (uint32_t *)framebufferBegin(&s_fb, &strideBytes);
	s_stride = strideBytes / 4;
}

void EndFrame()
{
	framebufferEnd(&s_fb);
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

static inline uint32_t Scale(uint32_t c, uint32_t k)   // k 0..256
{
	uint32_t rb = ((c & 0x00ff00ff) * k >> 8) & 0x00ff00ff;
	uint32_t ga = ((c >> 8) & 0x00ff00ff) * k & 0xff00ff00;
	return rb | ga;
}

void Blit(const Image &img, int x, int y, float alpha)
{
	if (!s_px || !img.ok()) return;
	uint32_t k = uint32_t(alpha * 256.f);
	int x0 = x < 0 ? -x : 0, y0 = y < 0 ? -y : 0;
	int x1 = img.w, y1 = img.h;
	if (x + x1 > W) x1 = W - x;
	if (y + y1 > H) y1 = H - y;
	for (int j = y0; j < y1; j++)
	{
		uint32_t *d = s_px + size_t(y + j) * s_stride + x;
		const uint32_t *s = img.px.data() + size_t(j) * img.w;
		if (k >= 256)
			for (int i = x0; i < x1; i++) d[i] = Over(d[i], s[i]);
		else
			for (int i = x0; i < x1; i++) d[i] = Over(d[i], Scale(s[i], k));
	}
}

static inline uint32_t Pack(Color c, uint32_t cov)   // premultiplied with coverage 0..255
{
	uint32_t a = c.a * cov / 255;
	return (c.r * a / 255) | ((c.g * a / 255) << 8) | ((c.b * a / 255) << 16) | (a << 24);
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
	FT_Face face = FaceFor(f, cp);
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
	FT_Face face = s_face[f];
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

