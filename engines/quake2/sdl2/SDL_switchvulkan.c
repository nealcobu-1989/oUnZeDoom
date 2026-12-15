/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2023 Sam Lantinga <slouken@libsdl.org>
  Switch 2 / Switch Vulkan support: Copyright (C) 2026 oUnZe contributors. Altered source (not the original SDL).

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

/* SDL_Vulkan_* for the Switch video driver: a VK_NN_vi_surface on the default NWindow.
 * There is no Vulkan loader on the console: the driver (OunceVK on Switch 2, Mesa's NVK on Switch) is linked into the
 * program. Its entry point is found through weak references, so a program without Vulkan still links:
 *   - ounce_vkGetInstanceProcAddr: a copy of the driver where only that symbol is global (libounze's
 *     tools/ounze-vk-localize.sh), for programs that also link volk;
 *   - vkGetInstanceProcAddr: the driver linked as it comes.
 * A weak reference does not pull the driver out of its archive: link with -Wl,-u,vkGetInstanceProcAddr (or
 * -Wl,-u,ounce_vkGetInstanceProcAddr) when the program itself calls no vk* function directly. */
#include "../../SDL_internal.h"

#if SDL_VIDEO_VULKAN && SDL_VIDEO_DRIVER_SWITCH

#include "../SDL_vulkan_internal.h"
#include "SDL_switchvulkan.h"
#include <switch.h>

extern PFN_vkVoidFunction ounce_vkGetInstanceProcAddr(VkInstance instance, const char *name) __attribute__((weak));
extern PFN_vkVoidFunction vkGetInstanceProcAddr(VkInstance instance, const char *name) __attribute__((weak));

int SWITCH_Vulkan_LoadLibrary(_THIS, const char *path)
{
    (void)path;   /* nothing to load: the driver is in the program */
    if (ounce_vkGetInstanceProcAddr) {
        _this->vulkan_config.vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)ounce_vkGetInstanceProcAddr;
        SDL_strlcpy(_this->vulkan_config.loader_path, "ounce_vkGetInstanceProcAddr", sizeof(_this->vulkan_config.loader_path));
    } else if (vkGetInstanceProcAddr) {
        _this->vulkan_config.vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)vkGetInstanceProcAddr;
        SDL_strlcpy(_this->vulkan_config.loader_path, "vkGetInstanceProcAddr", sizeof(_this->vulkan_config.loader_path));
    } else {
        return SDL_SetError("No Vulkan driver is linked into this program (link it with -Wl,-u,vkGetInstanceProcAddr)");
    }
    _this->vulkan_config.vkEnumerateInstanceExtensionProperties = (PFN_vkEnumerateInstanceExtensionProperties)
        _this->vulkan_config.vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceExtensionProperties");
    return 0;
}

void SWITCH_Vulkan_UnloadLibrary(_THIS)
{
    _this->vulkan_config.vkGetInstanceProcAddr = NULL;
    _this->vulkan_config.vkEnumerateInstanceExtensionProperties = NULL;
}

SDL_bool SWITCH_Vulkan_GetInstanceExtensions(_THIS, SDL_Window *window, unsigned *count, const char **names)
{
    static const char *const extensions[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_NN_VI_SURFACE_EXTENSION_NAME };
    (void)window;
    if (!_this->vulkan_config.vkGetInstanceProcAddr) {
        SDL_SetError("Vulkan is not loaded");
        return SDL_FALSE;
    }
    return SDL_Vulkan_GetInstanceExtensions_Helper(count, names, SDL_arraysize(extensions), extensions);
}

SDL_bool SWITCH_Vulkan_CreateSurface(_THIS, SDL_Window *window, VkInstance instance, VkSurfaceKHR *surface)
{
    PFN_vkCreateViSurfaceNN create;
    VkViSurfaceCreateInfoNN info;
    VkResult result;
    (void)window;
    if (!_this->vulkan_config.vkGetInstanceProcAddr) {
        SDL_SetError("Vulkan is not loaded");
        return SDL_FALSE;
    }
    create = (PFN_vkCreateViSurfaceNN)_this->vulkan_config.vkGetInstanceProcAddr(instance, "vkCreateViSurfaceNN");
    if (!create) {
        SDL_SetError(VK_NN_VI_SURFACE_EXTENSION_NAME " extension is not enabled in the Vulkan instance");
        return SDL_FALSE;
    }
    SDL_zero(info);
    info.sType = VK_STRUCTURE_TYPE_VI_SURFACE_CREATE_INFO_NN;
    info.window = nwindowGetDefault();
    result = create(instance, &info, NULL, surface);
    if (result != VK_SUCCESS) {
        SDL_SetError("vkCreateViSurfaceNN failed: %s", SDL_Vulkan_GetResultString(result));
        return SDL_FALSE;
    }
    return SDL_TRUE;
}

void SWITCH_Vulkan_GetDrawableSize(_THIS, SDL_Window *window, int *w, int *h)
{
    u32 ww = 0, hh = 0;
    (void)window;
    nwindowGetDimensions(nwindowGetDefault(), &ww, &hh);
    if (w) *w = (int)ww;
    if (h) *h = (int)hh;
}

#endif /* SDL_VIDEO_VULKAN && SDL_VIDEO_DRIVER_SWITCH */
