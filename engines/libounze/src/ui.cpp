// libounze - software 2D renderer for menus. See ounze_ui.h.
// Copyright (c) 2026 oUnZe contributors
// SPDX-License-Identifier: Zlib
#include <switch.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <unordered_map>
#include <vector>
#include "ounze/ounze.h"
#include "ounze/ounze_i18n.h"
#include "ounze/ounze_ui.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "stb_image.h"

namespace {

const int W = 1920, H = 1080;

Framebuffer g_fb;
bool g_open;
uint32_t *g_px;
uint32_t g_stride;   // pixels

struct Face
{
	stbtt_fontinfo info;
	bool ok = false;
};

// Our faces: one per font slot when the engine gives a file, then the console's shared fonts.
std::vector<unsigned char> g_file_data[OUNZE_FONT_COUNT];
Face g_own[OUNZE_FONT_COUNT];
enum { SH_STANDARD, SH_ZH, SH_ZH_EXT, SH_ZH_TW, SH_KO, SH_EXT, SH_COUNT };
Face g_shared[SH_COUNT];
bool g_pl;
int g_lang = OUNZE_LANG_EN;

struct Glyph { int w = 0, h = 0, xoff = 0, yoff = 0, adv = 0; std::vector<uint8_t> a; };
std::unordered_map<uint64_t, Glyph> g_cache;

bool read_file(const char *path, std::vector<unsigned char> &out)
{
	FILE *f = fopen(path, "rb");
	if (!f) return false;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	out.resize(n > 0 ? size_t(n) : 0);
	bool ok = n > 0 && fread(out.data(), 1, size_t(n), f) == size_t(n);
	fclose(f);
	return ok;
}

bool init_face(Face &f, const unsigned char *data)
{
	f.ok = stbtt_InitFont(&f.info, data, stbtt_GetFontOffsetForIndex(data, 0)) != 0;
	return f.ok;
}

void open_shared_fonts()
{
	if (R_FAILED(plInitialize(PlServiceType_User))) { ounze_log("UI: the console's fonts are not available\n"); return; }
	g_pl = true;
	static const PlSharedFontType types[SH_COUNT] = { PlSharedFontType_Standard, PlSharedFontType_ChineseSimplified,
		PlSharedFontType_ExtChineseSimplified, PlSharedFontType_ChineseTraditional, PlSharedFontType_KO,
		PlSharedFontType_NintendoExt };
	for (int i = 0; i < SH_COUNT; i++)
	{
		PlFontData fd;
		if (R_FAILED(plGetSharedFontByType(&fd, types[i])) || !init_face(g_shared[i], (const unsigned char *)fd.address))
		{
			g_shared[i].ok = false;
			ounze_log("UI: console font %d not loaded\n", i);
		}
	}
}

// The face of a slot for its metrics.
Face *primary(int font)
{
	if (font >= 0 && font < OUNZE_FONT_COUNT && g_own[font].ok) return &g_own[font];
	if (g_own[OUNZE_FONT_BODY].ok) return &g_own[OUNZE_FONT_BODY];
	return g_shared[SH_STANDARD].ok ? &g_shared[SH_STANDARD] : nullptr;
}

// The first face that has the letter, trying the language's own CJK font first for the letters the three share.
Face *face_for(int font, uint32_t cp, int *glyph)
{
	Face *chain[12];
	int n = 0;
	if (font >= 0 && font < OUNZE_FONT_COUNT && g_own[font].ok) chain[n++] = &g_own[font];
	if (g_own[OUNZE_FONT_BODY].ok) chain[n++] = &g_own[OUNZE_FONT_BODY];
	if (cp >= 0x2E80)
	{
		if (g_lang == OUNZE_LANG_ZH) { chain[n++] = &g_shared[SH_ZH]; chain[n++] = &g_shared[SH_ZH_EXT]; }
		if (g_lang == OUNZE_LANG_KO) chain[n++] = &g_shared[SH_KO];
	}
	for (int i = 0; i < SH_COUNT; i++) chain[n++] = &g_shared[i];
	for (int i = 0; i < n; i++)
	{
		if (!chain[i]->ok) continue;
		int g = stbtt_FindGlyphIndex(&chain[i]->info, int(cp));
		if (g) { *glyph = g; return chain[i]; }
	}
	*glyph = 0;
	return primary(font);
}

uint32_t next_cp(const char *s, size_t &i)
{
	unsigned char c = (unsigned char)s[i++];
	if (c < 0x80) return c;
	int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
	uint32_t cp = c & (0x3F >> more);
	while (more-- && s[i]) cp = (cp << 6) | ((unsigned char)s[i++] & 0x3F);
	return cp;
}

const Glyph &glyph(int font, int size, uint32_t cp)
{
	uint64_t key = (uint64_t(font & 0xff) << 56) | (uint64_t(size & 0xffff) << 32) | cp;
	auto it = g_cache.find(key);
	if (it != g_cache.end()) return it->second;
	Glyph g;
	int gi = 0;
	Face *f = face_for(font, cp, &gi);
	if (f)
	{
		float scale = stbtt_ScaleForMappingEmToPixels(&f->info, float(size));
		int adv = 0, lsb = 0;
		stbtt_GetGlyphHMetrics(&f->info, gi, &adv, &lsb);
		g.adv = int(lroundf(adv * scale));
		if (gi)
		{
			unsigned char *bm = stbtt_GetGlyphBitmap(&f->info, 0, scale, gi, &g.w, &g.h, &g.xoff, &g.yoff);
			if (bm)
			{
				g.a.assign(bm, bm + size_t(g.w) * size_t(g.h));
				stbtt_FreeBitmap(bm, nullptr);
			}
		}
		else if (cp > ' ')
		{
			// No font has it: an empty box, so the gap is visible.
			g.w = size / 2; g.h = size * 2 / 3; g.yoff = -g.h; g.adv = g.w + size / 6;
			g.a.assign(size_t(g.w) * size_t(g.h), 0);
			for (int y = 0; y < g.h; y++)
				for (int x = 0; x < g.w; x++)
					if (x == 0 || y == 0 || x == g.w - 1 || y == g.h - 1) g.a[size_t(y) * g.w + x] = 200;
		}
	}
	return g_cache.emplace(key, std::move(g)).first->second;
}

int ascent(int font, int size)
{
	Face *f = primary(font);
	if (!f) return size;
	int a, d, l;
	stbtt_GetFontVMetrics(&f->info, &a, &d, &l);
	return int(lroundf(a * stbtt_ScaleForMappingEmToPixels(&f->info, float(size))));
}

inline uint32_t premul(ounze_color c, uint32_t cover)   // cover 0..255
{
	uint32_t a = uint32_t(c.a) * cover / 255;
	return (uint32_t(c.r) * a / 255) | ((uint32_t(c.g) * a / 255) << 8) | ((uint32_t(c.b) * a / 255) << 16) | (a << 24);
}

inline uint32_t over(uint32_t dst, uint32_t src)
{
	uint32_t a = src >> 24;
	if (a == 255) return src;
	if (a == 0) return dst;
	uint32_t ia = 255 - a;
	uint32_t rb = ((dst & 0x00ff00ffu) * ia >> 8) & 0x00ff00ffu;
	uint32_t g = ((dst & 0x0000ff00u) * ia >> 8) & 0x0000ff00u;
	return ((src & 0x00ffffffu) + rb + g) | 0xff000000u;
}

inline uint32_t fade(uint32_t c, uint32_t k)   // k 0..256
{
	uint32_t rb = ((c & 0x00ff00ffu) * k >> 8) & 0x00ff00ffu;
	uint32_t ga = (((c >> 8) & 0x00ff00ffu) * k) & 0xff00ff00u;
	return rb | ga;
}

inline void plot(int x, int y, uint32_t p)
{
	if (x < 0 || y < 0 || x >= W || y >= H) return;
	uint32_t *d = g_px + size_t(y) * g_stride + size_t(x);
	*d = over(*d, p);
}

} // namespace

