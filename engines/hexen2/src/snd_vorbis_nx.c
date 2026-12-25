/* snd_vorbis_nx.c -- Ogg Vorbis music for uHexen2's streamer, decoded by stb_vorbis (public domain / MIT, Sean
 * Barrett and contributors; fetched by the build at a pinned commit). Takes the place of uHexen2's snd_vorbis.c,
 * which needs libvorbisfile or Tremor: neither is in devkitPro's Switch 2 package set. Same codec slot and name.
 * Copyright (C) 2026  ounze-hexen2 contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 */

#include "quakedef.h"

#if defined(USE_CODEC_VORBIS)
#include "snd_codec.h"
#include "snd_codeci.h"
#include "snd_vorbis.h"

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

static qboolean S_VORBIS_CodecInitialize (void)
{
	return true;
}

static void S_VORBIS_CodecShutdown (void)
{
}

static qboolean S_VORBIS_CodecOpenStream (snd_stream_t *stream)
{
	stb_vorbis	*v;
	stb_vorbis_info	info;
	int		err = 0;

	/* stb_vorbis reads the FILE itself, from where it stands, for the file's length (it may be inside a pak). */
	if (fseek (stream->fh.file, stream->fh.start, SEEK_SET) != 0)
		return false;
	v = stb_vorbis_open_file_section (stream->fh.file, 0, &err, NULL, (unsigned int) stream->fh.length);
	if (!v)
	{
		Con_Printf ("%s is not a valid Ogg Vorbis file (error %d).\n", stream->name, err);
		return false;
	}
	info = stb_vorbis_get_info (v);
	if (info.channels != 1 && info.channels != 2)
	{
		Con_Printf ("Unsupported number of channels %d in %s\n", info.channels, stream->name);
		stb_vorbis_close (v);
		return false;
	}
	stream->priv = v;
	stream->info.rate = info.sample_rate;
	stream->info.channels = info.channels;
	stream->info.bits = 16;
	stream->info.width = 2;
	return true;
}

static int S_VORBIS_CodecReadStream (snd_stream_t *stream, int bytes, void *buffer)
{
	stb_vorbis	*v = (stb_vorbis *) stream->priv;
	const int	ch = stream->info.channels;
	int		frames;

	frames = stb_vorbis_get_samples_short_interleaved (v, ch, (short *) buffer, bytes / 2);
	return frames * ch * 2;
}

static void S_VORBIS_CodecCloseStream (snd_stream_t *stream)
{
	stb_vorbis_close ((stb_vorbis *) stream->priv);
	S_CodecUtilClose (&stream);
}

static int S_VORBIS_CodecRewindStream (snd_stream_t *stream)
{
	return stb_vorbis_seek_start ((stb_vorbis *) stream->priv) ? 0 : -1;
}

snd_codec_t vorbis_codec =
{
	CODECTYPE_VORBIS,
	true,	/* always available. */
	"ogg",
	S_VORBIS_CodecInitialize,
	S_VORBIS_CodecShutdown,
	S_VORBIS_CodecOpenStream,
	S_VORBIS_CodecReadStream,
	S_VORBIS_CodecRewindStream,
	NULL, /* jump */
	S_VORBIS_CodecCloseStream,
	NULL
};
#endif	/* USE_CODEC_VORBIS */
