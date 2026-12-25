//
// Created by cpasjuste on 22/04/2020.
//

/* Altered for the PokeDaisy Switch 2 port (NX2PORT swkb): OK and cancel on the on-screen keyboard also send Return
 * and Escape (the program waits for them to close its field), and a hardware keyboard, once used, types instead.
 * oUnZe: the keyboard is updated every frame, also while it hides (the grey shade stayed after OK). */
#include "../../SDL_internal.h"

#if SDL_VIDEO_DRIVER_SWITCH

#include <switch.h>
#include "SDL_switchswkb.h"
#include "../../events/SDL_keyboard_c.h"

static SwkbdInline kbd;
static SwkbdAppearArg kbdAppearArg;
static bool kbdInited = SDL_FALSE;
static bool kbdShown = SDL_FALSE;
static bool hwText = SDL_FALSE;
extern SDL_bool SWITCH_HardwareKeyboardSeen;

SDL_bool
SWITCH_HardwareTextInput(void)
{
    return hwText && SDL_IsTextInputActive() ? SDL_TRUE : SDL_FALSE;
}

static void
SWITCH_TapKey(SDL_Scancode sc)
{
    SDL_SendKeyboardKey(SDL_PRESSED, sc);
    SDL_SendKeyboardKey(SDL_RELEASED, sc);
}

void
SWITCH_InitSwkb()
{
}

void
SWITCH_PollSwkb(void)
{
    if(kbdInited) {
        if(!kbdShown && SDL_IsTextInputActive() && !hwText) {
            SDL_StopTextInput();
        }
        /* The inline keyboard is an applet drawn over the program: it finishes hiding (and takes its grey shade
         * away) only while it is updated, so it is updated every frame, shown or not (ounze-rtcw console test:
         * after OK on a save's name the screen stayed grey until the volume buttons made the system redraw). */
        swkbdInlineUpdate(&kbd, NULL);
    }
}

void
SWITCH_QuitSwkb()
{
    if(kbdInited) {
        swkbdInlineClose(&kbd);
        kbdInited = false;
    }
}

SDL_bool
SWITCH_HasScreenKeyboardSupport(_THIS)
{
    return SDL_TRUE;
}

SDL_bool
SWITCH_IsScreenKeyboardShown(_THIS, SDL_Window *window)
{
    return kbdShown;
}

static void
SWITCH_EnterCb(const char *str, SwkbdDecidedEnterArg* arg)
{
    if(arg->stringLen > 0) {
        SDL_SendKeyboardText(str);
    }
    SWITCH_TapKey(SDL_SCANCODE_RETURN);

    kbdShown = false;
}

static void
SWITCH_CancelCb(void)
{
    SWITCH_TapKey(SDL_SCANCODE_ESCAPE);
    SDL_StopTextInput();
}

void
SWITCH_StartTextInput(_THIS)
{
    Result rc;

    hwText = SWITCH_HardwareKeyboardSeen ? true : false;
    if(hwText) {
        return;
    }

    if(!kbdInited) {
        rc = swkbdInlineCreate(&kbd);
        if (R_SUCCEEDED(rc)) {
            rc = swkbdInlineLaunchForLibraryApplet(&kbd, SwkbdInlineMode_AppletDisplay, 0);
            if(R_SUCCEEDED(rc)) {
                swkbdInlineSetDecidedEnterCallback(&kbd, SWITCH_EnterCb);
                swkbdInlineSetDecidedCancelCallback(&kbd, SWITCH_CancelCb);
                swkbdInlineMakeAppearArg(&kbdAppearArg, SwkbdType_Normal);
                swkbdInlineAppearArgSetOkButtonText(&kbdAppearArg, "Submit");
                kbdAppearArg.dicFlag = 1;
                kbdAppearArg.returnButtonFlag = 1;
                kbdInited = true;
            }
        }
    }

    if(kbdInited) {
        swkbdInlineSetInputText(&kbd, "");
        swkbdInlineSetCursorPos(&kbd, 0);
        swkbdInlineUpdate(&kbd, NULL);
        swkbdInlineAppear(&kbd, &kbdAppearArg);
        kbdShown = true;
    }
}

void
SWITCH_StopTextInput(_THIS)
{
    hwText = false;
    if(kbdInited) {
        swkbdInlineDisappear(&kbd);
    }

    kbdShown = false;
}

#endif
