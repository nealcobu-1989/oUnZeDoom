// libounze - translations. See ounze_i18n.h.
// Copyright (c) 2026 oUnZe contributors
// SPDX-License-Identifier: Zlib
#include <switch.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include "ounze/ounze.h"
#include "ounze/ounze_i18n.h"

namespace {

const ounze_tr_row k_own[] = {
#include "i18n_strings.inc"
};

// Every table added, flattened into one array sorted by the English text. Later tables come first among equal
// keys, so std::lower_bound finds the newest row.
struct Key { const char *en; const ounze_tr_row *row; unsigned order; };
std::vector<Key> g_index;
unsigned g_order;
bool g_own_added;

void add_rows(const ounze_tr_row *rows, size_t count)
{
	unsigned order = ++g_order;
	for (size_t i = 0; i < count; i++)
		if (rows[i].s[OUNZE_LANG_EN]) g_index.push_back({ rows[i].s[OUNZE_LANG_EN], &rows[i], order });
	std::stable_sort(g_index.begin(), g_index.end(), [](const Key &a, const Key &b) {
		int c = strcmp(a.en, b.en);
		return c != 0 ? c < 0 : a.order > b.order;
	});
}

void ensure_own()
{
	if (g_own_added) return;
	g_own_added = true;
	add_rows(k_own, sizeof k_own / sizeof k_own[0]);
}

const ounze_tr_row *find(const char *en)
{
	ensure_own();
	auto it = std::lower_bound(g_index.begin(), g_index.end(), en,
		[](const Key &k, const char *s) { return strcmp(k.en, s) < 0; });
	if (it == g_index.end() || strcmp(it->en, en) != 0) return nullptr;
	return it->row;
}

int g_choice = OUNZE_LANG_AUTO;
int g_lang = OUNZE_LANG_EN;
int g_console = -1;
const char *g_console_tag = "en-US";
const char *g_tag = "en-US";

const char *const k_names[OUNZE_LANG_COUNT] = { "English", "Español", "Français", "Português (Brasil)", "Deutsch",
	"Italiano", "Русский", "日本語", "简体中文", "한국어", "Nederlands" };
const char *const k_codes[OUNZE_LANG_COUNT] = { "en", "es", "fr", "pt", "de", "it", "ru", "ja", "zh", "ko", "nl" };
const char *const k_tags[OUNZE_LANG_COUNT] = { "en-US", "es-419", "fr-FR", "pt-BR", "de-DE", "it-IT", "ru-RU", "ja-JP",
	"zh-Hans", "ko-KR", "nl-NL" };

void read_console()
{
	if (g_console >= 0) return;
	g_console = OUNZE_LANG_EN;
	u64 code = 0;
	SetLanguage l = SetLanguage_ENUS;
	if (R_FAILED(setInitialize())) { ounze_log("Language: settings service unavailable, using English\n"); return; }
	bool ok = R_SUCCEEDED(setGetSystemLanguage(&code)) && R_SUCCEEDED(setMakeLanguage(code, &l));
	setExit();
	if (!ok) { ounze_log("Language: the console's language could not be read, using English\n"); return; }
	struct M { SetLanguage sys; int ours; const char *tag; };
	static const M map[] = {
		{ SetLanguage_JA, OUNZE_LANG_JA, "ja-JP" }, { SetLanguage_ENUS, OUNZE_LANG_EN, "en-US" },
		{ SetLanguage_ENGB, OUNZE_LANG_EN, "en-GB" }, { SetLanguage_FR, OUNZE_LANG_FR, "fr-FR" },
		{ SetLanguage_FRCA, OUNZE_LANG_FR, "fr-CA" }, { SetLanguage_DE, OUNZE_LANG_DE, "de-DE" },
		{ SetLanguage_IT, OUNZE_LANG_IT, "it-IT" }, { SetLanguage_ES, OUNZE_LANG_ES, "es-ES" },
		{ SetLanguage_ES419, OUNZE_LANG_ES, "es-419" }, { SetLanguage_ZHCN, OUNZE_LANG_ZH, "zh-Hans" },
		{ SetLanguage_ZHHANS, OUNZE_LANG_ZH, "zh-Hans" },
		// No Traditional Chinese table: Simplified is the nearest we have.
		{ SetLanguage_ZHTW, OUNZE_LANG_ZH, "zh-Hant" }, { SetLanguage_ZHHANT, OUNZE_LANG_ZH, "zh-Hant" },
		{ SetLanguage_KO, OUNZE_LANG_KO, "ko-KR" }, { SetLanguage_NL, OUNZE_LANG_NL, "nl-NL" },
		{ SetLanguage_PT, OUNZE_LANG_PT, "pt-PT" }, { SetLanguage_PTBR, OUNZE_LANG_PT, "pt-BR" },
		{ SetLanguage_RU, OUNZE_LANG_RU, "ru-RU" },
	};
	for (const M &m : map)
		if (m.sys == l) { g_console = m.ours; g_console_tag = m.tag; break; }
	ounze_log("Language: console %d (%s)\n", (int)l, g_console_tag);
}

size_t plural_form(int lang, long n)
{
	if (n < 0) n = -n;
	switch (lang)
	{
	case OUNZE_LANG_JA: case OUNZE_LANG_ZH: case OUNZE_LANG_KO: return 0;
	case OUNZE_LANG_FR: case OUNZE_LANG_PT: return n <= 1 ? 0 : 1;
	case OUNZE_LANG_RU:
		if (n % 10 == 1 && n % 100 != 11) return 0;
		if (n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 12 || n % 100 > 14)) return 1;
		return 2;
	default: return n == 1 ? 0 : 1;
	}
}

