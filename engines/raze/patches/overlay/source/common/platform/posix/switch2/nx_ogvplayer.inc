// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_ogvplayer.inc - Ogg Theora/Vorbis cutscenes (.ogv) for Raze on Switch, through FFmpeg from devkitPro's portlibs.
// Included by movieplayer.cpp (patch "ogv-player"), after its MoviePlayer and MovieAudioTrack classes.
//
// Blood: Refreshed Supply ships the cutscenes of Death Wish and MARROW only as .ogv, while their .INI files still name
// .smk files; OpenMovie falls back from a missing .smk to the .ogv of the same name (patch "ogv-fallback").
// Video: decoded frame by frame, scaled to at most 1280x720 and handed to AnimTextures as RGB.
// Audio: the whole Vorbis track is decoded to 16-bit stereo when the movie opens (a few seconds of CPU, about 10 MB per
// minute) and streamed from memory; the audio clock paces the video, as in Raze's other players.
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/channel_layout.h>
#include <libavutil/imgutils.h>
}

namespace nxogv
{
static int Read(void *op, uint8_t *buf, int size)
{
	auto fr = static_cast<FileReader *>(op);
	auto n = fr->Read(buf, size);
	return n > 0 ? int(n) : AVERROR_EOF;
}

static int64_t Seek(void *op, int64_t off, int whence)
{
	auto fr = static_cast<FileReader *>(op);
	if (whence & AVSEEK_SIZE) return fr->GetLength();
	whence &= ~AVSEEK_FORCE;
	FileReader::ESeek origin = whence == SEEK_CUR ? FileReader::SeekCur : whence == SEEK_END ? FileReader::SeekEnd : FileReader::SeekSet;
	if (fr->Seek(off, origin) < 0) return -1;
	return fr->Tell();
}

// One opened file: FileReader -> AVIOContext -> AVFormatContext.
struct Source
{
	FileReader fr;
	AVIOContext *io = nullptr;
	AVFormatContext *fmt = nullptr;

	bool Open(const char *filename)
	{
		fr = fileSystem.ReopenFileReader(filename);
		if (!fr.isOpen()) return false;
		const int bufsize = 64 * 1024;
		auto buf = static_cast<uint8_t *>(av_malloc(bufsize));
		io = avio_alloc_context(buf, bufsize, 0, &fr, Read, nullptr, Seek);
		if (!io) { av_free(buf); return false; }
		fmt = avformat_alloc_context();
		fmt->pb = io;
		if (avformat_open_input(&fmt, nullptr, nullptr, nullptr) < 0) { fmt = nullptr; return false; }
		return avformat_find_stream_info(fmt, nullptr) >= 0;
	}
	~Source()
	{
		if (fmt) avformat_close_input(&fmt);
		if (io) { av_freep(&io->buffer); avio_context_free(&io); }
	}
};

static AVCodecContext *OpenDecoder(AVFormatContext *fmt, int stream)
{
	const AVCodec *codec = avcodec_find_decoder(fmt->streams[stream]->codecpar->codec_id);
	if (!codec) return nullptr;
	AVCodecContext *ctx = avcodec_alloc_context3(codec);
	if (!ctx) return nullptr;
	avcodec_parameters_to_context(ctx, fmt->streams[stream]->codecpar);
	ctx->thread_count = 2;
	if (avcodec_open2(ctx, codec, nullptr) < 0) { avcodec_free_context(&ctx); return nullptr; }
	return ctx;
}
}

class OgvPlayer : public MoviePlayer
{
	nxogv::Source src;
	AVCodecContext *vctx = nullptr;
	int vstream = -1;
	AVFrame *frame = nullptr;
	AVPacket *pkt = nullptr;
	SwsContext *sws = nullptr;
	AnimTextures animtex;
	int outW = 0, outH = 0;
	TArray<uint8_t> rgb;
	double vtimebase = 0;
	uint64_t nextFrameTime = 0;       // ns: when the frame waiting in rgb is due
	bool havePending = false, eof = false, failed = false;

	TArray<int16_t> pcm;              // the whole soundtrack, 16-bit stereo
	int sampleRate = 0;
	size_t pcmPos = 0;                // in samples (both channels)
	MovieAudioTrack AudioTrack;
	bool audioTried = false;

	static bool StreamCallbackC(SoundStream *, void *buff, int len, void *userdata)
	{
		auto self = static_cast<OgvPlayer *>(userdata);
		size_t want = size_t(len) / sizeof(int16_t);
		size_t left = self->pcm.Size() - self->pcmPos;
		size_t n = want < left ? want : left;
		if (n) memcpy(buff, self->pcm.Data() + self->pcmPos, n * sizeof(int16_t));
		if (n < want) memset(static_cast<int16_t *>(buff) + n, 0, (want - n) * sizeof(int16_t));
		self->pcmPos += n;
		return n > 0;
	}

