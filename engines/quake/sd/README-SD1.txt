Quake for the original Switch (QuakespasmNX by fgsfds) - SD card guide
=====================================================================

This is QuakespasmNX (QuakeSpasm 0.93.2 for Switch, OpenGL), built unchanged except: no MP3 music (Ogg works).
It plays the CLASSIC Quake files. The 2021 re-release's files (QuakeEX.kpf, its id1/pak0.pak, dopa, mg1) need a
newer engine: they work in the Switch 2 build (vkQuake), not here.

1. Copy the folder "switch/quake" of this package to the root of the SD card:
       sdmc:/switch/quake/quakespasmnx.nro
2. Copy the classic data (Steam and GOG include it in the Quake install folder, outside "rerelease"):
       sdmc:/switch/quake/id1/pak0.pak
       sdmc:/switch/quake/id1/pak1.pak
       sdmc:/switch/quake/hipnotic/pak0.pak   (Scourge of Armagon, optional)
       sdmc:/switch/quake/rogue/pak0.pak      (Dissolution of Eternity, optional)
   Use lower-case names (rename PAK0.PAK to pak0.pak). Music: id1/music/track02.ogg ... (optional).
3. Start "QuakespasmNX" from the homebrew menu. With more game folders than id1, it first asks which one to play.
   If it crashes, look for error.log in sdmc:/switch/quake/.
