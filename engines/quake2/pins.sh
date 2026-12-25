PORT_VERSION=1.0.0
# The upstream sources the Quake II port builds on, at fixed commits (all GPL-2.0-or-later, stb public domain / MIT).
Q2PRO_URL=https://github.com/q2pro/q2pro.git
Q2PRO_COMMIT=601a8df8433b0c50dbbe37c0716c3793fff140a7          # 2025-12-11
Q2RR_URL=https://github.com/q2pro/q2pro-rerelease-dll.git
Q2RR_COMMIT=26c678c6f9a6ce74af2b1fba33d809a9f251304a           # 2025-04-26
XATRIX_URL=https://github.com/yquake2/xatrix.git
XATRIX_COMMIT=c841a16aed29ad118b5c00a03b68796f274b9680         # 2026-12-11
ROGUE_URL=https://github.com/yquake2/rogue.git
ROGUE_COMMIT=9e7b3160ed27befd5c47872f8e151e5743d0a6ba          # 2026-11-11
# Zaero's game code (Team Evolve, 1998; Yamagi's copy) is under id's 1997 "limited program source code license", not the
# GPL: it is left out unless you ask for it with ZAERO=1, and a build with it is for your own use only, not to share.
ZAERO_URL=https://github.com/yquake2/zaero.git
ZAERO_COMMIT=57062e62fef6e7aeebb470ba0e104d48c73d530c         # 2026-11-11
ZAERO=${ZAERO:-0}
# The re-release's game code (GPL-2.0) and what it needs: {fmt} (MIT) and JsonCpp (MIT / public domain).
RRGAME_URL=https://github.com/id-Software/quake2-rerelease-dll.git
RRGAME_COMMIT=8dc1fc9794c01ece06881e703851b768fb3994de       # 2023-10-03
FMT_URL=https://github.com/fmtlib/fmt.git
FMT_COMMIT=40626af88bd7df9a5fb80be7b25ac85b122d6c21         # 11.2.0
JSONCPP_URL=https://github.com/open-source-parsers/jsoncpp.git
JSONCPP_COMMIT=89e2973c754a9c02a49974d839779b151e95afd6     # 1.9.6
STB_URL=https://github.com/nothings/stb.git
STB_COMMIT=21866938dc8288aec83f31bb02e655a0d3847cd7
YQ2_URL=https://github.com/yquake2/yquake2remaster.git
YQ2_COMMIT=cdee384a298069c617c659eec07aff8b2dcde384            # 2026-12-11 (8.71RR17 and later)
# SDL2 for Switch 2: devkitPro's SDL 2.28.5 (branch switch-sdl-2.28), patched by sdl2/apply_sdl.py (copied from
# libounze, branch engine/libounze 211d22e) and sdl2/apply_sdl_gyro.py.
SDL_URL=https://github.com/devkitPro/SDL
SDL_COMMIT=0738d3c9f6993875e2f3dd0e8cc0bb4ae4440b4e
SDL_PATCH_V=3
