#ifndef BACKENDS_NXAUDIO_H
// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: LGPL-2.0-or-later
#define BACKENDS_NXAUDIO_H

#include "base.h"

// OpenAL-soft playback backend for Nintendo Switch / Switch 2 homebrew (libnx / libounce
// audout). On Switch 2, libounce opens the AudioOut manager through aud:u.
struct NxAudioBackendFactory final : public BackendFactory {
public:
    auto init() -> bool final;
    auto querySupport(BackendType type) -> bool final;
    auto enumerate(BackendType type) -> std::vector<std::string> final;
    auto createBackend(DeviceBase *device, BackendType type) -> BackendPtr final;
    static auto getFactory() -> BackendFactory&;
};

#endif /* BACKENDS_NXAUDIO_H */
