# OpenAL Soft backend for Switch 2 and Switch (audout)

`nxaudio.cpp` / `nxaudio.h` add an `nx` playback backend to OpenAL Soft (tested with 1.24.3 in oUnZeDoom). They are
LGPL-2.0-or-later, like OpenAL Soft itself, and become part of it when built: an engine under GPL-2.0-only may link
the result (LGPL 2, section 3). Keep OpenAL Soft's licence text with the NRO and the rebuild instructions.

    python3 apply_openal.py <openal-soft source>     # copies the backend in and registers it (idempotent)

Then build OpenAL Soft as a static library with the console's toolchain, as `scripts/build-openal.sh` of oUnZeDoom
does (`-DLIBTYPE=STATIC -DALSOFT_DLOPEN=OFF`, every other backend off). The backend mixes on its own thread: stop
the OpenAL device (alcCloseDevice) before `ounze_leave()`, or the thread tracker will report the mixer thread.
