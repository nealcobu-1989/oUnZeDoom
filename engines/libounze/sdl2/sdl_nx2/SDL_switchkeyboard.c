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
/* Altered for the PokeDaisy Switch 2 port (NX2PORT kbd): a USB or Bluetooth keyboard types text into text fields
 * (US layout), and once one has been used the on-screen keyboard stays away. */
#include "../../SDL_internal.h"

#if SDL_VIDEO_DRIVER_SWITCH

#include <switch.h>

#include "SDL_events.h"
#include "SDL_log.h"
#include "SDL_switchvideo.h"
#include "SDL_switchkeyboard.h"
#include "../../events/SDL_keyboard_c.h"

static bool keys[SDL_NUM_SCANCODES] = {0};
SDL_bool SWITCH_HardwareKeyboardSeen = SDL_FALSE;

/* The character a key gives on a US keyboard, or 0. */
static char
SWITCH_KeyChar(SDL_Scancode sc, bool shift)
{
    static const char digits[] = "1234567890", shifted_digits[] = "!@#$%^&*()";
    static const struct { SDL_Scancode sc; char plain, shifted; } punct[] = {
        { SDL_SCANCODE_SPACE, ' ', ' ' },        { SDL_SCANCODE_MINUS, '-', '_' },
        { SDL_SCANCODE_EQUALS, '=', '+' },       { SDL_SCANCODE_LEFTBRACKET, '[', '{' },
        { SDL_SCANCODE_RIGHTBRACKET, ']', '}' }, { SDL_SCANCODE_BACKSLASH, '\\', '|' },
        { SDL_SCANCODE_SEMICOLON, ';', ':' },    { SDL_SCANCODE_APOSTROPHE, '\'', '"' },
        { SDL_SCANCODE_GRAVE, '`', '~' },        { SDL_SCANCODE_COMMA, ',', '<' },
        { SDL_SCANCODE_PERIOD, '.', '>' },       { SDL_SCANCODE_SLASH, '/', '?' },
    };
    size_t i;
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) {
        return (char) ((shift ? 'A' : 'a') + (sc - SDL_SCANCODE_A));
    }
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_0) {
        return (shift ? shifted_digits : digits)[sc - SDL_SCANCODE_1];
    }
    for (i = 0; i < SDL_arraysize(punct); i++) {
        if (punct[i].sc == sc) {
            return shift ? punct[i].shifted : punct[i].plain;
        }
    }
    return 0;
}

void
SWITCH_InitKeyboard(void) {
    hidInitializeKeyboard();
}

void
SWITCH_PollKeyboard(void) {
    HidKeyboardState state;
    SDL_Scancode scancode;

    if (SDL_GetFocusWindow() == NULL) {
        return;
    }

    if (hidGetKeyboardStates(&state, 1)) {
        for (scancode = SDL_SCANCODE_UNKNOWN; scancode < (SDL_Scancode) HidKeyboardKey_RightGui; scancode++) {
            bool pressed = hidKeyboardStateGetKey(&state, (int) scancode);
            if (pressed && !keys[scancode]) {
                SDL_SendKeyboardKey(pressed, scancode);
                keys[scancode] = true;
                SWITCH_HardwareKeyboardSeen = SDL_TRUE;
                if (SDL_IsTextInputActive()) {
                    const bool shift = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
                    const char text[2] = { SWITCH_KeyChar(scancode, shift), 0 };
                    if (text[0]) {
                        SDL_SendKeyboardText(text);
                    }
                }
            } else if (!pressed && keys[scancode]) {
                SDL_SendKeyboardKey(pressed, scancode);
                keys[scancode] = false;
            }
        }
    }
}

void
SWITCH_QuitKeyboard(void) {
}

#endif /* SDL_VIDEO_DRIVER_SWITCH */

/* vi: set ts=4 sw=4 expandtab: */
