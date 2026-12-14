// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_drdecoder.cpp - Switch 2: Ogg Vorbis, FLAC, MP3 and WAV decoding built in.
// ZMusic normally loads libsndfile and libmpg123 at run time, which a console can't do, so music and sounds in those
// formats (Brutal Doom's, IDKFA's soundtrack) stayed silent. This decoder reads the whole file into memory and decodes
// it with stb_vorbis and dr_flac / dr_mp3 / dr_wav (all public domain or MIT-0, in thirdparty/drlibs).
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "zmusic/sounddecoder.h"
#include "nx_drdecoder.h"

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "../../thirdparty/drlibs/stb_vorbis.c"
#undef L
#undef C
#undef R
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#include "../../thirdparty/drlibs/dr_flac.h"
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "../../thirdparty/drlibs/dr_mp3.h"
#define DR_WAV_IMPLEMENTATION
#define DR_WAV_NO_STDIO
#include "../../thirdparty/drlibs/dr_wav.h"

namespace {

enum Kind { K_NONE, K_VORBIS, K_FLAC, K_MP3, K_WAV };

static Kind Sniff(const uint8_t *p, size_t n)
{
	if (n >= 4 && !memcmp(p, "OggS", 4)) return K_VORBIS;
	if (n >= 4 && !memcmp(p, "fLaC", 4)) return K_FLAC;
	if (n >= 12 && (!memcmp(p, "RIFF", 4) || !memcmp(p, "RIFX", 4) || !memcmp(p, "RF64", 4)) && !memcmp(p + 8, "WAVE", 4)) return K_WAV;
	if (n >= 10 && !memcmp(p, "ID3", 3)) return K_MP3;
	// A bare MPEG audio frame: 11 sync bits, layer III, a valid bitrate and sample rate.
	if (n >= 4 && p[0] == 0xFF && (p[1] & 0xE0) == 0xE0 && ((p[1] >> 1) & 3) == 1 && (p[2] >> 4) != 15 && (p[2] >> 4) != 0 &&
		((p[2] >> 2) & 3) != 3) return K_MP3;
	return K_NONE;
}

struct DrDecoder : public SoundDecoder
{
	std::vector<uint8_t> data;
	Kind kind = K_NONE;
	stb_vorbis *vorbis = nullptr;
	drflac *flac = nullptr;
	drmp3 mp3;
	drwav wav;
	bool mp3Open = false, wavOpen = false;
	int rate = 0, channels = 0;
	uint64_t pos = 0;      // in frames

	~DrDecoder() override { Close(); }

	void Close()
	{
		if (vorbis) stb_vorbis_close(vorbis), vorbis = nullptr;
		if (flac) drflac_close(flac), flac = nullptr;
		if (mp3Open) drmp3_uninit(&mp3), mp3Open = false;
		if (wavOpen) drwav_uninit(&wav), wavOpen = false;
	}

	bool Start()
	{
		pos = 0;
		switch (kind)
		{
		case K_VORBIS:
		{
			int err = 0;
			vorbis = stb_vorbis_open_memory(data.data(), (int)data.size(), &err, nullptr);
			if (!vorbis) return false;
			stb_vorbis_info i = stb_vorbis_get_info(vorbis);
			rate = (int)i.sample_rate; channels = i.channels;
			break;
		}
		case K_FLAC:
			flac = drflac_open_memory(data.data(), data.size(), nullptr);
			if (!flac) return false;
			rate = (int)flac->sampleRate; channels = flac->channels;
			break;
		case K_MP3:
			if (!drmp3_init_memory(&mp3, data.data(), data.size(), nullptr)) return false;
			mp3Open = true;
			rate = (int)mp3.sampleRate; channels = (int)mp3.channels;
			break;
		case K_WAV:
			if (!drwav_init_memory(&wav, data.data(), data.size(), nullptr)) return false;
			wavOpen = true;
			rate = (int)wav.sampleRate; channels = wav.channels;
			break;
		default:
			return false;
		}
		return rate > 0 && (channels == 1 || channels == 2);
	}

	bool open(MusicIO::FileInterface *reader) override
	{
		long start = reader->tell();
		uint8_t head[16] = {};
		long got = reader->read(head, sizeof head);
		kind = got > 0 ? Sniff(head, (size_t)got) : K_NONE;
		if (kind == K_NONE) return false;
		long len = reader->filelength() - start;
		if (len <= 0 || len > 256 * 1024 * 1024) return false;
		data.resize((size_t)len);
		reader->seek(start, SEEK_SET);
		if (reader->read(data.data(), (int32_t)len) != len) { data.clear(); return false; }
		if (!Start()) { Close(); data.clear(); return false; }
		// Success: the decoder owns the reader now, and has everything it needs from it.
		reader->close();
		return true;
	}

	void getInfo(int *samplerate, ChannelConfig *chans, SampleType *type) override
	{
		*samplerate = rate;
		*chans = channels == 2 ? ChannelConfig_Stereo : ChannelConfig_Mono;
		*type = SampleType_Int16;
	}

	size_t read(char *buffer, size_t bytes) override
	{
		const size_t frameBytes = (size_t)channels * 2;
		uint64_t frames = bytes / frameBytes, done = 0;
		int16_t *out = (int16_t *)buffer;
		switch (kind)
		{
		case K_VORBIS:
			while (done < frames)
			{
				int want = (int)((frames - done) > 65536 ? 65536 : (frames - done));
				int n = stb_vorbis_get_samples_short_interleaved(vorbis, channels, out + done * channels, want * channels);
				if (n <= 0) break;
				done += (uint64_t)n;
			}
			break;
		case K_FLAC: done = drflac_read_pcm_frames_s16(flac, frames, out); break;
		case K_MP3: done = drmp3_read_pcm_frames_s16(&mp3, frames, out); break;
		case K_WAV: done = drwav_read_pcm_frames_s16(&wav, frames, out); break;
		default: break;
		}
		pos += done;
		return (size_t)(done * frameBytes);
	}

	bool seek(size_t offset, bool ms, bool mayrestart) override
	{
		uint64_t frame = ms ? (uint64_t)((double)offset / 1000. * rate) : (uint64_t)offset;
		bool ok = false;
		switch (kind)
		{
		case K_VORBIS: ok = stb_vorbis_seek(vorbis, (unsigned)frame) != 0; break;
		case K_FLAC: ok = drflac_seek_to_pcm_frame(flac, frame) != 0; break;
		case K_MP3: ok = drmp3_seek_to_pcm_frame(&mp3, frame) != 0; break;
		case K_WAV: ok = drwav_seek_to_pcm_frame(&wav, frame) != 0; break;
		default: break;
		}
		if (!ok && frame == 0)
		{
			// Starting over from the top always works.
			Close();
			ok = Start();
		}
		if (ok) pos = frame;
		return ok;
	}

	size_t getSampleOffset() override { return (size_t)pos; }

	size_t getSampleLength() override
	{
		switch (kind)
		{
		case K_VORBIS: return stb_vorbis_stream_length_in_samples(vorbis);
		case K_FLAC: return (size_t)flac->totalPCMFrameCount;
		case K_MP3: return (size_t)drmp3_get_pcm_frame_count(&mp3);
		case K_WAV: return (size_t)wav.totalPCMFrameCount;
		default: return 0;
		}
	}
};

} // namespace

SoundDecoder *NX_CreateDrDecoder(MusicIO::FileInterface *reader)
{
	auto pos = reader->tell();
	DrDecoder *d = new DrDecoder;
	if (d->open(reader)) return d;
	delete d;
	reader->seek(pos, SEEK_SET);
	return nullptr;
}
