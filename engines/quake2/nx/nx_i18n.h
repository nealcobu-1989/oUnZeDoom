// Copyright 2026 UZDoom for Switch 2 contributors (copied from oUnZeDoom for the Quake II port, see CREDITS)
// SPDX-License-Identifier: GPL-2.0-or-later
// nx_i18n.h - the language of the port's own screens (launcher, error screen).
//
// The port's texts are looked up by their English wording in nx_i18n_strings.inc, one row per text and one column per
// language. A text with no row, or an empty column, stays in English. (UZDoom NX2's launcher, by DidierSardine, works
// by English keys too: the idea came from there, this code is our own.)
#pragma once

#ifdef __cplusplus
#include <initializer_list>
#include <string>
extern "C" {
#endif

enum
{
	NXL_AUTO = -1,      // the console's language
	NXL_EN, NXL_ES, NXL_FR, NXL_PT, NXL_DE, NXL_IT, NXL_RU, NXL_JA, NXL_ZH, NXL_KO, NXL_NL,
	NXL_COUNT
};

// choice: NXL_AUTO or NXL_*. Reads the console's language the first time. Also sets LANG for the engine, whose
// "language" setting is "auto" unless the player picked one in the game's menu.
void nxi18n_set(int choice);
int nxi18n_choice(void);                 // NXL_AUTO or NXL_*
int nxi18n_lang(void);                   // the language in use (NXL_*)
int nxi18n_console(void);                // the console's language, as one of ours (English when we have no such)
const char *nxi18n_name(int lang);       // its own name: "English", "Español", "日本語"...
const char *nxi18n_code(int choice);     // "auto", "en", "es"... (launcher settings file)
int nxi18n_from_code(const char *code);  // and back; unknown codes give NXL_AUTO
const char *nxi18n_tr(const char *en);   // translation of an English string

#ifdef __cplusplus
}

namespace nxi18n {
inline const char *T(const char *en) { return nxi18n_tr(en); }
std::string T(const std::string &en);
// Translation with {0}, {1}... filled in, so that each language can put them where it needs.
std::string F(const char *en, std::initializer_list<std::string> args);
// A count: en holds the singular and the plural, "{0} file|{0} files". Each translation has as many forms as its
// language needs (Russian three, Chinese, Japanese and Korean one), and the right one is picked for n. {0} is n,
// {1}, {2}... are args.
std::string N(const char *en, long n, std::initializer_list<std::string> args = {});
}
#endif
