/* libounze "hello Vulkan": the launcher's framebuffer for a moment (as an engine's launcher would), then Vulkan on the
 * same window through OunceVK, a few seconds of cleared frames, an orderly teardown and libounze's exit path, with
 * every step in sdmc:/switch/ounze-test/logs/exit-trace.txt. It checks the crash after quitting a Vulkan program on
 * its own, without UZDoom. Built twice: hellovk.nro (Vulkan called directly) and hellovk-sdl.nro (HELLOVK_SDL: the
 * window and surface through our SDL2's SDL_Vulkan_*).
 * Test switches (files in sdmc:/switch/ounze-test/): hellovk-no-ui.txt skips the framebuffer, hellovk-leak.txt
 * leaves the Vulkan objects to the driver's exit hook, plus libounze's exit-*.txt and no-relaunch.txt.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ounze/ounze_vk.h"
#include "ounze/ounze.h"
#include "ounze/ounze_ui.h"
#ifdef HELLOVK_SDL
#include <SDL.h>
#include <SDL_vulkan.h>
#include "ounze/ounze_sdl.h"
#define NAME "hellovk-sdl"
#else
#define NAME "hellovk"
#endif

#define FRAMES 240
#define CHECK(call) do { VkResult r_ = (call); if (r_ != VK_SUCCESS) { ounze_log("Vulkan: %s failed: %d\n", #call, (int)r_); goto fail; } } while (0)

static void splash(void)
{
	if (ounze_test_switch("hellovk-no-ui.txt") || !ounze_ui_init(NULL)) return;
	for (int i = 0; i < 45 && ounze_applet_loop(); i++)
	{
		ounze_ui_begin();
		ounze_ui_clear(ounze_rgba(12, 12, 16, 255));
		ounze_ui_text(OUNZE_FONT_TITLE, 72, 100, 100, "hello Vulkan (" NAME ")", ounze_rgba(240, 240, 245, 255));
		ounze_ui_text(OUNZE_FONT_BODY, 36, 100, 220, "Framebuffer first, as a launcher does; Vulkan starts next.", ounze_rgba(170, 170, 180, 255));
		ounze_ui_end();
	}
	ounze_ui_shutdown();
	ounze_trace("hellovk: framebuffer closed");
}

int main(int argc, char **argv)
{
	ounze_config cfg = { 0 };
	cfg.engine = "ounze-test";
	cfg.title = "hello Vulkan";
	cfg.log_name = NAME;
	static const char *const switches[] = { "hellovk-no-ui.txt", "hellovk-leak.txt", NULL };
	cfg.test_switches = switches;
	ounze_init(&cfg);
	ounze_set_args(argc, argv);
	ounze_input_init();
	splash();
	ounze_window_prepare();
	ounze_video_mode(2, 0);

	VkInstance inst = VK_NULL_HANDLE;
	VkSurfaceKHR surf = VK_NULL_HANDLE;
	VkDevice dev = VK_NULL_HANDLE;
	VkSwapchainKHR chain = VK_NULL_HANDLE;
	VkCommandPool pool = VK_NULL_HANDLE;
	VkCommandBuffer cmd[2] = { 0 };
	VkSemaphore acquired[2] = { 0 }, rendered[2] = { 0 };
	VkFence fence[2] = { 0 };
	VkImage images[8];
	uint32_t nimages = 0, qfam = 0;
	VkQueue queue;
	int frames_done = 0;
	PFN_vkGetInstanceProcAddr gipa = vkGetInstanceProcAddr;

#ifdef HELLOVK_SDL
	if (!ounze_sdl_init(SDL_INIT_VIDEO)) goto done;
	SDL_Window *win = ounze_sdl_window("hello Vulkan", SDL_WINDOW_VULKAN);
	if (!win) goto done;
	unsigned next = 0;
	const char *ext[8];
	SDL_Vulkan_GetInstanceExtensions(win, &next, NULL);
	if (next > 8 || !SDL_Vulkan_GetInstanceExtensions(win, &next, ext)) { ounze_log("SDL: %s\n", SDL_GetError()); goto done; }
	gipa = (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
	ounze_log("SDL: %u instance extensions, vkGetInstanceProcAddr %p\n", next, (void *)gipa);
#else
	uint32_t next = 0;
	const char *const *ext = ounze_vk_instance_extensions(&next);
#endif
	VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO };
	app.pApplicationName = NAME;
	app.apiVersion = VK_API_VERSION_1_1;
	VkInstanceCreateInfo ici = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
	ici.pApplicationInfo = &app;
	ici.enabledExtensionCount = next;
	ici.ppEnabledExtensionNames = (const char *const *)ext;
	ounze_trace_heap("hellovk: vkCreateInstance...");
	CHECK(vkCreateInstance(&ici, NULL, &inst));
#ifdef HELLOVK_SDL
	if (!SDL_Vulkan_CreateSurface(win, inst, &surf)) { ounze_log("SDL: %s\n", SDL_GetError()); goto fail; }
#else
	CHECK(ounze_vk_create_surface(inst, gipa, &surf));
#endif
	uint32_t ngpu = 1;
	VkPhysicalDevice gpu;
	VkResult er = vkEnumeratePhysicalDevices(inst, &ngpu, &gpu);
	if ((er != VK_SUCCESS && er != VK_INCOMPLETE) || ngpu == 0) { ounze_log("Vulkan: no GPU (%d)\n", (int)er); goto fail; }
	ounze_vk_log_device(inst, gpu, gipa);
	uint32_t nq = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(gpu, &nq, NULL);
	VkQueueFamilyProperties qp[8];
	if (nq > 8) nq = 8;
	vkGetPhysicalDeviceQueueFamilyProperties(gpu, &nq, qp);
	for (qfam = 0; qfam < nq && !(qp[qfam].queueFlags & VK_QUEUE_GRAPHICS_BIT); qfam++) {}
	VkBool32 present = VK_FALSE;
	vkGetPhysicalDeviceSurfaceSupportKHR(gpu, qfam, surf, &present);
	ounze_log("Vulkan: queue family %u, present %d\n", qfam, present);
	float prio = 1.f;
	VkDeviceQueueCreateInfo qci = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
	qci.queueFamilyIndex = qfam;
	qci.queueCount = 1;
	qci.pQueuePriorities = &prio;
	const char *dext[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
	VkDeviceCreateInfo dci = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
	dci.queueCreateInfoCount = 1;
	dci.pQueueCreateInfos = &qci;
	dci.enabledExtensionCount = 1;
	dci.ppEnabledExtensionNames = dext;
	CHECK(vkCreateDevice(gpu, &dci, NULL, &dev));
	vkGetDeviceQueue(dev, qfam, 0, &queue);

	VkSurfaceCapabilitiesKHR caps;
	CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surf, &caps));
	uint32_t nfmt = 0;
	vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surf, &nfmt, NULL);
	VkSurfaceFormatKHR fmts[16];
	if (nfmt > 16) nfmt = 16;
	vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surf, &nfmt, fmts);
	VkExtent2D extent = caps.currentExtent;
	if (extent.width == 0xFFFFFFFFu) ounze_vk_drawable_size(&extent.width, &extent.height);
	ounze_log("Vulkan: surface %ux%u, %u formats (first %d), images %u..%u\n", extent.width, extent.height, nfmt,
		nfmt ? (int)fmts[0].format : -1, caps.minImageCount, caps.maxImageCount);
	VkSwapchainCreateInfoKHR sci = { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
	sci.surface = surf;
	sci.minImageCount = caps.minImageCount < 2 ? 2 : caps.minImageCount;
	sci.imageFormat = nfmt ? fmts[0].format : VK_FORMAT_B8G8R8A8_UNORM;
	sci.imageColorSpace = nfmt ? fmts[0].colorSpace : VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
	sci.imageExtent = extent;
	sci.imageArrayLayers = 1;
	sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
	sci.preTransform = caps.currentTransform;
	sci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	sci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
	sci.clipped = VK_TRUE;
	CHECK(vkCreateSwapchainKHR(dev, &sci, NULL, &chain));
	nimages = 8;
	VkResult ir = vkGetSwapchainImagesKHR(dev, chain, &nimages, images);
	if (ir != VK_SUCCESS && ir != VK_INCOMPLETE) { ounze_log("Vulkan: swapchain images: %d\n", (int)ir); goto fail; }
	ounze_log("Vulkan: swapchain with %u images, format %d\n", nimages, (int)sci.imageFormat);
	VkCommandPoolCreateInfo pci = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
	pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	pci.queueFamilyIndex = qfam;
	CHECK(vkCreateCommandPool(dev, &pci, NULL, &pool));
	VkCommandBufferAllocateInfo cai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
	cai.commandPool = pool;
	cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	cai.commandBufferCount = 2;
	CHECK(vkAllocateCommandBuffers(dev, &cai, cmd));
	for (int i = 0; i < 2; i++)
	{
		VkSemaphoreCreateInfo s = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
		VkFenceCreateInfo f = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
		f.flags = VK_FENCE_CREATE_SIGNALED_BIT;
		CHECK(vkCreateSemaphore(dev, &s, NULL, &acquired[i]));
		CHECK(vkCreateSemaphore(dev, &s, NULL, &rendered[i]));
		CHECK(vkCreateFence(dev, &f, NULL, &fence[i]));
	}
	ounze_trace_heap("hellovk: Vulkan ready");

	for (int f = 0; f < FRAMES && ounze_applet_loop(); f++)
	{
		if (ounze_pad_menu() & (OUNZE_B_PLUS | OUNZE_B_B)) break;
		int s = f & 1;
		CHECK(vkWaitForFences(dev, 1, &fence[s], VK_TRUE, 5000000000ull));
		vkResetFences(dev, 1, &fence[s]);
		uint32_t idx = 0;
		CHECK(vkAcquireNextImageKHR(dev, chain, 5000000000ull, acquired[s], VK_NULL_HANDLE, &idx));
		VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
		bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		vkResetCommandBuffer(cmd[s], 0);
		vkBeginCommandBuffer(cmd[s], &bi);
		VkImageSubresourceRange range = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
		VkImageMemoryBarrier b = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
		b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		b.image = images[idx];
		b.subresourceRange = range;
		b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		vkCmdPipelineBarrier(cmd[s], VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
		float t = (float)f / FRAMES;
		VkClearColorValue c = { { 0.1f + 0.6f * t, 0.2f + 0.3f * (1.f - t), 0.5f, 1.f } };
		vkCmdClearColorImage(cmd[s], images[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &c, 1, &range);
		b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		b.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
		b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		b.dstAccessMask = 0;
		vkCmdPipelineBarrier(cmd[s], VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL, 1, &b);
		vkEndCommandBuffer(cmd[s]);
		VkPipelineStageFlags wait = VK_PIPELINE_STAGE_TRANSFER_BIT;
		VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO };
		si.waitSemaphoreCount = 1;
		si.pWaitSemaphores = &acquired[s];
		si.pWaitDstStageMask = &wait;
		si.commandBufferCount = 1;
		si.pCommandBuffers = &cmd[s];
		si.signalSemaphoreCount = 1;
		si.pSignalSemaphores = &rendered[s];
		CHECK(vkQueueSubmit(queue, 1, &si, fence[s]));
		VkPresentInfoKHR pi = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
		pi.waitSemaphoreCount = 1;
		pi.pWaitSemaphores = &rendered[s];
		pi.swapchainCount = 1;
		pi.pSwapchains = &chain;
		pi.pImageIndices = &idx;
		CHECK(vkQueuePresentKHR(queue, &pi));
		frames_done++;
	}
	ounze_log("hellovk: %d frames presented\n", frames_done);

fail:
	if (ounze_test_switch("hellovk-leak.txt"))
	{
		ounze_trace("hellovk: hellovk-leak.txt: Vulkan objects left to the driver's exit hook");
		goto done;
	}
	ounze_trace("Vulkan exit: vkDeviceWaitIdle...");
	if (dev) vkDeviceWaitIdle(dev);
	ounze_trace("Vulkan exit: device idle");
	for (int i = 0; i < 2; i++)
	{
		if (fence[i]) vkDestroyFence(dev, fence[i], NULL);
		if (acquired[i]) vkDestroySemaphore(dev, acquired[i], NULL);
		if (rendered[i]) vkDestroySemaphore(dev, rendered[i], NULL);
	}
	if (pool) vkDestroyCommandPool(dev, pool, NULL);
	ounze_trace("Vulkan exit: vkDestroySwapchainKHR...");
	if (chain) vkDestroySwapchainKHR(dev, chain, NULL);
	ounze_trace("Vulkan exit: vkDestroyDevice...");
	if (dev) vkDestroyDevice(dev, NULL);
	ounze_trace("Vulkan exit: vkDestroySurfaceKHR...");
	if (surf) vkDestroySurfaceKHR(inst, surf, NULL);
	ounze_trace("Vulkan exit: vkDestroyInstance...");
	if (inst) vkDestroyInstance(inst, NULL);
	ounze_trace_heap("Vulkan exit: instance destroyed");
	ounze_video_released();
done:
	{
		FILE *r = fopen("sdmc:/switch/ounze-test/hellovk-results.txt", "a");
		if (r) { fprintf(r, "%s: %d frames presented\n", NAME, frames_done); fclose(r); }
	}
#ifdef HELLOVK_SDL
	ounze_sdl_quit();
#endif
	if (!ounze_test_switch("no-relaunch.txt") && ounze_test_switch("hellovk-relaunch.txt")) ounze_relaunch(NULL);
	ounze_leave(0);
	return 0;
}
