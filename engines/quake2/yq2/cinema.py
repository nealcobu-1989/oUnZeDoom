# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# cinema.py - apply_yq2.py's changes to Yamagi Quake II Remaster's cinematics. Upstream decodes on the main thread,
# between two frames of the game, into one block of half a second of pictures that it moves in memory whenever it
# fills up (hundreds of MB for a 1080p video), and uploads the picture again in every frame drawn: on the console the
# videos stuttered about twice a second ("Dropped frame" in the log). Here a thread decodes ahead into a ring of
# pictures (nx_cinthread.h) and the renderers keep the last picture.
import os
import shutil


def apply(root, rep, here):
    H = 'src/client/cinema/avdecode.h'
    shutil.copyfile(os.path.join(here, 'nx_cinthread.h'), os.path.join(root, 'src/client/cinema/nx_cinthread.h'))
    rep(H, '\tdouble audio_timestamp;\n} cinavdecode_t;\n',
        '\tdouble audio_timestamp;\n\n\tstruct nxcin *nx; /* NXQ2 cin-struct: the decoding thread and its ring */\n} cinavdecode_t;\n\n'
        '#include "nx_cinthread.h"\n', 'NXQ2 cin-struct')
    rep(H, '\tif (!state)\n\t{\n\t\treturn;\n\t}\n\n\tif (state->video_res)\n',
        '\tif (!state)\n\t{\n\t\treturn;\n\t}\n\n\tnxcin_stop(state); /* NXQ2 cin-close: before anything it uses goes */\n\n'
        '\tif (state->video_res)\n', 'NXQ2 cin-close')
    # Frame threads, where the FFmpeg build has them (it falls back to one).
    rep(H, '\t\t\t/* Open decoder */\n\t\t\tret = avcodec_open2(codec_ctx, dec, NULL);\n',
        '\t\t\tif (codec_ctx->codec_type == AVMEDIA_TYPE_VIDEO) /* NXQ2 cin-threads */\n\t\t\t{\n'
        '\t\t\t\tcodec_ctx->thread_count = 3;\n\t\t\t\tcodec_ctx->thread_type = FF_THREAD_FRAME;\n\t\t\t}\n\n'
        '\t\t\t/* Open decoder */\n\t\t\tret = avcodec_open2(codec_ctx, dec, NULL);\n', 'NXQ2 cin-threads')
    rep(H, '\tstate->video_buffsize = state->video_frame_size * (state->fps / 2 + 1);\n\tstate->video_res = malloc(state->video_buffsize);\n',
        '\tstate->video_buffsize = 0; /* NXQ2 cin-nobuf: the ring holds the pictures */\n\tstate->video_res = NULL;\n', 'NXQ2 cin-nobuf')
    rep(H, '\treturn cinavdecode_init(state, max_width, max_height);\n',
        '\tstate = cinavdecode_init(state, max_width, max_height); /* NXQ2 cin-start */\n'
        '\tif (state && !nxcin_start(state))\n\t{\n\t\tcinavdecode_close(state);\n\t\treturn NULL;\n\t}\n\treturn state;\n', 'NXQ2 cin-start')
    # The main thread reads audio_res under the lock.
    rep(H, '\t\t\t\trequired_space = state->dec_frame->nb_samples * 2 * state->channels;\n',
        '\t\t\t\trequired_space = state->dec_frame->nb_samples * 2 * state->channels;\n'
        '\t\t\t\tnxcin_lock(state); /* NXQ2 cin-audio-lock */\n', 'NXQ2 cin-audio-lock')
    rep(H, '\t\t\t\t\tif (!new_buffer)\n\t\t\t\t\t{\n\t\t\t\t\t\t/* Memalloc error */\n\t\t\t\t\t\tstate->eof = 1;\n\t\t\t\t\t\tbreak;\n\t\t\t\t\t}\n\t\t\t\t\tstate->audio_res = new_buffer;\n',
        '\t\t\t\t\tif (!new_buffer)\n\t\t\t\t\t{\n\t\t\t\t\t\t/* Memalloc error */\n\t\t\t\t\t\tstate->eof = 1;\n\t\t\t\t\t\tnxcin_unlock(state); /* NXQ2 cin-audio-nomem */\n\t\t\t\t\t\tbreak;\n\t\t\t\t\t}\n\t\t\t\t\tstate->audio_res = new_buffer;\n',
        'NXQ2 cin-audio-nomem')
    rep(H, '\t\t\t\t\t(const uint8_t **)state->dec_frame->data, state->dec_frame->nb_samples);\n\t\t\t\tif (ret < 0)\n\t\t\t\t{\n\t\t\t\t\t/* Decode error */\n\t\t\t\t\tstate->eof = 1;\n\t\t\t\t\tbreak;\n\t\t\t\t}\n\n\t\t\t\t/* move current pos */\n\t\t\t\tstate->audio_pos += required_space;\n',
        '\t\t\t\t\t(const uint8_t **)state->dec_frame->data, state->dec_frame->nb_samples);\n\t\t\t\tif (ret < 0)\n\t\t\t\t{\n\t\t\t\t\t/* Decode error */\n\t\t\t\t\tstate->eof = 1;\n\t\t\t\t\tnxcin_unlock(state); /* NXQ2 cin-audio-unlock */\n\t\t\t\t\tbreak;\n\t\t\t\t}\n\n\t\t\t\t/* move current pos */\n\t\t\t\tstate->audio_pos += required_space;\n\t\t\t\tnxcin_unlock(state);\n',
        'NXQ2 cin-audio-unlock')
    p = os.path.join(root, H)
    s = open(p, encoding='utf-8', newline='').read()
    if 'NXQ2 cin-video' not in s:
        # from the end of the video's timestamp to the end of its branch
        a = s.index('\t\t\t\trequired_space = state->video_frame_size;\n')
        end = '\t\t\t\tstate->video_pos += required_space;\n'
        b = s.index(end, a) + len(end)
        s = s[:a] + '\t\t\t\tif (!nxcin_push(state)) /* NXQ2 cin-video */\n\t\t\t\t{\n\t\t\t\t\tstate->eof = 1;\n\t\t\t\t\tbreak;\n\t\t\t\t}\n' + s[b:]
        old = '\t\t\t\tuint8_t *out[1];\n\t\t\t\tint linesize[1], ret, required_space;\n\n'
        assert s.count(old) == 1
        s = s.replace(old, '')
        # one packet a call: the ring decides when to wait
        a = s.index('\t\t/* use 2.5 second of audio buffering')
        end = '\twhile (!next_frame_ready(state));\n'
        b = s.index(end, a) + len(end)
        s = s[:a] + '\t}\n\twhile (0); /* NXQ2 cin-onepacket */\n' + s[b:]
        a = s.index('static int\nnext_frame_ready('); b = s.index('}\n\n', s.index('\treturn 1;\n}\n', a)) + 3
        s = s[:a] + s[b:]
        # what the main thread calls
        a = s.index('static int\ncinavdecode_next_frame(')
        s = s[:a] + '#define NXCIN_THREAD\n#include "nx_cinthread.h"\n\n' \
            'static int\ncinavdecode_next_frame(cinavdecode_t *state, uint8_t *video, uint8_t *audio)\n{\n' \
            '\treturn nxcin_pull(state, video, audio);\n}\n'
        open(p, 'w', encoding='utf-8', newline='').write(s)
        print(f'ok   {H}: NXQ2 cin-video')

    # The picture goes to the renderer when it is a new one; NULL draws the last one again.
    C = 'src/client/cl_cin.c'
    rep(C, '\tDraw_StretchRaw(x, y, w, h, cin.width, cin.height, cin.pic, cin.color_bits);\n',
        '\tstatic const byte *shown; /* NXQ2 cin-once */\n\tstatic int shown_frame;\n\tbyte *pic = cin.pic;\n\n'
        '\tif (cin.video_type == video_av && cl.cinematicframe > 0 &&\n'
        '\t\tshown == pic && shown_frame == cl.cinematicframe)\n\t{\n\t\tcin.pic = NULL; /* for this call only */\n\t}\n'
        '\tshown = pic;\n\tshown_frame = cl.cinematicframe;\n'
        '\tDraw_StretchRaw(x, y, w, h, cin.width, cin.height, cin.pic, cin.color_bits);\n' # apply_rr.py draws the subtitles here
        '\tcin.pic = pic;\n', 'NXQ2 cin-once')
    V = 'src/client/refresh/vk/vk_draw.c'
    rep(V, '\tif (bits == 32)\n\t{\n\t\tif (rows == 0 || cols > INT_MAX / rows / sizeof(unsigned))\n\t\t{\n\t\t\treturn;\n\t\t}\n\n'
        '\t\traw_image32 = malloc(cols * rows * sizeof(unsigned));\n\t\tif (!raw_image32)\n\t\t{\n\t\t\treturn;\n\t\t}\n\n'
        '\t\tmemcpy(raw_image32, data, cols * rows * sizeof(unsigned));\n\t}\n',
        '\tif (!data) /* NXQ2 raw-again: the last picture */\n\t{\n'
        '\t\tif (vk_rawTexture.resource.image != VK_NULL_HANDLE)\n\t\t{\n'
        '\t\t\tQVk_DrawTexRect((float)x / vid.width, (float)y / vid.height,\n\t\t\t\t(float)w / vid.width, (float)h / vid.height,\n'
        '\t\t\t\t0.f, 0.f, 1.f, 1.0f, &vk_rawTexture);\n\t\t\tQVk_Draw2DCallsRender();\n\t\t}\n\t\treturn;\n\t}\n\n'
        '\tif (bits == 32)\n\t{\n\t\tif (rows == 0 || cols > INT_MAX / rows / sizeof(unsigned))\n\t\t{\n\t\t\treturn;\n\t\t}\n\n'
        '\t\traw_image32 = (unsigned *)data; /* only read below */\n\t}\n', 'NXQ2 raw-again')
    rep(V, '\tfree(raw_image32);\n\n\tQVk_DrawTexRect(', '\tif (raw_image32 != (const unsigned *)data) /* NXQ2 raw-free */\n\t{\n\t\tfree(raw_image32);\n\t}\n\n\tQVk_DrawTexRect(', 'NXQ2 raw-free')
    G = 'src/client/refresh/gl3/gl3_draw.c'
    rep(G, '\tunsigned* img = image32;\n\n\tif (bits == 32)\n',
        '\tunsigned* img = image32;\n\tstatic GLuint nxq2_raw; /* NXQ2 gl-raw: the last picture; no data draws it again */\n\n'
        '\tif (!data && !nxq2_raw)\n\t{\n\t\treturn;\n\t}\n\n\tif (!data)\n\t{\n\t\t/* nothing to convert */\n\t}\n\telse if (bits == 32)\n', 'NXQ2 gl-raw')
    rep(G, '\tGLuint glTex;\n\tglGenTextures(1, &glTex);\n\tGL3_SelectTMU(GL_TEXTURE0);\n\tglBindTexture(GL_TEXTURE_2D, glTex);\n\n\tglTexImage2D(GL_TEXTURE_2D, 0, gl3_tex_solid_format,\n\t             cols, rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);\n',
        '\tif (data && nxq2_raw) /* NXQ2 gl-raw-upload */\n\t{\n\t\tglDeleteTextures(1, &nxq2_raw);\n\t\tnxq2_raw = 0;\n\t}\n'
        '\tif (!nxq2_raw)\n\t{\n\t\tglGenTextures(1, &nxq2_raw);\n\t}\n\tGL3_SelectTMU(GL_TEXTURE0);\n\tglBindTexture(GL_TEXTURE_2D, nxq2_raw);\n\n'
        '\tif (data)\n\t{\n\t\tglTexImage2D(GL_TEXTURE_2D, 0, gl3_tex_solid_format,\n\t\t             cols, rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);\n\t}\n', 'NXQ2 gl-raw-upload')
    rep(G, '\tif (img != image32 && img != (unsigned *)data)\n\t{\n\t\tfree(img);\n', '\tif (data && img != image32 && img != (unsigned *)data) /* NXQ2 gl-raw-free */\n\t{\n\t\tfree(img);\n', 'NXQ2 gl-raw-free')
    rep(G, '\tglDeleteTextures(1, &glTex);\n\n\tGL3_Bind(0);\n', '\tGL3_Bind(0); /* NXQ2 gl-raw-keep */\n', 'NXQ2 gl-raw-keep')
    # Old videos are 4:3, and many (Zaero's, for one) are a wide picture with black bars of its own above and below: with
    # the bars at the sides of the screen it was a small frame in the middle. The picture grows by what its bars allow.
    C = 'src/client/cl_cin.c'
    rep(C, '''qboolean
SCR_DrawCinematic(void)
''', '''/*
 * NXQ2 cin-bars: rows above and below that have been black in every picture of
 * this video so far, up to the ones that have to go to fill the screen.
 */
static int
SCR_CinematicBars(int need)
{
	static const byte *last_pic;
	static int bars, last_frame, last_w, last_h, last_need;
	int row, i;

	if ((cl.cinematicframe < last_frame) || (cin.width != last_w) ||
		(cin.height != last_h) || (need != last_need) ||
		((cl.cinematicframe <= 0) && (cin.pic != last_pic)))
	{
		bars = need;
	}
	else if (cl.cinematicframe == last_frame)
	{
		return bars;
	}

	last_pic = cin.pic;
	last_frame = cl.cinematicframe;
	last_w = cin.width;
	last_h = cin.height;
	last_need = need;

	/* the edge itself may be a couple of rows blurry */
	for (row = 0; row < bars - cin.height / 80; row++)
	{
		int lit = 0;

		for (i = 0; i < cin.width * 2; i++)
		{
			const int at = (i < cin.width) ? row * cin.width + i :
				(cin.height - 1 - row) * cin.width + i - cin.width;
			const byte *c = (cin.color_bits == 32) ? cin.pic + at * 4 :
				(const byte *)cl.cinematicpalette + cin.pic[at] * 3;

			lit += (c[0] > 32) || (c[1] > 32) || (c[2] > 32);
		}

		if (lit > cin.width / 100)
		{
			bars = row;
			break;
		}
	}

	return bars;
}

qboolean
SCR_DrawCinematic(void)
''', 'NXQ2 cin-bars')
    rep(C, '''		w &= ~3;
		h = w * cin.height / cin.width;
''', '''		h = w * cin.height / cin.width;

		if (w < viddef.width) /* NXQ2 cin-fill */
		{
			const int need = (cin.height - cin.width * viddef.height / viddef.width) / 2;
			const int bars = (need > 0) ? SCR_CinematicBars(need) : 0;

			if (bars > 0)
			{
				h = viddef.height * cin.height / (cin.height - 2 * bars);
				w = Q_min(h * cin.width / cin.height, viddef.width);
			}
		}

		w &= ~3;
''', 'NXQ2 cin-fill')
