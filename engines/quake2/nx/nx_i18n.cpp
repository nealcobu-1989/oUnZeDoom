// Copyright 2026 UZDoom for Switch 2 contributors (copied from oUnZeDoom for the Quake II port, see CREDITS)
// SPDX-License-Identifier: GPL-2.0-or-later
// nx_i18n.cpp - the language of the port's own screens. See nx_i18n.h.
#include <switch.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <string_view>
#include <algorithm>
#include <vector>
#include "nx_hal.h"
#include "nx_i18n.h"

namespace {

struct Entry { const char *s[NXL_COUNT]; };   // en, es, fr, pt, de, it, ru, ja, zh, ko, nl

const Entry kStrings[] = {
#include "nx_i18n_strings.inc"
};

// The row of an English text, or null. The rows are looked up through an index sorted by that text, made on first use
// (the same method as libounze's src/i18n.cpp).
const Entry *find_row(const char *en)
{
	static std::vector<const Entry *> index;
	auto before = [](const Entry *e, const char *text) { return strcmp(e->s[NXL_EN], text) < 0; };
	if (index.empty())
	{
		for (const Entry &e : kStrings) if (e.s[NXL_EN]) index.push_back(&e);
		std::stable_sort(index.begin(), index.end(), [&](const Entry *a, const Entry *b) { return before(a, b->s[NXL_EN]); });
	}
	auto at = std::lower_bound(index.begin(), index.end(), en, before);
	return at != index.end() && !strcmp((*at)->s[NXL_EN], en) ? *at : nullptr;
}

int s_choice = NXL_AUTO;
int s_lang = NXL_EN;
int s_console = -1;            // not read yet
const char *s_consoleTag = "en-US";

// The console's language: ours, and its language tag (LANG).
void read_console()
{
	if (s_console >= 0) return;
	s_console = NXL_EN;
	u64 code = 0;
	SetLanguage l = SetLanguage_ENUS;
	if (R_FAILED(setInitialize())) { nxhal_log("Language: settings service failed, using English\n"); return; }
	bool ok = R_SUCCEEDED(setGetSystemLanguage(&code)) && R_SUCCEEDED(setMakeLanguage(code, &l));
	setExit();
	if (!ok) { nxhal_log("Language: could not read the console's language, using English\n"); return; }
	switch (l)
	{
	case SetLanguage_JA: s_console = NXL_JA; s_consoleTag = "ja"; break;
	case SetLanguage_ENGB: s_consoleTag = "en-GB"; break;
	case SetLanguage_FR: s_console = NXL_FR; s_consoleTag = "fr"; break;
	case SetLanguage_FRCA: s_console = NXL_FR; s_consoleTag = "fr"; break;
	case SetLanguage_DE: s_console = NXL_DE; s_consoleTag = "de"; break;
	case SetLanguage_IT: s_console = NXL_IT; s_consoleTag = "it"; break;
	case SetLanguage_ES: s_console = NXL_ES; s_consoleTag = "es"; break;
	case SetLanguage_ES419: s_console = NXL_ES; s_consoleTag = "es-MX"; break;
	case SetLanguage_ZHCN: case SetLanguage_ZHHANS:
	case SetLanguage_ZHTW: case SetLanguage_ZHHANT:   // no Traditional Chinese here: Simplified is the closest
		s_console = NXL_ZH; s_consoleTag = "zh-Hans"; break;
	case SetLanguage_KO: s_console = NXL_KO; s_consoleTag = "ko"; break;
	case SetLanguage_NL: s_console = NXL_NL; s_consoleTag = "nl"; break;
	case SetLanguage_PT: s_console = NXL_PT; s_consoleTag = "pt"; break;
	case SetLanguage_PTBR: s_console = NXL_PT; s_consoleTag = "pt-BR"; break;
	case SetLanguage_RU: s_console = NXL_RU; s_consoleTag = "ru"; break;
	default: break;
	}
	nxhal_log("Language: console %d (%s)\n", (int)l, s_consoleTag);
}

const char *const NAMES[NXL_COUNT] = { "English", "Español", "Français", "Português (Brasil)", "Deutsch", "Italiano", "Русский", "日本語",
	"简体中文", "한국어", "Nederlands" };
const char *const CODES[NXL_COUNT] = { "en", "es", "fr", "pt", "de", "it", "ru", "ja", "zh", "ko", "nl" };
// The tag when the language was picked in the launcher and differs from the console's.
const char *const TAGS[NXL_COUNT] = { "en-US", "es-MX", "fr", "pt-BR", "de", "it", "ru", "ja", "zh-Hans", "ko", "nl" };

// Which plural form a count takes in each language (CLDR rules for whole numbers).
size_t plural_form(int lang, long n)
{
	if (n < 0) n = -n;
	switch (lang)
	{
	case NXL_JA: case NXL_ZH: case NXL_KO: return 0;
	case NXL_FR: case NXL_PT: return n <= 1 ? 0 : 1;
	case NXL_RU:
		if (n % 10 == 1 && n % 100 != 11) return 0;
		if (n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 12 || n % 100 > 14)) return 1;
		return 2;
	default: return n == 1 ? 0 : 1;
	}
}

