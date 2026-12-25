# ounze.mk - include in a devkitPro-style Makefile after setting OUNZE_PREFIX (an install prefix of libounze):
#   OUNZE_PREFIX := <repository>/work/libounze/out/switch2
#   include $(OUNZE_PREFIX)/share/ounze/ounze.mk
#   LIBS := $(OUNZE_LIBS) ... -lnx       (libounze before libnx/libounce)
# Copyright (c) 2026 oUnZe contributors. SPDX-License-Identifier: Zlib
OUNZE_INCLUDE := -I$(OUNZE_PREFIX)/include
OUNZE_LDFLAGS := -Wl,--wrap=threadCreate,--wrap=threadClose,--wrap=threadExit,--wrap=pthread_create \
                 -Wl,--wrap=__nx_gpu_exit,--wrap=__nx_win_exit,--wrap=fsdevUnmountAll
OUNZE_LIBS    := -L$(OUNZE_PREFIX)/lib -lounze -lstdc++
OUNZE_VK_LIBS := -L$(OUNZE_PREFIX)/lib -lounze_vk
OUNZE_SDL_LIBS := -L$(OUNZE_PREFIX)/lib -lounze_sdl
# Switch 1 only, GPL-3.0 add-on: link only from GPL-3 programs (README.md).
OUNZE_S1GPL_LIBS := -L$(OUNZE_PREFIX)/lib -lounze_s1gpl
