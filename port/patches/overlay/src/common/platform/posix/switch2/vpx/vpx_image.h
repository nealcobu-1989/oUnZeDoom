// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal vpx_image.h so the code builds without libvpx on Switch 2 (VPX movies are not used).
#pragma once
#include <stdint.h>
typedef enum vpx_img_fmt { VPX_IMG_FMT_NONE = 0, VPX_IMG_FMT_I420 = 0x102, VPX_IMG_FMT_I422 = 0x105, VPX_IMG_FMT_I444 = 0x106, VPX_IMG_FMT_I440 = 0x107 } vpx_img_fmt_t;
#define VPX_PLANE_Y 0
#define VPX_PLANE_U 1
#define VPX_PLANE_V 2
#define VPX_PLANE_ALPHA 3
typedef struct vpx_image { vpx_img_fmt_t fmt; unsigned int w, h, d_w, d_h; unsigned char *planes[4]; int stride[4]; } vpx_image_t;