extern "C" {

bool ounze_ui_init(const ounze_ui_config *cfg)
{
	if (g_open) return true;
	open_shared_fonts();
	for (int i = 0; i < OUNZE_FONT_COUNT; i++)
	{
		const char *file = cfg ? cfg->font_files[i] : nullptr;
		if (!file) continue;
		if (read_file(file, g_file_data[i]) && init_face(g_own[i], g_file_data[i].data())) continue;
		ounze_log("UI: font %s not loaded, using the console's\n", file);
		g_own[i].ok = false;
	}
	if (!primary(OUNZE_FONT_BODY)) { ounze_log("UI: no font at all\n"); ounze_ui_shutdown(); return false; }
	Result rc = framebufferCreate(&g_fb, nwindowGetDefault(), W, H, PIXEL_FORMAT_RGBA_8888, 2);
	if (R_FAILED(rc)) { ounze_log("UI: framebufferCreate failed (0x%x)\n", rc); ounze_ui_shutdown(); return false; }
	framebufferMakeLinear(&g_fb);
	g_open = true;
	ounze_ui_set_language(ounze_i18n_lang());
	return true;
}

void ounze_ui_shutdown(void)
{
	if (g_open) framebufferClose(&g_fb);
	g_open = false;
	g_px = nullptr;
	g_cache.clear();
	for (int i = 0; i < OUNZE_FONT_COUNT; i++) { g_own[i].ok = false; g_file_data[i].clear(); g_file_data[i].shrink_to_fit(); }
	for (int i = 0; i < SH_COUNT; i++) g_shared[i].ok = false;
	if (g_pl) plExit();
	g_pl = false;
}

bool ounze_ui_ready(void) { return g_open; }
int ounze_ui_width(void) { return W; }
int ounze_ui_height(void) { return H; }

void ounze_ui_begin(void)
{
	if (!g_open) return;
	u32 stride_bytes = 0;
	g_px = (uint32_t *)framebufferBegin(&g_fb, &stride_bytes);
	g_stride = stride_bytes / 4;
}

void ounze_ui_end(void)
{
	if (!g_open || !g_px) return;
	framebufferEnd(&g_fb);
	g_px = nullptr;
}

void ounze_ui_set_language(int lang)
{
	if (lang == g_lang) return;
	g_lang = lang;
	g_cache.clear();
}

void ounze_ui_clear(ounze_color c)
{
	if (!g_px) return;
	uint32_t p = premul(c, 255) | 0xff000000u;
	for (int y = 0; y < H; y++)
	{
		uint32_t *row = g_px + size_t(y) * g_stride;
		for (int x = 0; x < W; x++) row[x] = p;
	}
}

void ounze_ui_rect(int x, int y, int w, int h, ounze_color c)
{
	if (!g_px || w <= 0 || h <= 0) return;
	uint32_t p = premul(c, 255);
	int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > W ? W : x + w, y1 = y + h > H ? H : y + h;
	for (int j = y0; j < y1; j++)
	{
		uint32_t *row = g_px + size_t(j) * g_stride;
		for (int i = x0; i < x1; i++) row[i] = over(row[i], p);
	}
}

void ounze_ui_frame(int x, int y, int w, int h, int t, ounze_color c)
{
	ounze_ui_rect(x, y, w, t, c);
	ounze_ui_rect(x, y + h - t, w, t, c);
	ounze_ui_rect(x, y + t, t, h - 2 * t, c);
	ounze_ui_rect(x + w - t, y + t, t, h - 2 * t, c);
}

void ounze_ui_vgradient(int x, int y, int w, int h, ounze_color a, ounze_color b)
{
	for (int j = 0; j < h; j++)
	{
		float k = h > 1 ? float(j) / float(h - 1) : 0.f;
		ounze_color c = { uint8_t(a.r + (b.r - a.r) * k), uint8_t(a.g + (b.g - a.g) * k), uint8_t(a.b + (b.b - a.b) * k),
			uint8_t(a.a + (b.a - a.a) * k) };
		ounze_ui_rect(x, y + j, w, 1, c);
	}
}

int ounze_ui_text_width(int font, int size, const char *s)
{
	int w = 0;
	for (size_t i = 0; s && s[i];) w += glyph(font, size, next_cp(s, i)).adv;
	return w;
}

int ounze_ui_text(int font, int size, int x, int y, const char *s, ounze_color c)
{
	if (!s) return 0;
	int base = y + ascent(font, size);
	int pen = x;
	for (size_t i = 0; s[i];)
	{
		const Glyph &g = glyph(font, size, next_cp(s, i));
		if (g_px)
			for (int r = 0; r < g.h; r++)
			{
				int py = base + g.yoff + r;
				if (py < 0 || py >= H) continue;
				for (int q = 0; q < g.w; q++)
				{
					uint8_t cov = g.a[size_t(r) * g.w + q];
					if (cov) plot(pen + g.xoff + q, py, premul(c, cov));
				}
			}
		pen += g.adv;
	}
	return pen - x;
}

int ounze_ui_fit_size(int font, int size, const char *s, int max_w, int min_size)
{
	while (size > min_size && ounze_ui_text_width(font, size, s) > max_w) size -= 2;
	return size;
}

const char *ounze_ui_ellipsize(int font, int size, const char *s, int max_w, char *out, size_t out_size)
{
	if (!out || !out_size) return out;
	std::string t = s ? s : "";
	if (ounze_ui_text_width(font, size, t.c_str()) > max_w)
	{
		while (!t.empty() && ounze_ui_text_width(font, size, (t + "...").c_str()) > max_w)
		{
			while (!t.empty())   // a whole UTF-8 letter
			{
				unsigned char c = (unsigned char)t.back();
				t.pop_back();
				if ((c & 0xC0) != 0x80) break;
			}
		}
		t += "...";
	}
	snprintf(out, out_size, "%s", t.c_str());
	return out;
}

int ounze_ui_wrap(int font, int size, int x, int y, int max_w, int line_h, const char *text, ounze_color c,
	int max_lines, bool draw)
{
	// Words: split at spaces, and before every CJK letter except the punctuation that must stay with the one before.
	struct Word { std::string s; bool space; };
	std::vector<Word> words;
	auto sticky = [](uint32_t cp) {
		return cp == 0x3001 || cp == 0x3002 || cp == 0xFF0C || cp == 0xFF0E || cp == 0xFF01 || cp == 0xFF1F ||
			cp == 0xFF1A || cp == 0xFF1B || cp == 0xFF09 || cp == 0x300D || cp == 0x300F || cp == 0x30FC;
	};
	bool space = false, prev_cjk = false;
	for (size_t i = 0; text && text[i];)
	{
		size_t start = i;
		uint32_t cp = next_cp(text, i);
		if (cp == ' ') { space = true; continue; }
		if (cp == '\n') { words.push_back({ "\n", false }); space = false; prev_cjk = false; continue; }
		bool cjk = cp >= 0x2E80 && !sticky(cp);
		bool split = words.empty() || space || words.back().s == "\n" || (!sticky(cp) && (cjk || prev_cjk));
		if (split) words.push_back({ "", space });
		words.back().s.append(text + start, i - start);
		prev_cjk = cjk || sticky(cp);
		space = false;
	}
	std::string cur;
	int lines = 0;
	char buf[1024];
	auto flush = [&](const std::string &s) {
		if (draw) ounze_ui_text(font, size, x, y, s.c_str(), c);
		y += line_h;
		lines++;
	};
	for (size_t k = 0; k < words.size(); k++)
	{
		const Word &w = words[k];
		if (w.s == "\n") { flush(cur); cur.clear(); if (lines >= max_lines) return lines; continue; }
		std::string t = cur.empty() ? w.s : cur + (w.space ? " " : "") + w.s;
		if (!cur.empty() && ounze_ui_text_width(font, size, t.c_str()) > max_w)
		{
			if (lines + 1 >= max_lines)
			{
				if (draw) ounze_ui_text(font, size, x, y, ounze_ui_ellipsize(font, size, t.c_str(), max_w, buf, sizeof buf), c);
				return lines + 1;
			}
			flush(cur);
			cur = w.s;
		}
		else cur = t;
	}
	if (!cur.empty()) flush(cur);
	return lines;
}

int ounze_ui_button(uint32_t button, int x, int y, int size)
{
	const char *label = "?";
	bool round = false;
	ounze_color bg = { 235, 235, 235, 255 }, fg = { 30, 30, 34, 255 };
	switch (button)
	{
	case OUNZE_B_A: label = "A"; round = true; break;
	case OUNZE_B_B: label = "B"; round = true; break;
	case OUNZE_B_X: label = "X"; round = true; break;
	case OUNZE_B_Y: label = "Y"; round = true; break;
	case OUNZE_B_L: label = "L"; break;
	case OUNZE_B_R: label = "R"; break;
	case OUNZE_B_ZL: label = "ZL"; break;
	case OUNZE_B_ZR: label = "ZR"; break;
	case OUNZE_B_PLUS: label = "+"; round = true; break;
	case OUNZE_B_MINUS: label = "\xE2\x88\x92"; round = true; break;   // minus sign
	case OUNZE_B_UP: case OUNZE_B_DOWN: case OUNZE_B_LEFT: case OUNZE_B_RIGHT: label = "\xE2\x9C\x9A"; round = true; break;
	default: break;
	}
	int fs = size * 62 / 100;
	int tw = ounze_ui_text_width(OUNZE_FONT_BODY, fs, label);
	int w = round ? size : tw + size * 2 / 3;
	if (w < size) w = size;
	if (g_px)
	{
		// Anti-aliased disc or rounded bar, filled.
		float r = size * 0.5f;
		for (int j = 0; j < size; j++)
			for (int i = 0; i < w; i++)
			{
				float cx = i + 0.5f, cy = j + 0.5f;
				float ex = cx < r ? r : cx > w - r ? w - r : cx;
				float d = sqrtf((cx - ex) * (cx - ex) + (cy - r) * (cy - r));
				float cov = r - d + 0.5f;
				if (cov <= 0.f) continue;
				if (cov > 1.f) cov = 1.f;
				plot(x + i, y + j, premul(bg, uint32_t(cov * 255.f)));
			}
	}
	int ty = y + (size - fs) / 2 - fs / 10;
	ounze_ui_text(OUNZE_FONT_BODY, fs, x + (w - tw) / 2, ty, label, fg);
	return w;
}

bool ounze_ui_image_load(ounze_image *img, const char *path)
{
	img->w = img->h = 0;
	img->px = nullptr;
	std::vector<unsigned char> data;
	if (!read_file(path, data)) return false;
	int w, h, n;
	unsigned char *p = stbi_load_from_memory(data.data(), int(data.size()), &w, &h, &n, 4);
	if (!p) return false;
	img->px = (uint32_t *)malloc(size_t(w) * size_t(h) * 4);
	if (!img->px) { stbi_image_free(p); return false; }
	for (int i = 0; i < w * h; i++)
	{
		uint32_t a = p[i * 4 + 3];
		uint32_t r = p[i * 4] * a / 255, g = p[i * 4 + 1] * a / 255, b = p[i * 4 + 2] * a / 255;
		img->px[i] = r | (g << 8) | (b << 16) | (a << 24);
	}
	img->w = w;
	img->h = h;
	stbi_image_free(p);
	return true;
}

void ounze_ui_image_free(ounze_image *img)
{
	free(img->px);
	img->px = nullptr;
	img->w = img->h = 0;
}

void ounze_ui_blit(const ounze_image *img, int x, int y, float alpha)
{
	if (!g_px || !img || !img->px) return;
	uint32_t k = alpha >= 1.f ? 256u : alpha <= 0.f ? 0u : uint32_t(alpha * 256.f);
	int i0 = x < 0 ? -x : 0, j0 = y < 0 ? -y : 0;
	int i1 = x + img->w > W ? W - x : img->w, j1 = y + img->h > H ? H - y : img->h;
	for (int j = j0; j < j1; j++)
	{
		uint32_t *d = g_px + size_t(y + j) * g_stride + size_t(x);
		const uint32_t *s = img->px + size_t(j) * size_t(img->w);
		for (int i = i0; i < i1; i++) d[i] = over(d[i], k >= 256 ? s[i] : fade(s[i], k));
	}
}

} // extern "C"
