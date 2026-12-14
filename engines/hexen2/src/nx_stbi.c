/* nx_stbi.c -- the implementation of stb_image (the launcher's pictures), fetched by the build at a pinned commit of
 * github.com/nothings/stb (public domain or MIT).
 * SPDX-License-Identifier: GPL-2.0-or-later (this file only; the library keeps its own terms)
 */
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "stb_image.h"
