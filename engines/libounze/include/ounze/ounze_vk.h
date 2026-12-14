/* libounze - Vulkan on the console's window: OunceVK (Switch 2) or Mesa's NVK (Switch, Mesa SDK).
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 *
 * Two ways to link the driver (README.md, "Vulkan"):
 *  - Directly: the engine calls vk* functions, which the static driver defines (OunceVK defines Vulkan 1.0-1.4,
 *    VK_KHR_surface, VK_KHR_swapchain and VK_NN_vi_surface). Pass vkGetInstanceProcAddr to the functions below.
 *  - Through volk (or another loader that defines its own vk* names): make a copy of the driver where only
 *    ounce_vkGetInstanceProcAddr stays global (tools/ounze-vk-localize.sh) and start volk with
 *    volkInitializeCustom(ounze_vk_loader()). ounze_vk_loader() returns NULL when the driver was not localized.
 * Build with -DVK_USE_PLATFORM_VI_NN (or include this header first: it defines it).
 */
#pragma once
#ifndef VK_USE_PLATFORM_VI_NN
#define VK_USE_PLATFORM_VI_NN 1
#endif
#include <stdbool.h>
#include <stdint.h>
#include <vulkan/vulkan.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The instance extensions a surface on the console needs: VK_KHR_surface and VK_NN_vi_surface. */
const char *const *ounze_vk_instance_extensions(uint32_t *count);
/* ounce_vkGetInstanceProcAddr of a localized driver copy, or NULL. */
PFN_vkGetInstanceProcAddr ounze_vk_loader(void);
/* A VkSurfaceKHR on the default window. gipa: the instance-level loader in use (NULL: ounze_vk_loader()). */
VkResult ounze_vk_create_surface(VkInstance instance, PFN_vkGetInstanceProcAddr gipa, VkSurfaceKHR *surface);
/* The window's size in pixels: the swapchain extent to ask for. */
void ounze_vk_drawable_size(uint32_t *width, uint32_t *height);
/* Logs the device, driver and API version (verbose: also its extensions). gipa as above. */
void ounze_vk_log_device(VkInstance instance, VkPhysicalDevice gpu, PFN_vkGetInstanceProcAddr gipa);

#ifdef __cplusplus
}
#endif