	// The soundtrack, decoded once from a second reader of the same file.
	void DecodeAudio(const char *filename)
	{
		nxogv::Source a;
		if (!a.Open(filename)) return;
		int astream = av_find_best_stream(a.fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
		if (astream < 0) return;
		AVCodecContext *actx = nxogv::OpenDecoder(a.fmt, astream);
		if (!actx) return;
		sampleRate = actx->sample_rate;
		SwrContext *swr = nullptr;
		AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
		if (swr_alloc_set_opts2(&swr, &stereo, AV_SAMPLE_FMT_S16, sampleRate, &actx->ch_layout, actx->sample_fmt,
			actx->sample_rate, 0, nullptr) < 0 || swr_init(swr) < 0)
		{
			swr_free(&swr);
			avcodec_free_context(&actx);
			return;
		}
		AVPacket *p = av_packet_alloc();
		AVFrame *f = av_frame_alloc();
		auto drain = [&]() {
			while (avcodec_receive_frame(actx, f) >= 0)
			{
				int outmax = swr_get_out_samples(swr, f->nb_samples);
				unsigned at = pcm.Reserve(outmax * 2);
				uint8_t *out = reinterpret_cast<uint8_t *>(pcm.Data() + at);
				int got = swr_convert(swr, &out, outmax, (const uint8_t **)f->extended_data, f->nb_samples);
				pcm.Resize(at + (got > 0 ? got * 2 : 0));
				av_frame_unref(f);
			}
		};
		while (av_read_frame(a.fmt, p) >= 0)
		{
			if (p->stream_index == astream && avcodec_send_packet(actx, p) >= 0) drain();
			av_packet_unref(p);
		}
		avcodec_send_packet(actx, nullptr);
		drain();
		av_frame_free(&f);
		av_packet_free(&p);
		swr_free(&swr);
		avcodec_free_context(&actx);
	}

	// Next video frame into rgb; false at the end of the file.
	bool DecodeVideoFrame()
	{
		while (true)
		{
			int r = avcodec_receive_frame(vctx, frame);
			if (r >= 0)
			{
				int64_t pts = frame->best_effort_timestamp;
				if (pts == AV_NOPTS_VALUE) pts = 0;
				nextFrameTime = uint64_t(std::max(0.0, pts * vtimebase) * 1'000'000'000.0);
				uint8_t *dst[1] = { rgb.Data() };
				int dstride[1] = { outW * 3 };
				sws = sws_getCachedContext(sws, frame->width, frame->height, AVPixelFormat(frame->format), outW, outH,
					AV_PIX_FMT_RGB24, SWS_BILINEAR, nullptr, nullptr, nullptr);
				if (sws) sws_scale(sws, frame->data, frame->linesize, 0, frame->height, dst, dstride);
				av_frame_unref(frame);
				return sws != nullptr;
			}
			if (r != AVERROR(EAGAIN)) return false;   // AVERROR_EOF or an error
			if (eof) return false;
			if (av_read_frame(src.fmt, pkt) < 0)
			{
				eof = true;
				avcodec_send_packet(vctx, nullptr);   // flush the frames still inside the decoder
				continue;
			}
			if (pkt->stream_index == vstream) avcodec_send_packet(vctx, pkt);
			av_packet_unref(pkt);
		}
	}

public:
	OgvPlayer(const char *filename, int flags_, FString &error)
	{
		flags = flags_;
		if (!src.Open(filename)) { error.Format("%s: cannot open the video\n", filename); failed = true; return; }
		vstream = av_find_best_stream(src.fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
		if (vstream < 0 || !(vctx = nxogv::OpenDecoder(src.fmt, vstream)))
		{
			error.Format("%s: no video decoder\n", filename);
			failed = true;
			return;
		}
		vtimebase = av_q2d(src.fmt->streams[vstream]->time_base);
		// At most 1280x720 on the console: the CPU converts every pixel.
		outW = vctx->width; outH = vctx->height;
		if (outW > 1280 || outH > 720)
		{
			double s = std::min(1280.0 / outW, 720.0 / outH);
			outW = std::max(2, int(outW * s) & ~1);
			outH = std::max(2, int(outH * s) & ~1);
		}
		rgb.Resize(outW * outH * 3);
		frame = av_frame_alloc();
		pkt = av_packet_alloc();
		DecodeAudio(filename);
		Printf("Video %s: %dx%d -> %dx%d, %s audio\n", filename, vctx->width, vctx->height, outW, outH,
			pcm.Size() ? "with" : "no");
	}

	bool isvalid() { return !failed; }

	void Start() override
	{
		if (SoundStream *stream = AudioTrack.GetAudioStream())
		{
			stream->SetPaused(false);
			return;
		}
		animtex.SetSize(AnimTexture::RGB, outW, outH);
		havePending = DecodeVideoFrame();
		if (havePending) { animtex.SetFrame(nullptr, rgb.Data()); havePending = DecodeVideoFrame(); }
	}

	bool Frame(uint64_t clock) override
	{
		if (!audioTried && clock != 0)
		{
			audioTried = true;
			if (pcm.Size())
			{
				S_StopMusic(true);
				AudioTrack.Start(sampleRate, 2, MusicSamples16bit, &StreamCallbackC, this);
			}
		}
		clock = AudioTrack.GetClockTime(clock);
		bool shown = false;
		while (havePending && clock >= nextFrameTime)
		{
			if (!shown || clock < nextFrameTime + 100'000'000ull)   // more than 0.1 s late: skip the conversion
			{
				animtex.SetFrame(nullptr, rgb.Data());
				shown = true;
			}
			havePending = DecodeVideoFrame();
		}
		if (!havePending)
		{
			// The video ended; let the soundtrack finish.
			return AudioTrack.GetAudioStream() && pcmPos < pcm.Size();
		}
		return true;
	}

	void Stop() override
	{
		if (SoundStream *stream = AudioTrack.GetAudioStream())
			stream->SetPaused(true);
		if (!(flags & NOSOUNDCUTOFF)) soundEngine->StopAllChannels();
	}

	~OgvPlayer()
	{
		AudioTrack.Finish();
		if (sws) sws_freeContext(sws);
		if (frame) av_frame_free(&frame);
		if (pkt) av_packet_free(&pkt);
		if (vctx) avcodec_free_context(&vctx);
		animtex.Clean();
	}

	FTextureID GetTexture() override
	{
		return animtex.GetFrameID();
	}
};
