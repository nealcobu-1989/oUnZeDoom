/**
 * OpenAL cross platform audio library - Nintendo Switch / Switch 2 audout backend.
 * Written for the UZDoom for Switch 2 port. LGPL-2.0-or-later, like the rest of OpenAL Soft.
 * Copyright 2026 UZDoom for Switch 2 contributors
 * SPDX-License-Identifier: LGPL-2.0-or-later
 *
 * Mixes on a dedicated thread into a small ring of 0x1000-aligned buffers and queues
 * them on audout (48 kHz, stereo, signed 16-bit), refilling each buffer as soon as the
 * system releases it.
 */

#include "config.h"

#include "nxaudio.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <malloc.h>
#include <thread>

#include "althrd_setname.h"
#include "core/device.h"
#include "core/helpers.h"
#include "core/logging.h"

#include <switch.h>

namespace {

using namespace std::string_view_literals;

[[nodiscard]] constexpr auto GetDeviceName() noexcept { return "Switch Audio Out"sv; }

constexpr unsigned int NumBuffers{4};
constexpr unsigned int BufferFrames{1024};          // ~21 ms at 48 kHz
constexpr unsigned int FrameBytes{2 * sizeof(int16_t)};
constexpr size_t BufferBytes{(BufferFrames * FrameBytes + 0xfff) & ~size_t{0xfff}};

std::atomic<int> gAudoutUsers{0};

struct NxAudioBackend final : public BackendBase {
    explicit NxAudioBackend(DeviceBase *device) noexcept : BackendBase{device} { }
    ~NxAudioBackend() override;

    int mixerProc();
    void fill(AudioOutBuffer *buf);

    void open(std::string_view name) override;
    bool reset() override;
    void start() override;
    void stop() override;

