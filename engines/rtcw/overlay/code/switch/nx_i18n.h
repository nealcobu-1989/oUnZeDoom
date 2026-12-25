// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_i18n.h - the language of the port's own screens (launcher, error screen), in the eleven languages of oUnZeDoom.
// The same functions as oUnZeDoom's nx_i18n.h (C part), with this port's own, much shorter string table.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

enum
{
	NXL_AUTO = -1,      // the console's language
	NXL_EN, NXL_ES, NXL_FR, NXL_PT, NXL_DE, NXL_IT, NXL_RU, NXL_JA, NXL_ZH, NXL_KO, NXL_NL,
	NXL_COUNT
};

void nxi18n_set(int choice);             // NXL_AUTO or NXL_*
int nxi18n_choice(void);
int nxi18n_lang(void);                   // the language in use (NXL_*)
int nxi18n_console(void);                // the console's language, as one of ours (English when we have no such)
const char *nxi18n_name(int lang);       // its own name: "English", "Español", "日本語"...
const char *nxi18n_code(int choice);     // "auto", "en", "es"... (launcher settings file)
int nxi18n_from_code(const char *code);  // and back; unknown codes give NXL_AUTO
const char *nxi18n_tr(const char *en);   // translation of an English string (the English text when there is none)

#ifdef __cplusplus
}
#endif
