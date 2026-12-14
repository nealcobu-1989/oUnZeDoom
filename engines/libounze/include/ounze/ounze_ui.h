/* libounze - a small software 2D renderer for menus: a 1920x1080 RGBA framebuffer on the default window, rectangles,
 * images (PNG/JPEG through stb_image) and text (TrueType through stb_truetype).
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 *
 * Fonts: by default the console's own shared fonts (every Switch has them in memory: Latin, Cyrillic, Japanese,
 * Chinese, Korean), so a program ships no font. An engine may give its own TTF files instead (romfs: or sdmc:);
 * letters missing from them still come from the console's fonts.
 * Close the UI (ounze_ui_shutdown) before a renderer (Vulkan, EGL) takes the window.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ounze_color { uint8_t r, g, b, a; } ounze_color;
static inline ounze_color ounze_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
	ounze_color c;
	c.r = r; c.g = g; c.b = b; c.a = a;
	return c;
}

enum { OUNZE_FONT_TITLE, OUNZE_FONT_BODY, OUNZE_FONT_MONO, OUNZE_FONT_COUNT };

typedef struct ounze_ui_config
{
	const char *font_files[OUNZE_FONT_COUNT];  /* optional TTF/OTF paths; NULL = the console's font */
} ounze_ui_config;

typedef struct ounze_image { int w, h; uint32_t *px; } ounze_image;   /* premultiplied RGBA, R in the low byte */

bool ounze_ui_init(const ounze_ui_config *cfg);   /* cfg may be NULL */
void ounze_ui_shutdown(void);
bool ounze_ui_ready(void);
int ounze_ui_width(void);    /* 1920 */
int ounze_ui_height(void);   /* 1080 */

void ounze_ui_begin(void);   /* takes the back buffer */
void ounze_ui_end(void);     /* shows it */

void ounze_ui_clear(ounze_color c);
void ounze_ui_rect(int x, int y, int w, int h, ounze_color c);       /* alpha-blended */
void ounze_ui_frame(int x, int y, int w, int h, int thick, ounze_color c);
void ounze_ui_vgradient(int x, int y, int w, int h, ounze_color top, ounze_color bottom);

/* Text: y is the top of the line, size is the em size in pixels. Returns the width drawn. */
int ounze_ui_text(int font, int size, int x, int y, const char *utf8, ounze_color c);
int ounze_ui_text_width(int font, int size, const char *utf8);
int ounze_ui_fit_size(int font, int size, const char *utf8, int max_w, int min_size);
/* Cuts utf8 to max_w with "..." into out. */
const char *ounze_ui_ellipsize(int font, int size, const char *utf8, int max_w, char *out, size_t out_size);
/* Word wrap (and between CJK letters). Returns the number of lines; draw=false only counts. */
int ounze_ui_wrap(int font, int size, int x, int y, int max_w, int line_h, const char *utf8, ounze_color c,
	int max_lines, bool draw);
/* A controller button drawn as a badge (OUNZE_B_A...), height size; returns its width. */
int ounze_ui_button(uint32_t button, int x, int y, int size);
/* Picks the console font for the letters Chinese, Japanese and Korean share (call after changing language). */
void ounze_ui_set_language(int lang);

bool ounze_ui_image_load(ounze_image *img, const char *path);
void ounze_ui_image_free(ounze_image *img);
void ounze_ui_blit(const ounze_image *img, int x, int y, float alpha);

#ifdef __cplusplus
}
#endif