std::string fill(const std::string &s, std::initializer_list<std::string> args)
{
	std::string out;
	for (size_t i = 0; i < s.size(); i++)
	{
		if (s[i] == '{' && i + 2 < s.size() && s[i + 1] >= '0' && s[i + 1] <= '9' && s[i + 2] == '}')
		{
			size_t n = size_t(s[i + 1] - '0');
			if (n < args.size()) out += *(args.begin() + n);
			i += 2;
		}
		else out += s[i];
	}
	return out;
}

} // namespace

extern "C" {

void nxi18n_set(int choice)
{
	read_console();
	s_choice = choice >= 0 && choice < NXL_COUNT ? choice : NXL_AUTO;
	s_lang = s_choice == NXL_AUTO ? s_console : s_choice;
	// For the game: with Auto, or the console's own language, keep the console's tag (Korean, British English...).
	const char *tag = s_choice == NXL_AUTO || s_choice == s_console ? s_consoleTag : TAGS[s_choice];
	setenv("LANG", tag, 1);
	nxhal_log("Language: %s, game %s\n", CODES[s_lang], tag);
}

int nxi18n_choice(void) { return s_choice; }
int nxi18n_lang(void) { return s_lang; }
int nxi18n_console(void) { read_console(); return s_console; }
const char *nxi18n_name(int lang) { return lang >= 0 && lang < NXL_COUNT ? NAMES[lang] : "Auto"; }
const char *nxi18n_code(int choice) { return choice >= 0 && choice < NXL_COUNT ? CODES[choice] : "auto"; }

int nxi18n_from_code(const char *code)
{
	for (int i = 0; code && i < NXL_COUNT; i++) if (!strcmp(code, CODES[i])) return i;
	return NXL_AUTO;
}

const char *nxi18n_tr(const char *en)
{
	if (s_lang == NXL_EN || !en) return en;
	const Entry *row = find_row(en);
	return row && row->s[s_lang] && row->s[s_lang][0] ? row->s[s_lang] : en;
}

} // extern "C"

namespace nxi18n {

std::string T(const std::string &en) { return nxi18n_tr(en.c_str()); }

std::string F(const char *en, std::initializer_list<std::string> args) { return fill(nxi18n_tr(en), args); }

std::string N(const char *en, long n, std::initializer_list<std::string> args)
{
	const char *t = nxi18n_tr(en);
	size_t want = plural_form(t == en ? NXL_EN : s_lang, n);
	std::string form;
	for (size_t i = 0, k = 0;; k++)
	{
		size_t bar = std::string_view(t).find('|', i);
		form.assign(t + i, bar == std::string_view::npos ? strlen(t) - i : bar - i);
		if (k == want || bar == std::string_view::npos) break;   // missing forms: the last one
		i = bar + 1;
	}
	std::string num = std::to_string(n);
	switch (args.size())   // {0} is the count
	{
	case 0: return fill(form, { num });
	case 1: return fill(form, { num, *args.begin() });
	case 2: return fill(form, { num, *args.begin(), *(args.begin() + 1) });
	default: return fill(form, { num, *args.begin(), *(args.begin() + 1), *(args.begin() + 2) });
	}
}

} // namespace nxi18n
