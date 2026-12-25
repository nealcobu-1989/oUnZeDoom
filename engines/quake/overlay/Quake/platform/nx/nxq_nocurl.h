/*
Copyright (C) 2026 oUnZe contributors
SPDX-License-Identifier: GPL-2.0-or-later

nxq_nocurl.h - stands in for <curl/curl.h> in content/addons.c on the consoles (apply.py, "NXPORT nocurl").
The add-on downloader is switched off there: curl_global_init fails, so addons.c sets addon_disabled and the
"Add-ons" menu shows what is already on the SD card. Add-ons are copied to the SD card from a PC instead.
*/
#ifndef NXQ_NOCURL_H
#define NXQ_NOCURL_H

#define LIBCURL_VERSION_NUM 0x080000
typedef void	CURL;
typedef long long curl_off_t;
typedef int		CURLcode;
#define CURLE_OK			   0
#define CURL_GLOBAL_DEFAULT	   3
#define CURLPROTO_HTTPS		   2
#define CURLSSLOPT_NATIVE_CA   16
enum
{
	CURLOPT_URL = 1,
	CURLOPT_PROTOCOLS,
	CURLOPT_REDIR_PROTOCOLS,
	CURLOPT_PROTOCOLS_STR,
	CURLOPT_REDIR_PROTOCOLS_STR,
	CURLOPT_FOLLOWLOCATION,
	CURLOPT_MAXREDIRS,
	CURLOPT_FAILONERROR,
	CURLOPT_USERAGENT,
	CURLOPT_SSL_OPTIONS,
	CURLOPT_PROXY_SSL_OPTIONS,
	CURLOPT_CONNECTTIMEOUT,
	CURLOPT_LOW_SPEED_LIMIT,
	CURLOPT_LOW_SPEED_TIME,
	CURLOPT_NOSIGNAL,
	CURLOPT_WRITEFUNCTION,
	CURLOPT_XFERINFOFUNCTION,
	CURLOPT_NOPROGRESS,
};
#define CURLINFO_RESPONSE_CODE 1

static inline CURLcode curl_global_init (long flags)
{
	(void)flags;
	return 2; // CURLE_FAILED_INIT: no downloads on the console
}
static inline void		  curl_global_cleanup (void) {}
static inline CURL		 *curl_easy_init (void) { return NULL; }
static inline void		  curl_easy_cleanup (CURL *c) { (void)c; }
static inline CURLcode	  curl_easy_perform (CURL *c) { (void)c; return 2; }
static inline const char *curl_easy_strerror (CURLcode code) { (void)code; return "downloads are not available on this console"; }
#define curl_easy_setopt(c, opt, ...)  ((void)(c), (void)(opt), 0)
#define curl_easy_getinfo(c, info, p)  ((void)(c), (void)(info), *(p) = 0, 0)

#endif
