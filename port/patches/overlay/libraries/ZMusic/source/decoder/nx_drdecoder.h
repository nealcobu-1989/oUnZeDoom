// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_drdecoder.h - Switch 2: built-in Ogg Vorbis / FLAC / MP3 / WAV decoder (see nx_drdecoder.cpp).
#pragma once
struct SoundDecoder;
namespace MusicIO { struct FileInterface; }
// Takes over the reader when it succeeds; on failure the reader is back where it was.
SoundDecoder *NX_CreateDrDecoder(MusicIO::FileInterface *reader);
