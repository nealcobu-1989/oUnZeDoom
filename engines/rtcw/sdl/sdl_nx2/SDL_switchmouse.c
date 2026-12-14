/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2018 Sam Lantinga <slouken@libsdl.org>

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
/* Altered for the PokeDaisy Switch 2 port (NX2PORT nmouse): Joy-Con 2 mouse mode through libounce's PadPointer. */
#include "../../SDL_internal.h"

#if SDL_VIDEO_DRIVER_SWITCH

#include <switch.h>

#include "SDL_timer.h"
#include "SDL_events.h"
#include "SDL_log.h"
#include "SDL_mouse.h"
#include "SDL_switchvideo.h"
#include "SDL_switchmouse_c.h"
#include "../../events/SDL_mouse_c.h"

static uint64_t prev_buttons = 0;
static uint64_t last_timestamp = 0;
const uint64_t mouse_read_interval = 15; // in ms

static int
SWITCH_SetRelativeMouseMode(SDL_bool enabled)
{
    return 0;
}

#if defined(__SWITCH2__)
/* NX2PORT nmouse: a Joy-Con 2 slid on a table is a mouse. libounce's PadPointer follows the Joy-Con that last moved
 * and says when one is in use as a mouse ("engaged"); only then do its position and clicks become SDL mouse events.
 * Its shoulder buttons click, so while it is engaged the joystick driver holds them back from the game
 * (SWITCH_PointerButtonMask). */
static PadState pointer_pad;
static PadPointer pointer;
static SDL_bool pointer_ok = SDL_FALSE;
static int pointer_x = -1, pointer_y = -1;
static u32 pointer_buttons = 0;
u64 SWITCH_PointerButtonMask = 0;
#define POINTER_W 1920
#define POINTER_H 1080
#endif

void
SWITCH_InitMouse(void)
{
    SDL_Mouse *mouse = SDL_GetMouse();
    mouse->SetRelativeMouseMode = SWITCH_SetRelativeMouseMode;
    hidInitializeMouse();
#if defined(__SWITCH2__)
    padInitializeAny(&pointer_pad);
    pointer_ok = R_SUCCEEDED(padPointerInitialize(&pointer, POINTER_W, POINTER_H)) ? SDL_TRUE : SDL_FALSE;
#endif
}

#if defined(__SWITCH2__)
static void
SWITCH_PollPointer(SDL_Window *window)
{
    static const struct { u32 hid; Uint8 sdl; } map[] = {
        { HidMouseButton_Left, SDL_BUTTON_LEFT }, { HidMouseButton_Right, SDL_BUTTON_RIGHT },
        { HidMouseButton_Middle, SDL_BUTTON_MIDDLE },
    };
    u32 held, changed;
    int i;

    padUpdate(&pointer_pad);
    padPointerUpdate(&pointer, &pointer_pad);
    const SDL_bool engaged = pointer.active && pointer.engaged ? SDL_TRUE : SDL_FALSE;

    if (engaged) {
        const int x = pointer.x * window->w / POINTER_W, y = pointer.y * window->h / POINTER_H;
        if (x != pointer_x || y != pointer_y) {
            SDL_SendMouseMotion(window, 0, 0, x, y);
            pointer_x = x, pointer_y = y;
        }
        if (pointer.wheel_delta_y) {
            SDL_SendMouseWheel(window, 0, 0.0f, (float) pointer.wheel_delta_y, SDL_MOUSEWHEEL_NORMAL);
        }
        SWITCH_PointerButtonMask = pointer.side == PadPointerSide_Left ? (HidNpadButton_L | HidNpadButton_ZL)
                                 : pointer.side == PadPointerSide_Right ? (HidNpadButton_R | HidNpadButton_ZR) : 0;
    } else {
        SWITCH_PointerButtonMask = 0;
    }

    /* Presses count only while engaged; a release always goes out, so no button stays down. */
    held = engaged ? padPointerGetButtons(&pointer) : 0;
    changed = held ^ pointer_buttons;
    for (i = 0; i < (int) SDL_arraysize(map); i++) {
        if (changed & map[i].hid) {
            SDL_SendMouseButton(window, 0, (held & map[i].hid) ? SDL_PRESSED : SDL_RELEASED, map[i].sdl);
        }
    }
    pointer_buttons = held;
}
#endif

void
SWITCH_PollMouse(void)
{
    SDL_Window *window = SDL_GetFocusWindow();
    HidMouseState mouse_state;
    size_t state_count;
    uint64_t changed_buttons;
    uint64_t timestamp;
    int dx, dy;

    // We skip polling mouse if no window is created
    if (window == NULL)
        return;

#if defined(__SWITCH2__)
    if (pointer_ok)
        SWITCH_PollPointer(window);
#endif

    state_count = hidGetMouseStates(&mouse_state, 1);
    changed_buttons = mouse_state.buttons ^ prev_buttons;

    if (changed_buttons & HidMouseButton_Left) {
        if (prev_buttons & HidMouseButton_Left)
            SDL_SendMouseButton(window, 0, SDL_RELEASED, SDL_BUTTON_LEFT);
        else
            SDL_SendMouseButton(window, 0, SDL_PRESSED, SDL_BUTTON_LEFT);
    }
    if (changed_buttons & HidMouseButton_Right) {
        if (prev_buttons & HidMouseButton_Right)
            SDL_SendMouseButton(window, 0, SDL_RELEASED, SDL_BUTTON_RIGHT);
        else
            SDL_SendMouseButton(window, 0, SDL_PRESSED, SDL_BUTTON_RIGHT);
    }
    if (changed_buttons & HidMouseButton_Middle) {
        if (prev_buttons & HidMouseButton_Middle)
            SDL_SendMouseButton(window, 0, SDL_RELEASED, SDL_BUTTON_MIDDLE);
        else
            SDL_SendMouseButton(window, 0, SDL_PRESSED, SDL_BUTTON_MIDDLE);
    }

    prev_buttons = mouse_state.buttons;

    timestamp = SDL_GetTicks();

    if (SDL_TICKS_PASSED(timestamp, last_timestamp + mouse_read_interval)) {
        // if hidMouseRead is called once per frame, a factor two on the velocities
        // results in approximately the same mouse motion as reported by mouse_pos.x and mouse_pos.y
        // but without the clamping to 1280 x 720
        if(state_count > 0) {
            dx = mouse_state.delta_x * 2;
            dy = mouse_state.delta_y * 2;
            if (dx || dy) {
                SDL_SendMouseMotion(window, 0, 1, dx, dy);
            }
        }
        last_timestamp = timestamp;
    }
}

void
SWITCH_QuitMouse(void)
{
#if defined(__SWITCH2__)
    if (pointer_ok)
        padPointerExit(&pointer);
    pointer_ok = SDL_FALSE;
#endif
}

#endif /* SDL_VIDEO_DRIVER_SWITCH */

/* vi: set ts=4 sw=4 expandtab: */