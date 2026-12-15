Half-Life for the original Switch (upstream Xash3D FWGS Switch port by fgsfds, built from source by oUnZe)
=========================================================================================================
  sdmc:/switch/halflife/xash.nro            the engine (open it from the homebrew menu)
  sdmc:/switch/halflife/*.so                renderer, menu and file system, loaded at run time (libsolder)
  sdmc:/switch/halflife/valve/              copy here everything inside Steam's "Half-Life\valve" (keep extras.pk3,
                                            cl_dlls\ and dlls\ from this build; do not overwrite them with Steam's)
  sdmc:/switch/halflife/gearbox/, bshift/   Opposing Force and Blue Shift from Steam, same rule (keep our dlls/cl_dlls)
The engine and the game code are separate files here, as upstream ships them. Upstream's own builds:
https://github.com/FWGS/xash3d-fwgs/releases/tag/continuous
