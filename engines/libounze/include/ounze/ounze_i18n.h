/* libounze - the language of an engine's own screens (launcher, error screen, messages).
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 *
 * Strings are written in English in the code and looked up in translation tables. libounze has its own table for
 * its screens; an engine adds its tables with ounze_i18n_add(). A string with no translation stays in English.
 * Placeholders: {0} {1} ... (each language puts them where it needs). Plural forms: "{0} file|{0} files", with as
 * many forms as the language has (Russian: one|few|many; Japanese, Chinese, Korean: one form).
 * Keying the tables by the English text is an idea first seen in Didier's UZDoom NX2 launcher.
 */
#pragma once
#include <stddef.h>

#ifdef __cplusplus
#include <initializer_list>
#include <string>
extern "C" {
#endif

enum
{
	OUNZE_LANG_AUTO = -1,   /* the console's language */
	OUNZE_LANG_EN, OUNZE_LANG_ES, OUNZE_LANG_FR, OUNZE_LANG_PT, OUNZE_LANG_DE, OUNZE_LANG_IT, OUNZE_LANG_RU,
	OUNZE_LANG_JA, OUNZE_LANG_ZH, OUNZE_LANG_KO, OUNZE_LANG_NL,
	OUNZE_LANG_COUNT
};

/* One row of a table: English (the key), then Spanish (Latin America), French, Portuguese (Brazil), German,
 * Italian, Russian, Japanese, Simplified Chinese, Korean, Dutch. NULL or "" = not translated. */
typedef struct ounze_tr_row { const char *s[OUNZE_LANG_COUNT]; } ounze_tr_row;

/* Adds a table (kept by pointer: give static data). Later tables win for the same English text. */
void ounze_i18n_add(const ounze_tr_row *rows, size_t count);
/* OUNZE_LANG_AUTO or a language. Reads the console's language the first time. Also sets LANG to the BCP 47 tag
 * of the language (see ounze_i18n_tag), for engines that follow it. */
void ounze_i18n_set(int choice);
int ounze_i18n_choice(void);             /* OUNZE_LANG_AUTO or a language */
int ounze_i18n_lang(void);               /* the language in use */
int ounze_i18n_console(void);            /* the console's language (English when it is not one of ours) */
const char *ounze_i18n_tag(void);        /* "en-US", "es-419", "pt-BR", "zh-Hans"...: of the language in use */
const char *ounze_i18n_name(int lang);   /* "English", "Español"... in that language; "Auto" for OUNZE_LANG_AUTO */
const char *ounze_i18n_code(int choice); /* "auto", "en", "es"... for settings files */
int ounze_i18n_from_code(const char *code);   /* back; unknown gives OUNZE_LANG_AUTO */

const char *ounze_tr(const char *en);
/* Translation with {0}, {1}... replaced by the string arguments, which end with NULL. Returns out. */
const char *ounze_trf(char *out, size_t size, const char *en, ...);
/* Count: picks the plural form for n; {0} is n and the string arguments (ending with NULL) are {1}, {2}... */
const char *ounze_trn(char *out, size_t size, const char *en, long n, ...);

#ifdef __cplusplus
}

namespace ounze {
inline const char *T(const char *en) { return ounze_tr(en); }
std::string T(const std::string &en);
std::string F(const char *en, std::initializer_list<std::string> args);
std::string N(const char *en, long n, std::initializer_list<std::string> args = {});
}
#endif
