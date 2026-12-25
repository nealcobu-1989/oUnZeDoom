# libounze licence audit

Date: 2026-12-14. Scope: every file in `port/patches/overlay/src/common/platform/posix/switch2/` and `port/openal/`
of oUnZeDoom (`next`, `670cb85`), to decide what can be relicensed so that GPL-2.0-only engines (vkQuake, Yamagi
Quake II, uHexen2, Quake3e) can link our platform code.

Nothing in the UZDoom port was changed: its files keep `GPL-3.0-or-later`. libounze holds new or relicensed copies.

## Method

1. **Git history.** The repository's history starts at `2694ee1` ("oUnZeDoom 0.9.0"), a single import, so the
   pre-0.9.0 history is not available here. Every commit is by `nealcobu-1989` (the maintainer) with Claude as co-author;
   no outside contributor has a commit. Three later commits name outside sources in their messages and were read
   line by line: `068c73d` (performance and stability fixes from UZDoom NX2 / RDoom NX), `d973be7` (Switch 1
   Vulkan, TPIDR_EL0 bridge from RDoom NX patch 0014) and `c5f38c2` (Switch 1 window reset, "found by RDoom NX /
   UZDoom NX2").
2. **Text comparison.** Each file's code lines (25 characters or more, whitespace normalised, comments left out)
   were looked up in UZDoom `f7b7f0cf` (`/home/claude/uzdoom/base`) and in Didier's UZDoom NX2 tree
   (`/home/claude/sw1/didier`: its 73 patches, which include RDoom NX's, and its launcher sources). Matches were then
   read by hand: most are API calls any code must write the same way (`padConfigureInput(1, ...)`,
   `swkbdConfigMakePresetDefault(&kbd)`, UZDoom's own function signatures).
3. **OpenAL Soft.** `nxaudio.cpp` was compared with OpenAL Soft 1.24.3's backends on the PC
   (`alc/backends`).

| File | Code lines | Same lines in UZDoom | Same lines in NX2/RDoom |
|---|---|---|---|
| gl_sysfb.h | 18 | 17 | 0 |
| hardware.cpp | 11 | 4 | 0 |
| i_gui.cpp | 1 | 1 | 0 |
| i_main.cpp | 26 | 3 | 2 (signatures) |
| i_specialpaths.cpp | 24 | 14 | 12 (UZDoom signatures) |
| i_system.cpp | 36 | 21 | 6 (UZDoom signatures) |
| st_start.cpp | 6 | 1 | 1 (signature) |
| switchvideo.cpp | 126 | 35 | 22 (UZDoom/ZVulkan calls) |
| nx_input.cpp | 225 | 28 | 6 |
| nx_governor.cpp / .h | 54 / 6 | 1 / 0 | **36 / 4** |
| nx_lights.cpp / .h | 35 / 7 | 2 / 0 | **28 / 7** |
| nx_hal.c / .h | 273 / 43 | 1 / 0 | 3 (libnx API calls) |
| nx_threads.c | 75 | 0 | **7 (TLS bridge)** |
| nx_i18n.cpp / .h | 82 / 15 | 0 / 1 | **4 (lookup table)** / 1 |
| nx_i18n_strings.inc | 577 | 0 | 0 |
| nx_ui.cpp / .h | 137 / 18 | 0 / 0 | 4 (common loops) |
| nx_launcher.cpp / .h | 839 / 2 | 1 / 0 | 6 (API calls, loops) |
| nx_wadinfo.cpp / .h | 392 / 21 | 2 / 0 | 8 (common loops) |
| nx_egl_stubs.c | 14 | 0 | 0 |
| compat/dlfcn.h, vpx/vpx_image.h | 5, 3 | 0 | 0 |
| openal/nxaudio.cpp / .h | 94 / 9 | (OpenAL Soft: 17-20 per backend) | 0 |
| openal/apply_openal.py | 22 | 0 | 0 |

## Classification

### A. Derived from UZDoom / GZDoom (GPL-3.0-or-later): cannot be relicensed

| File | Why |
|---|---|
| `switchvideo.cpp` | Says so: "Based on UZDoom's posix/sdl/sdlglvideo.cpp", with Marisa Heit's, Christoph Oelckers' and the GZDoom/UZDoom maintainers' notices. |
| `gl_sysfb.h` | 17 of 18 code lines are UZDoom's `gl_sysfb.h`. |
| `i_main.cpp`, `i_system.cpp`, `i_specialpaths.cpp`, `hardware.cpp`, `st_start.cpp`, `i_gui.cpp` | Implementations of UZDoom's platform interfaces, written from UZDoom's SDL/POSIX versions (up to 21 of 36 lines identical). Even the lines we wrote only make sense inside UZDoom. |
| `nx_input.cpp` | UZDoom's joystick glue (`IJoystickConfig`, `M_LoadJoystickConfig`, `I_StartupJoysticks`, `I_Rumble`), shaped after UZDoom's `i_joystick.cpp`. The hardware half it calls (pads, gyro, rumble) is in `nx_hal.c`, which is ours. |

These stay in the UZDoom port. libounze has none of their code. Its Vulkan surface helper (`vk/ounze_vk.c`) was
written from OunceVK's documented API (`vkCreateViSurfaceNN` on `nwindowGetDefault()`), not from `switchvideo.cpp`.

### B. Taken from UZDoom NX2 (Didier, GPL-3.0) or RDoom NX (Renan, Aeon, GPL-3.0): cannot be relicensed by us

| File / part | Source | What libounze does instead |
|---|---|---|
| `nx_governor.cpp/.h`, `nx_lights.cpp/.h` | Ported from NX2 patch 0010 (frame-rate stabilizer, light budget); 36 of 54 and 28 of 35 lines match. Doom renderer data anyway. | Not in libounze. Each engine writes its own stabilizer if it wants one. |
| `nx_threads.c`: the TPIDR_EL0 bridge (`tls_bridge()`, the constructor on the main thread, `untracked_trampoline`) | RDoom NX patch 0014 via NX2 (`nx_tls_bridge.c`, "Copyright 2026 RDoom contributors. GPLv3"). Our untracked trampoline follows its `NXTlsThreadEntry` closely. | Left out. `threads.c` was rewritten without it (records for every thread, heap records when the table is full, no untracked path) and offers `ounze_threads_set_start_hook()`, so an engine can run its own per-thread code. Now in the separate GPL-3.0 add-on `libounze_s1gpl` (see Decisions). |
| `nx_hal.c`: `nxhal_window_prepare()` (Switch 1: `nwindowReleaseBuffers`, `format = ~0u`, `usage = 0` after the launcher's framebuffer) | RDoom NX (NX2 patches 0013/0016), commit `c5f38c2`. | Left out. `ounze_set_window_prepare_hook()` / `ounze_window_prepare()` let the engine supply it. Now in the GPL-3.0 add-on `libounze_s1gpl`. |
| `nx_hal.c`: shader cache in the program's folder (`MESA_SHADER_CACHE_DIR`) | An idea from NX2 patch 0070. Their line is `setenv("MESA_SHADER_CACHE_DIR", RDOOM_SD_ROOT "/cache/ouncevk", 1)`; ours was written independently. | Kept (one `setenv` of an environment variable; no expression copied), with credit in the code comment and here. |
| `nx_i18n.cpp`: the lookup table (`kStrings[]` filled by `#include`, `Table()` building an `unordered_map<string_view, const Entry*>` in a lambda) and the header's wording ("written in English in the source and goes through ...; a string without a translation is shown in English") | Didier's launcher `launcher/src/core/i18n.cpp` and `i18n.h` (GPLv3). Our header already credited the idea. | `src/i18n.cpp` is new: tables from any number of callers, merged into one sorted index searched with `std::lower_bound`, newest table first. Plural rules, the console-language map and `{n}` placeholders were ours and were rewritten anyway. |

Also from NX2/RDoom but outside the two folders audited: the Vulkan teardown order (RDoom 0062) and the performance
patches in `apply.py`, the Switch 1 NVK workarounds. They are UZDoom patches and stay there.

### C. Written by us (the maintainer and Claude): can be relicensed

| File | Notes | In libounze as |
|---|---|---|
| `nx_hal.c/.h` (all but the two parts in B) | Start-up, folders, log rotation, exit trace with the `--wrap` hooks on `__nx_gpu_exit`, `__nx_win_exit`, `fsdevUnmountAll`, test switches, crash handler, watchdog, relaunch, controllers, gyro, rumble, keyboard, video modes. The exception-stack definitions follow libnx's documented interface. | `src/hal.c`, `src/input.c`, `include/ounze/ounze.h`, rewritten with the SD root as a parameter, a log base name, engine test switches, `ounze_chain()` and a watchdog pause. |
| `nx_threads.c` (the tracker) | Ours: records, `_Unwind_Backtrace` of the creator, `pthread_create` wrapper, report. | `src/threads.c`, rewritten (see B). |
| `nx_ui.cpp/.h` | Ours. Uses FreeType and font files. | `src/ui.cpp`, rewritten on stb_truetype (public domain / MIT) with the console's shared fonts, so it ships no font; same premultiplied blending. |
| `nx_i18n_strings.inc` | Our translations. No line matches NX2's table (two common phrases, "Mapa inicial" and "Carte de départ", are ordinary translations). The rows with Doom's skill names come from UZDoom's `language.csv`. | Not copied: libounze has a new table for its own screens (`src/i18n_strings.inc`). |
| `nx_launcher.cpp/.h` | Ours, but built around Doom's library (IWADs, levels, mods) and drawn with art derived from the UZDoom logo (CC BY-SA 4.0). | `src/launcher.cpp` is a new generic launcher with the same design (tabs, profiles with play time, options, footer hints, word wrap with CJK rules) and engine callbacks; neutral look drawn in code, no images. |
| `nx_wadinfo.cpp/.h` | Ours; Doom WAD/PK3 reader. | Not needed outside UZDoom: not copied. Relicensable if an engine ever wants it. |
| `nx_egl_stubs.c`, `compat/dlfcn.h`, `vpx/vpx_image.h` | Ours, trivial stubs. | Not copied. `src/dl.c` (dlopen over linked modules) replaces the stubs for engines with game libraries. |
| `port/openal/apply_openal.py` | Ours. | Relicensable; copy in `openal/` under zlib. |
| `isolate_core.sh` (PokeDaisy port), `scripts/build.sh`'s `vk_copy` | Ours. | Generalised as `tools/ounze-isolate.py` and `tools/ounze-vk-localize.sh`. |

### D. Derived from OpenAL Soft (LGPL-2.0-or-later): keep the LGPL

`port/openal/nxaudio.cpp/.h` is our backend, written for OpenAL Soft's internal backend interface and shaped on its
own backends: 17 to 20 of its 94 code lines appear in OpenAL Soft's `null.cpp`, `oss.cpp`, `sndio.cpp` or
`opensl.cpp` (the mixer-thread start/stop, error throws, device-name checks). It is part of OpenAL Soft when built,
and its header already says LGPL-2.0-or-later. **No relicensing is needed**: LGPL-2.0-or-later can be combined with
GPL-2.0-only programs (LGPL 2 section 3 allows converting to the GPL, version 2 or later). libounze carries an
unchanged copy in `openal/` under that licence.

## Decision: the zlib licence

**Decided by the maintainer on 2026-12-14: zlib** ("whatever lets us develop most freely"). libounze's own code is
released under the zlib licence (`LICENSE`). The reasons it was recommended:

1. **It links with every engine on the list.** zlib-licensed code can be combined with GPL-2.0-only (vkQuake,
   Yamagi Quake II, uHexen2, Quake3e), GPL-2.0-or-later, GPL-3.0 (UZDoom, iortcw), Raze's GPLv2 plus BUILDLIC, and
   Xash3D. GPL-2.0-or-later would also link with the GPL engines.
2. **It adds no problem where one already exists.** Half-Life's game code (HLSDK) is not GPL. A permissive
   libounze stays out of that question; a GPL libounze would be one more GPL component in that binary.
3. **SDL2 already uses it.** Every SDL-based engine ships the zlib notice already, and our SDL2 changes (Vulkan,
   input) are under it too, so one licence covers both.
4. **It asks the least of a release.** Only the source keeps the notice; no text has to travel with each NRO. MIT
   would also work, but its notice is meant to go with "all copies or substantial portions", which in practice
   means every binary zip.
5. **Others can take it back.** Didier offered to share his code with us. A permissive library lets him, or
   anyone porting to Switch 2, use ours in return.

The cost is that the library carries no copyleft. The engines keep theirs, so an engine built with libounze stays GPL
as a whole. If the maintainer prefers copyleft for the library itself, **GPL-2.0-or-later** is the alternative. It still
links with all the GPL engines, but point 2 above then matters for Half-Life.

Who can relicense: every commit is by the maintainer (with Claude). The current headers say "UZDoom for Switch 2
contributors". libounze's headers say "oUnZe contributors" and SPDX `Zlib`.

## Decisions

1. **Licence: zlib** (the maintainer, 2026-12-14). Final in `LICENSE` and every header.
2. **The two RDoom NX / UZDoom NX2 pieces** (the maintainer, 2026-12-14): he has asked Renan (RDoom NX) and Didier
   (UZDoom NX2) to allow them under zlib. Until they confirm in writing, they live in a separate, optional
   **GPL-3.0-or-later add-on, `libounze_s1gpl.a`** (`s1gpl/ounze_s1compat.c`), credited to them, built for Switch 1
   only and linked only by GPL-3 programs (README.md lists which engines may). The zlib core keeps only the hooks.
   If they agree, the two functions move into the core and the add-on goes away.

   Background, as first written: the Switch 1 engines need them for Mesa GL or Vulkan: the TPIDR_EL0
   bridge (about 4 lines, run at the start of every thread) and the window reset after the launcher's framebuffer
   (3 lines). They are short and functional, but we saw their code. The clean way is to **ask Renan (Aeon) and Didier
   for permission to use those two snippets under zlib**, with credit. Didier already offered to share code. Until
   then:
   - they stay in UZDoom's GPLv3 overlay;
   - libounze has hooks for them (`ounze_threads_set_start_hook`, `ounze_set_window_prepare_hook`);
   - GPL-2.0-only engines on Switch 1 must not copy them.
   - Switch 2 does not need either one: libounce handles TPIDR_EL0, and the window needs no reset.

## Credits kept

- `src/hal.c`: the shader-cache-in-the-program-folder idea credits UZDoom NX2 (DidierSardine) / RDoom NX (Renan, Aeon).
- `include/ounze/ounze_i18n.h`: keying translations by the English text was first seen in Didier's NX2 launcher.
- `tools/ounze-isolate.py`: generalised from our PokeDaisy port's `isolate_core.sh`.
- stb_truetype and stb_image: Sean Barrett (public domain / MIT), unchanged in `third_party/stb/`.
