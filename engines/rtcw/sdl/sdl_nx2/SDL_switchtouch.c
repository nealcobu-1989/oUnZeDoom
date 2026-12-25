/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2017 Sam Lantinga <slouken@libsdl.org>

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/
/* Altered for the PokeDaisy Switch 2 port (NX2PORT touch, NX2PORT touch-range): 1080p touch coordinates, and a
 * moving finger reported under its own id. */
#include "../../SDL_internal.h"

#if SDL_VIDEO_DRIVER_SWITCH

#include <switch.h>

#include "SDL_events.h"
#include "SDL_hints.h"
#include "../../events/SDL_touch_c.h"
#include "../../video/SDL_sysvideo.h"

static HidTouchScreenState touchState;
static HidTouchScreenState touchStateOld;
/* Switch 1 reports touches in 1280x720. On Switch 2 the output range is asked for 1920x1080 (the panel); if that
 * call fails, the range grows to 1920x1080 as soon as a touch lands outside 1280x720. */
static float rel_w = 1280.0f, rel_h = 720.0f;
static SDL_bool range_known = SDL_FALSE;

void SWITCH_InitTouch(void)
{
#if defined(__SWITCH2__)
    if (R_SUCCEEDED(hidSetTouchScreenOutputRanges(1920, 1080))) {
        rel_w = 1920.0f, rel_h = 1080.0f;
        range_known = SDL_TRUE;
    }
#endif
    hidInitializeTouchScreen();
    SDL_AddTouch((SDL_TouchID) 0, SDL_TOUCH_DEVICE_DIRECT, "Switch");
    SDL_SetHintWithPriority(SDL_HINT_TOUCH_MOUSE_EVENTS, "0", SDL_HINT_DEFAULT);
    SDL_memset(&touchState, 0, sizeof(HidTouchScreenState));
    SDL_memset(&touchStateOld, 0, sizeof(HidTouchScreenState));
}

void SWITCH_QuitTouch(void)
{
}

void SWITCH_PollTouch(void)
{
    SDL_Window *window = SDL_GetFocusWindow();
    SDL_TouchID id = 1;
    SDL_bool found;
    s32 i, j;

    if (!window) {
        return;
    }

    if (SDL_AddTouch(id, SDL_TOUCH_DEVICE_DIRECT, "") < 0) {
        SDL_Log("error: can't add touch %s, %d", __FILE__, __LINE__);
    }

    SDL_memcpy(&touchStateOld, &touchState, sizeof(touchState));

    if (hidGetTouchScreenStates(&touchState, 1)) {
        for (i = 0; !range_known && i < touchState.count; i++) {
            if (touchState.touches[i].x >= 1280 || touchState.touches[i].y >= 720) {
                rel_w = 1920.0f, rel_h = 1080.0f;
                range_known = SDL_TRUE;
            }
        }
        /* Finger down */
        if (touchStateOld.count < touchState.count) {
            for (i = 0; i < touchState.count; i++) {
                found = SDL_FALSE;

                for (j = 0; j < touchStateOld.count; j++) {
                    if (touchStateOld.touches[j].finger_id == touchState.touches[i].finger_id) {
                        found = SDL_TRUE;
                        break;
                    }
                }

                if (!found) {
                    SDL_SendTouch(id,
                                  touchState.touches[i].finger_id,
                                  window, SDL_TRUE,
                                  (float)touchState.touches[i].x / rel_w,
                                  (float)touchState.touches[i].y / rel_h, 1);
                }
            }
        }

        /* Scan for moves or up */
        for (i = 0; i < touchStateOld.count; i++) {
            found = SDL_FALSE;

            for (j = 0; j < touchState.count; j++) {
                if (touchState.touches[j].finger_id == touchStateOld.touches[i].finger_id) {
                    found = SDL_TRUE;
                    /* Finger moved */
                    if (touchState.touches[j].x != touchStateOld.touches[i].x || touchState.touches[j].y != touchStateOld.touches[i].y) {
                        SDL_SendTouchMotion(id,
                                            (SDL_FingerID)touchState.touches[j].finger_id, window,
                                            (float)touchState.touches[j].x / rel_w,
                                            (float)touchState.touches[j].y / rel_h, 1);
                    }
                    break;
                }
            }

            if (!found) {
                /* Finger Up */
                SDL_SendTouch(id,
                              (SDL_FingerID)touchStateOld.touches[i].finger_id,
                              window,
                              SDL_FALSE,
                              (float) touchStateOld.touches[i].x / rel_w,
                              (float) touchStateOld.touches[i].y / rel_h, 1);
            }
        }
    }
}

#endif /* SDL_VIDEO_DRIVER_SWITCH */

/* vi: set ts=4 sw=4 expandtab: */
