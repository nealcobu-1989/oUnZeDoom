# The upstream sources the Quake II port builds on, at fixed commits (all GPL-2.0-or-later, stb public domain / MIT).
Q2PRO_URL=https://github.com/q2pro/q2pro.git
Q2PRO_COMMIT=601a8df8433b0c50dbbe37c0716c3793fff140a7          # 2025-12-11
Q2RR_URL=https://github.com/q2pro/q2pro-rerelease-dll.git
Q2RR_COMMIT=26c678c6f9a6ce74af2b1fba33d809a9f251304a           # 2025-04-26
XATRIX_URL=https://github.com/yquake2/xatrix.git
XATRIX_COMMIT=c841a16aed29ad118b5c00a03b68796f274b9680         # 2026-12-11
ROGUE_URL=https://github.com/yquake2/rogue.git
ROGUE_COMMIT=9e7b3160ed27befd5c47872f8e151e5743d0a6ba          # 2026-11-11
STB_URL=https://github.com/nothings/stb.git
STB_COMMIT=21866938dc8288aec83f31bb02e655a0d3847cd7
YQ2_URL=https://github.com/yquake2/yquake2remaster.git
YQ2_COMMIT=cdee384a298069c617c659eec07aff8b2dcde384            # 2026-12-11 (8.71RR17 and later)
# SDL2 for Switch 2: devkitPro's SDL 2.28.5 (branch switch-sdl-2.28-audout), patched by sdl2/apply_sdl.py (copied from
# libounze, branch engine/libounze 211d22e) and sdl2/apply_sdl_gyro.py.
SDL_URL=https://github.com/devkitPro/SDL
SDL_COMMIT=371ccb8dad5a274e01eabd863cd42d75ce89db54
SDL_PATCH_V=2