    std::atomic<bool> mKillNow{true};
    std::thread mThread;
    AudioOutBuffer mBuffers[NumBuffers]{};
    void *mMemory[NumBuffers]{};
    bool mOpened{false};
    // Statistics for the log (level 3, "verbose" in the launcher)
    uint64_t mFilled{0}, mTimeouts{0}, mBurst{0};
};

NxAudioBackend::~NxAudioBackend()
{
    stop();
    for(auto *&mem : mMemory)
    {
        free(mem);
        mem = nullptr;
    }
    if(mOpened && --gAudoutUsers == 0)
        audoutExit();
}

void NxAudioBackend::fill(AudioOutBuffer *buf)
{
    mDevice->renderSamples(buf->buffer, BufferFrames, 2u);
    ++mFilled;
    buf->data_size = BufferFrames * FrameBytes;
    buf->data_offset = 0;
    armDCacheFlush(buf->buffer, buf->buffer_size);
    audoutAppendAudioOutBuffer(buf);
}

int NxAudioBackend::mixerProc()
{
    SetRTPriority();
    althrd_setname(GetMixerThreadName());

    for(auto &buf : mBuffers)
        fill(&buf);
    TRACE("NxAudio: mixer running, {} buffers of {} frames", NumBuffers, BufferFrames);

    uint64_t lastReport{armGetSystemTick()};
    while(!mKillNow.load(std::memory_order_acquire)
        && mDevice->Connected.load(std::memory_order_acquire))
    {
        AudioOutBuffer *released{nullptr};
        u32 count{0};
        // 100 ms timeout so stop() never waits long.
        if(R_FAILED(audoutWaitPlayFinish(&released, &count, 100'000'000ull)) || !released)
        {
            ++mTimeouts;
            continue;
        }
        fill(released);
        unsigned extra{0};
        while(R_SUCCEEDED(audoutGetReleasedAudioOutBuffer(&released, &count)) && released && count)
        {
            fill(released);
            ++extra;
        }
        // Several buffers released at once means the mixer fell behind (a possible crackle).
        if(extra + 1 >= NumBuffers) ++mBurst;

        const uint64_t now{armGetSystemTick()};
        if(armTicksToNs(now - lastReport) >= 10'000'000'000ull)
        {
            TRACE("NxAudio: {} buffers played, {} waits timed out, {} times the mixer fell behind",
                mFilled, mTimeouts, mBurst);
            lastReport = now;
        }
    }
    TRACE("NxAudio: mixer stopped after {} buffers ({} timeouts, {} late)", mFilled, mTimeouts,
        mBurst);
    return 0;
}

void NxAudioBackend::open(std::string_view name)
{
    if(name.empty())
        name = GetDeviceName();
    else if(name != GetDeviceName())
        throw al::backend_exception{al::backend_error::NoDevice, "Device name \"{}\" not found",
            name};

    if(!mOpened)
    {
        Result rc{0};
        if(gAudoutUsers++ == 0 && R_FAILED(rc = audoutInitialize()))
        {
            --gAudoutUsers;
            ERR("NxAudio: audoutInitialize failed: {:#x}", rc);
            throw al::backend_exception{al::backend_error::NoDevice,
                "audoutInitialize failed: {:#x}", rc};
        }
        TRACE("NxAudio: audout ready, {} Hz, {} channels, state {}", audoutGetSampleRate(),
            audoutGetChannelCount(), int(audoutGetDeviceState()));
        mOpened = true;
    }
    for(unsigned int i{0};i < NumBuffers;++i)
    {
        if(!mMemory[i])
            mMemory[i] = memalign(0x1000, BufferBytes);
        if(!mMemory[i])
        {
            ERR("NxAudio: no memory for audio buffer {}", i);
            throw al::backend_exception{al::backend_error::OutOfMemory, "No memory for audio buffers"};
        }
        std::memset(mMemory[i], 0, BufferBytes);
        mBuffers[i].next = nullptr;
        mBuffers[i].buffer = mMemory[i];
        mBuffers[i].buffer_size = BufferBytes;
        mBuffers[i].data_size = 0;
        mBuffers[i].data_offset = 0;
    }
    mDeviceName = name;
}

bool NxAudioBackend::reset()
{
    // audout only takes 48 kHz stereo 16-bit: OpenAL-soft resamples and downmixes to it.
    mDevice->mSampleRate = audoutGetSampleRate() ? audoutGetSampleRate() : 48000u;
    mDevice->FmtChans = DevFmtStereo;
    mDevice->FmtType = DevFmtShort;
    mDevice->mAmbiOrder = 0;
    mDevice->mUpdateSize = BufferFrames;
    mDevice->mBufferSize = BufferFrames * NumBuffers;
    setDefaultWFXChannelOrder();
    TRACE("NxAudio: device set to {} Hz stereo s16, update {} frames", mDevice->mSampleRate,
        mDevice->mUpdateSize);
    return true;
}

void NxAudioBackend::start()
{
    if(const Result rc{audoutStartAudioOut()}; R_FAILED(rc))
    {
        ERR("NxAudio: audoutStartAudioOut failed: {:#x}", rc);
        throw al::backend_exception{al::backend_error::DeviceError,
            "audoutStartAudioOut failed: {:#x}", rc};
    }
    try {
        mKillNow.store(false, std::memory_order_release);
        mThread = std::thread{&NxAudioBackend::mixerProc, this};
    }
    catch(std::exception& e) {
        audoutStopAudioOut();
        throw al::backend_exception{al::backend_error::DeviceError,
            "Failed to start mixing thread: {}", e.what()};
    }
}

void NxAudioBackend::stop()
{
    if(mKillNow.exchange(true, std::memory_order_acq_rel) || !mThread.joinable())
        return;
    mThread.join();
    audoutStopAudioOut();
    bool flushed{};
    audoutFlushAudioOutBuffers(&flushed);
}

} // namespace


bool NxAudioBackendFactory::init()
{ return true; }

bool NxAudioBackendFactory::querySupport(BackendType type)
{ return type == BackendType::Playback; }

auto NxAudioBackendFactory::enumerate(BackendType type) -> std::vector<std::string>
{
    if(type == BackendType::Playback)
        return std::vector{std::string{GetDeviceName()}};
    return {};
}

BackendPtr NxAudioBackendFactory::createBackend(DeviceBase *device, BackendType type)
{
    if(type == BackendType::Playback)
        return BackendPtr{new NxAudioBackend{device}};
    return nullptr;
}

BackendFactory &NxAudioBackendFactory::getFactory()
{
    static NxAudioBackendFactory factory{};
    return factory;
}
