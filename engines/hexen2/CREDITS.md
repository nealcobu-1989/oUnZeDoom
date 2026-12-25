# oUnZe Hexen II: credits and licences

oUnZe Hexen II is Hexen II on Switch 2 and Switch, part of oUnZeDoom (github.com/nealcobu-1989/oUnZeDoom).

| Part | Authors | Licence | Where |
|---|---|---|---|
| Hexen II engine and game code | Raven Software, id Software (Quake engine) | GPL-2.0-or-later (source release) | uHexen2 tree |
| Hammer of Thyrion (uHexen2) 1.5.10, the engine this port builds | O. Sezer, Steven Atkinson and the Anvil/Hammer of Thyrion contributors (see uHexen2's docs/AUTHORS) | GPL-2.0-or-later | fetched at the commit in `upstream.env` |
| h2patch and xdelta3 (CD 1.03 to 1.11 update, built into the NRO), the 1.11 delta files | O. Sezer; Joshua MacDonald (xdelta3); data derived from Raven's free 1.11 patch, as shipped by uHexen2 | GPL-2.0-or-later | uHexen2 tree |
| HeXen2NX: Switch platform layer (sys, video, input, audout sound, button names, console defaults, data checks) that ours started from | hazevauks and contributors, github.com/hazevauks/HeXen2NX (2026-11) | GPL-2.0-or-later | `src/sys_nx.c`, `vid_nx.c`, `in_nx.c`, `snd_nx.c`, `nx_defaults.c`, `nx_data.c`, parts of `patches/apply.py` |
| nx_hal, thread tracker, nx_ui, nx_i18n (copied from oUnZeDoom with the same names) | oUnZeDoom (UZDoom for Switch 2) contributors | GPL-3.0-or-later | `src/nx_hal.*`, `nx_threads.c`, `nx_ui.*`, `nx_i18n.*` |
| stb_vorbis, stb_image | Sean Barrett and contributors | public domain or MIT | fetched at the commit in `upstream.env` |
| Launcher fonts: Cinzel, New Rocker, Noto Sans, M PLUS 1 Code | their authors | SIL OFL 1.1 | oUnZeDoom `port/launcher/` |
| Launcher art (background, rows, panel, button icons) | oUnZeDoom | as oUnZeDoom | oUnZeDoom `port/launcher/` |
| libounce (Switch 2) / libnx (Switch) | switchbrew and libounce contributors | ISC | devkitPro |

The combined program is distributed under the GPL-3.0-or-later, which every GPL-2.0-or-later part allows.
No game data is included: Hexen II and Portal of Praevus are the player's own copies.
