/* cd_nx.c -- "CD audio" from files: the game's CD tracks as music/trackNN.ogg (the GOG edition ships them so, and a
 * CD can be ripped to the same names), streamed through uHexen2's background-music streamer.
 * The engine asks for CD tracks with the "cd" music setting; patches/apply.py stops BGM_PlayCDtrack from asking this
 * driver back.
 * Copyright (C) 2026  ounze-hexen2 contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 */

#include "quakedef.h"
#include "cdaudio.h"
#include "bgmusic.h"

static qboolean	cd_playing;	/* a track of ours is the music now */

int CDAudio_Play (byte track, qboolean looping)
{
	BGM_PlayCDtrack (track, looping);
	cd_playing = true;
	return 0;
}

void CDAudio_Stop (void)
{
	/* The game says "stop the CD" when the music setting is MIDI too: leave that music alone. */
	if (cd_playing)
		BGM_Stop ();
	cd_playing = false;
}

void CDAudio_Pause (void)
{
	if (cd_playing)
		BGM_Pause ();
}

void CDAudio_Resume (void)
{
	if (cd_playing)
		BGM_Resume ();
}

void CDAudio_Update (void)
{
}

int CDAudio_Init (void)
{
	Con_Printf ("CD audio: music/trackNN.ogg files\n");
	return 0;
}

void CDAudio_Shutdown (void)
{
	CDAudio_Stop ();
}