// Replaces {0}..{9} with args[i]; an index without an argument is dropped.
std::string substitute(const char *s, const std::vector<std::string> &args)
{
	std::string out;
	for (const char *p = s; *p; p++)
	{
		if (p[0] == '{' && p[1] >= '0' && p[1] <= '9' && p[2] == '}')
		{
			size_t i = size_t(p[1] - '0');
			if (i < args.size()) out += args[i];
			p += 2;
		}
		else out += *p;
	}
	return out;
}

// The form number k of "a|b|c" (the last one when there are fewer).
std::string form_of(const char *s, size_t k)
{
	const char *start = s;
	for (size_t i = 0; i < k; i++)
	{
		const char *bar = strchr(start, '|');
		if (!bar) break;
		start = bar + 1;
	}
	const char *end = strchr(start, '|');
	return end ? std::string(start, size_t(end - start)) : std::string(start);
}

const char *copy_out(char *out, size_t size, const std::string &s)
{
	if (!out || !size) return out;
	snprintf(out, size, "%s", s.c_str());
	return out;
}

std::string plural(const char *en, long n, std::vector<std::string> args)
{
	const char *t = ounze_tr(en);
	std::string form = form_of(t, plural_form(t == en ? OUNZE_LANG_EN : g_lang, n));
	args.insert(args.begin(), std::to_string(n));
	return substitute(form.c_str(), args);
}

} // namespace

extern "C" {

void ounze_i18n_add(const ounze_tr_row *rows, size_t count)
{
	ensure_own();
	add_rows(rows, count);
}

void ounze_i18n_set(int choice)
{
	read_console();
	g_choice = choice >= 0 && choice < OUNZE_LANG_COUNT ? choice : OUNZE_LANG_AUTO;
	g_lang = g_choice == OUNZE_LANG_AUTO ? g_console : g_choice;
	g_tag = g_choice == OUNZE_LANG_AUTO || g_choice == g_console ? g_console_tag : k_tags[g_choice];
	setenv("LANG", g_tag, 1);
	ounze_log("Language: %s (%s)\n", k_codes[g_lang], g_tag);
}

int ounze_i18n_choice(void) { return g_choice; }
int ounze_i18n_lang(void) { return g_lang; }
int ounze_i18n_console(void) { read_console(); return g_console; }
const char *ounze_i18n_tag(void) { return g_tag; }
const char *ounze_i18n_name(int lang) { return lang >= 0 && lang < OUNZE_LANG_COUNT ? k_names[lang] : "Auto"; }
const char *ounze_i18n_code(int choice) { return choice >= 0 && choice < OUNZE_LANG_COUNT ? k_codes[choice] : "auto"; }

int ounze_i18n_from_code(const char *code)
{
	for (int i = 0; code && i < OUNZE_LANG_COUNT; i++)
		if (!strcmp(code, k_codes[i])) return i;
	return OUNZE_LANG_AUTO;
}

const char *ounze_tr(const char *en)
{
	if (!en || g_lang == OUNZE_LANG_EN) return en;
	const ounze_tr_row *r = find(en);
	const char *t = r ? r->s[g_lang] : nullptr;
	return t && *t ? t : en;
}

const char *ounze_trf(char *out, size_t size, const char *en, ...)
{
	std::vector<std::string> args;
	va_list ap;
	va_start(ap, en);
	while (const char *a = va_arg(ap, const char *)) args.push_back(a);
	va_end(ap);
	return copy_out(out, size, substitute(ounze_tr(en), args));
}

const char *ounze_trn(char *out, size_t size, const char *en, long n, ...)
{
	std::vector<std::string> args;
	va_list ap;
	va_start(ap, n);
	while (const char *a = va_arg(ap, const char *)) args.push_back(a);
	va_end(ap);
	return copy_out(out, size, plural(en, n, args));
}

} // extern "C"

namespace ounze {

std::string T(const std::string &en) { return ounze_tr(en.c_str()); }
std::string F(const char *en, std::initializer_list<std::string> args)
{
	return substitute(ounze_tr(en), std::vector<std::string>(args));
}
std::string N(const char *en, long n, std::initializer_list<std::string> args)
{
	return plural(en, n, std::vector<std::string>(args));
}

} // namespace ounze
