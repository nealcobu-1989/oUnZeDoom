/* libounze - Vulkan surface helper. See ounze_vk.h.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include "ounze/ounze.h"
#include "ounze/ounze_vk.h"

/* Defined only in a driver copy made by tools/ounze-vk-localize.sh. */
extern PFN_vkVoidFunction ounce_vkGetInstanceProcAddr(VkInstance instance, const char *name) __attribute__((weak));

const char *const *ounze_vk_instance_extensions(uint32_t *count)
{
	static const char *const ext[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_NN_VI_SURFACE_EXTENSION_NAME };
	if (count) *count = 2;
	return ext;
}

PFN_vkGetInstanceProcAddr ounze_vk_loader(void)
{
	return ounce_vkGetInstanceProcAddr ? (PFN_vkGetInstanceProcAddr)ounce_vkGetInstanceProcAddr : NULL;
}

VkResult ounze_vk_create_surface(VkInstance instance, PFN_vkGetInstanceProcAddr gipa, VkSurfaceKHR *surface)
{
	if (!gipa) gipa = ounze_vk_loader();
	if (!gipa) { ounze_log("Vulkan: no vkGetInstanceProcAddr given and the driver is not localized\n"); return VK_ERROR_INITIALIZATION_FAILED; }
	PFN_vkCreateViSurfaceNN create = (PFN_vkCreateViSurfaceNN)gipa(instance, "vkCreateViSurfaceNN");
	if (!create) { ounze_log("Vulkan: the driver has no vkCreateViSurfaceNN\n"); return VK_ERROR_EXTENSION_NOT_PRESENT; }
	VkViSurfaceCreateInfoNN info = { 0 };
	info.sType = VK_STRUCTURE_TYPE_VI_SURFACE_CREATE_INFO_NN;
	info.window = nwindowGetDefault();
	VkResult r = create(instance, &info, NULL, surface);
	ounze_log("Vulkan: surface on the default window: %d\n", (int)r);
	return r;
}

void ounze_vk_drawable_size(uint32_t *width, uint32_t *height)
{
	int w, h;
	ounze_window_size(&w, &h);
	if (width) *width = (uint32_t)w;
	if (height) *height = (uint32_t)h;
}

void ounze_vk_log_device(VkInstance instance, VkPhysicalDevice gpu, PFN_vkGetInstanceProcAddr gipa)
{
	if (!gipa) gipa = ounze_vk_loader();
	if (!gipa) return;
	PFN_vkGetPhysicalDeviceProperties props = (PFN_vkGetPhysicalDeviceProperties)gipa(instance, "vkGetPhysicalDeviceProperties");
	PFN_vkEnumerateDeviceExtensionProperties exts =
		(PFN_vkEnumerateDeviceExtensionProperties)gipa(instance, "vkEnumerateDeviceExtensionProperties");
	if (!props) return;
	VkPhysicalDeviceProperties p;
	props(gpu, &p);
	ounze_log("Vulkan: %s, API %u.%u.%u, driver 0x%x, vendor 0x%x device 0x%x\n", p.deviceName, VK_API_VERSION_MAJOR(p.apiVersion),
		VK_API_VERSION_MINOR(p.apiVersion), VK_API_VERSION_PATCH(p.apiVersion), p.driverVersion, p.vendorID, p.deviceID);
	if (!exts || ounze_log_level() < OUNZE_LOG_VERBOSE) return;
	uint32_t n = 0;
	exts(gpu, NULL, &n, NULL);
	VkExtensionProperties *list = (VkExtensionProperties *)calloc(n ? n : 1, sizeof *list);
	if (!list) return;
	exts(gpu, NULL, &n, list);
	for (uint32_t i = 0; i < n; i++) ounze_log("Vulkan:   %s %u\n", list[i].extensionName, list[i].specVersion);
	free(list);
}
