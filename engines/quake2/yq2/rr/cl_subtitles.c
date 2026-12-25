/*
 * Copyright (C) 2026 oUnZe contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 *
 * =======================================================================
 *
 * Subtitles for the cinematics: the Quake II re-release ships a SubRip
 * (.srt) file next to each video, video/<name>.srt in English and
 * video/<name>_<code>.srt in the other languages (de, es, fr, it, ru).
 * The language follows the "language" cvar (the one that picks
 * localization/loc_<language>.txt); a missing translation falls back to
 * English. "cl_subtitles 0" turns them off.
 *
 * =======================================================================
 */

#include "header/client.h"

typedef struct
{
	int start, end; /* milliseconds */
	char *text;     /* lines separated by '\n' */
} subtitle_t;

#define MAX_SUBTITLES 1024
#define MAX_SUBTITLE_LINES 6

static subtitle_t subtitles[MAX_SUBTITLES];
static int nsubtitles;
static char *subtitle_text;
static cvar_t *cl_subtitles;

static const struct
{
	const char *language;
	const char *code;
} subtitle_codes[] = {
	{"french", "fr"},
	{"german", "de"},
	{"italian", "it"},
	{"russian", "ru"},
	{"spanish", "es"},
};

void
SCR_FreeSubtitles(void)
{
	if (subtitle_text)
	{
		Z_Free(subtitle_text);
		subtitle_text = NULL;
	}

	nsubtitles = 0;
}

/* "HH:MM:SS,mmm" (or with '.'), returns the end of what it read, NULL if it is not a time */
static const char *
SCR_ParseSrtTime(const char *s, int *ms)
{
	int h, m, sec, milli = 0;
	char *end;

	h = (int)strtol(s, &end, 10);
	if (end == s || *end != ':')
	{
		return NULL;
	}

	s = end + 1;
	m = (int)strtol(s, &end, 10);
	if (end == s || *end != ':')
	{
		return NULL;
	}

	s = end + 1;
	sec = (int)strtol(s, &end, 10);
	if (end == s)
	{
		return NULL;
	}

	s = end;
	if (*s == ',' || *s == '.')
	{
		s++;
		milli = (int)strtol(s, &end, 10);
		s = end;
	}

	*ms = ((h * 60 + m) * 60 + sec) * 1000 + milli;
	return s;
}

/* copies one line of text without SubRip tags (<i>, </font>, {\an8}) */
static char *
SCR_CopySrtLine(char *out, const char *in, size_t len)
{
	size_t i;

	for (i = 0; i < len; i++)
	{
		if (in[i] == '<')
		{
			const char *close = memchr(in + i, '>', len - i);

			if (close)
			{
				i = close - in;
				continue;
			}
		}
		else if (in[i] == '{' && (i + 1 < len) && in[i + 1] == '\\')
		{
			const char *close = memchr(in + i, '}', len - i);

			if (close)
			{
				i = close - in;
				continue;
			}
		}

		*out++ = in[i];
	}

	return out;
}

static void
SCR_ParseSubtitles(const char *data, int len)
{
	const char *s = data, *end = data + len;
	char *out;

	subtitle_text = Z_Malloc(len + 1);
	out = subtitle_text;

	/* UTF-8 byte order mark */
	if (len >= 3 && (byte)s[0] == 0xEF && (byte)s[1] == 0xBB && (byte)s[2] == 0xBF)
	{
		s += 3;
	}

	while (s < end && nsubtitles < MAX_SUBTITLES)
	{
		const char *line_end, *arrow, *t;
		int start, stop, nlines = 0;
		char *text;

		/* find the next time line ("... --> ...") */
		line_end = memchr(s, '\n', end - s);
		if (!line_end)
		{
			line_end = end;
		}

		arrow = NULL;
		for (t = s; t + 3 <= line_end; t++)
		{
			if (t[0] == '-' && t[1] == '-' && t[2] == '>')
			{
				arrow = t;
				break;
			}
		}

		if (!arrow || !SCR_ParseSrtTime(s, &start))
		{
			s = line_end + 1;
			continue;
		}

		t = arrow + 3;
		while (t < line_end && *t == ' ')
		{
			t++;
		}

		if (!SCR_ParseSrtTime(t, &stop))
		{
			s = line_end + 1;
			continue;
		}

		/* the text, up to an empty line */
		s = line_end + 1;
		text = out;

		while (s < end)
		{
			size_t l;

			line_end = memchr(s, '\n', end - s);
			if (!line_end)
			{
				line_end = end;
			}

			l = line_end - s;
			if (l && s[l - 1] == '\r')
			{
				l--;
			}

			if (!l)
			{
				s = line_end + 1;
				break;
			}

			if (nlines < MAX_SUBTITLE_LINES)
			{
				if (nlines)
				{
					*out++ = '\n';
				}

				out = SCR_CopySrtLine(out, s, l);
				nlines++;
			}

			s = line_end + 1;
		}

		*out++ = 0;

		if (nlines)
		{
			subtitles[nsubtitles].start = start;
			subtitles[nsubtitles].end = stop;
			subtitles[nsubtitles].text = text;
			nsubtitles++;
		}
	}
}

