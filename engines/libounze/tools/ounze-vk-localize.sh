#!/bin/bash
# ounze-vk-localize.sh DRIVER.a OUT.a [OBJCOPY]
# A copy of the static Vulkan driver (OunceVK's libouncevk.a, or the Mesa SDK's libvulkan.a) in which only
# ounce_vkGetInstanceProcAddr stays global, so it links next to volk (or any loader that defines its own vk* names).
# Start volk with volkInitializeCustom(ounze_vk_loader()). Copyright (c) 2026 oUnZe contributors. SPDX-License-Identifier: Zlib
set -e
IN=$1; OUT=$2; OC=${3:-aarch64-none-elf-objcopy}
[ -f "$OUT" ] && [ "$OUT" -nt "$IN" ] && exit 0
$OC --redefine-sym vkGetInstanceProcAddr=ounce_vkGetInstanceProcAddr "$IN" "$OUT.tmp"
$OC -w -L 'vk*' "$OUT.tmp" "$OUT"
rm -f "$OUT.tmp"
echo "$OUT: vk* symbols local, ounce_vkGetInstanceProcAddr global"