static qboolean
SCR_LoadSubtitleFile(const char *name)
{
	char *data;
	int len;

	len = FS_LoadFile(name, (void **)&data);

	if (!data || len <= 0)
	{
		return false;
	}

	SCR_ParseSubtitles(data, len);
	FS_FreeFile(data);

	Com_DPrintf("%s: %d subtitles\n", name, nsubtitles);
	return nsubtitles > 0;
}

/* name: the video's name without its extension, as in video/<name>.ogv */
void
SCR_LoadSubtitles(const char *name)
{
	const cvar_t *language;
	char path[MAX_QPATH];
	size_t i;

	SCR_FreeSubtitles();

	if (!cl_subtitles)
	{
		cl_subtitles = Cvar_Get("cl_subtitles", "1", CVAR_ARCHIVE);
	}

	if (!cl_subtitles->value)
	{
		return;
	}

	language = Cvar_Get("language", "english", CVAR_ARCHIVE);

	for (i = 0; i < sizeof(subtitle_codes) / sizeof(subtitle_codes[0]); i++)
	{
		if (!Q_stricmp(language->string, subtitle_codes[i].language))
		{
			Com_sprintf(path, sizeof(path), "video/%s_%s.srt", name, subtitle_codes[i].code);

			if (SCR_LoadSubtitleFile(path))
			{
				return;
			}

			SCR_FreeSubtitles();
			break;
		}
	}

	Com_sprintf(path, sizeof(path), "video/%s.srt", name);

	if (!SCR_LoadSubtitleFile(path))
	{
		SCR_FreeSubtitles();
	}
}

/* number of characters (UTF-8 code points) in the first len bytes */
static int
SCR_Utf8Length(const char *s, size_t len)
{
	int n = 0;
	size_t i;

	for (i = 0; i < len; i++)
	{
		if (((byte)s[i] & 0xC0) != 0x80)
		{
			n++;
		}
	}

	return n;
}

/* time: milliseconds since the video started; x, y, w, h: where the video is drawn */
void
SCR_DrawSubtitles(int time, int x, int y, int w, int h)
{
	const subtitle_t *sub = NULL;
	const char *lines[MAX_SUBTITLE_LINES * 2];
	size_t lens[MAX_SUBTITLE_LINES * 2];
	int nlines = 0, maxchars, i, line_h, top, widest = 0;
	float scale;
	const char *s;

	if (!nsubtitles)
	{
		return;
	}

	for (i = 0; i < nsubtitles; i++)
	{
		if (time >= subtitles[i].start && time < subtitles[i].end)
		{
			sub = &subtitles[i];
			break;
		}
	}

	if (!sub)
	{
		return;
	}

	scale = SCR_GetConsoleScale();
	maxchars = (int)((viddef.width * 0.9f) / (8 * scale));
	if (maxchars < 8)
	{
		maxchars = 8;
	}

	/* split into lines, and long lines at spaces */
	s = sub->text;
	while (*s && nlines < MAX_SUBTITLE_LINES * 2)
	{
		size_t len = strcspn(s, "\n");

		while (SCR_Utf8Length(s, len) > maxchars && nlines < MAX_SUBTITLE_LINES * 2 - 1)
		{
			size_t cut = 0, j, chars = 0;

			for (j = 0; j < len && chars <= (size_t)maxchars; j++)
			{
				if (((byte)s[j] & 0xC0) != 0x80)
				{
					chars++;
				}

				if (s[j] == ' ' && chars <= (size_t)maxchars)
				{
					cut = j;
				}
			}

			if (!cut)
			{
				break;
			}

			lines[nlines] = s;
			lens[nlines++] = cut;
			s += cut + 1;
			len -= cut + 1;
		}

		lines[nlines] = s;
		lens[nlines++] = len;
		s += len;

		if (*s == '\n')
		{
			s++;
		}
	}

	for (i = 0; i < nlines; i++)
	{
		int chars = SCR_Utf8Length(lines[i], lens[i]);

		if (chars > widest)
		{
			widest = chars;
		}
	}

	line_h = 10 * scale;
	top = y + h - (nlines + 2) * line_h;
	if (top + nlines * line_h > viddef.height - line_h)
	{
		top = viddef.height - (nlines + 1) * line_h;
	}

	/* a black band behind the text, so it reads on any picture */
	Draw_Fill((viddef.width - widest * 8 * scale) / 2 - 4 * scale, top - 2 * scale,
		widest * 8 * scale + 8 * scale, nlines * line_h + 2 * scale, 0);

	for (i = 0; i < nlines; i++)
	{
		char buf[512];
		size_t len = lens[i] < sizeof(buf) - 1 ? lens[i] : sizeof(buf) - 1;
		int chars;

		memcpy(buf, lines[i], len);
		buf[len] = 0;
		chars = SCR_Utf8Length(buf, len);

		Draw_StringScaled((viddef.width - chars * 8 * scale) / 2, top + i * line_h,
			scale, false, buf);
	}
}
