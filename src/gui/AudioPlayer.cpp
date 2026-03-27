#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

#include "AudioPlayer.h"

#include <atomic>
#include <cstring>

// ── Impl ─────────────────────────────────────────────────────────────────────
struct AudioPlayer::Impl {
    ma_device device = {};
    bool deviceInitialized = false;

    // Audio data (owned copy)
    std::vector<float> samples;
    std::atomic<size_t> cursor{0};
    std::atomic<bool> playing{false};
};

// ── miniaudio data callback ──────────────────────────────────────────────────
static void DataCallback(ma_device* pDevice, void* pOutput,
                         const void* /*pInput*/, ma_uint32 frameCount) {
    auto* impl = static_cast<AudioPlayer::Impl*>(pDevice->pUserData);
    auto* out = static_cast<float*>(pOutput);

    if (!impl->playing.load(std::memory_order_relaxed)) {
        std::memset(out, 0, frameCount * sizeof(float));
        return;
    }

    size_t pos = impl->cursor.load(std::memory_order_relaxed);
    size_t total = impl->samples.size();
    size_t toWrite = frameCount;

    if (pos >= total) {
        std::memset(out, 0, frameCount * sizeof(float));
        impl->playing.store(false, std::memory_order_relaxed);
        return;
    }

    size_t remaining = total - pos;
    if (toWrite > remaining) {
        std::memcpy(out, impl->samples.data() + pos, remaining * sizeof(float));
        std::memset(out + remaining, 0, (toWrite - remaining) * sizeof(float));
        impl->cursor.store(total, std::memory_order_relaxed);
        impl->playing.store(false, std::memory_order_relaxed);
    } else {
        std::memcpy(out, impl->samples.data() + pos, toWrite * sizeof(float));
        impl->cursor.store(pos + toWrite, std::memory_order_relaxed);
    }
}

// ── AudioPlayer ──────────────────────────────────────────────────────────────

AudioPlayer::AudioPlayer() : impl_(new Impl) {}

AudioPlayer::~AudioPlayer() {
    Stop();
    if (impl_->deviceInitialized) {
        ma_device_uninit(&impl_->device);
    }
    delete impl_;
}

void AudioPlayer::Play(const std::vector<float>& samples, uint32_t sampleRate) {
    Stop();

    // Store a copy of the samples
    impl_->samples = samples;
    impl_->cursor.store(0, std::memory_order_relaxed);

    // Reinitialize device if sample rate changed or not yet initialized
    if (impl_->deviceInitialized) {
        ma_device_uninit(&impl_->device);
        impl_->deviceInitialized = false;
    }

    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    config.playback.channels = 1;
    config.sampleRate = sampleRate;
    config.dataCallback = DataCallback;
    config.pUserData = impl_;

    if (ma_device_init(nullptr, &config, &impl_->device) != MA_SUCCESS) {
        return;
    }
    impl_->deviceInitialized = true;

    impl_->playing.store(true, std::memory_order_relaxed);
    ma_device_start(&impl_->device);
}

void AudioPlayer::Stop() {
    impl_->playing.store(false, std::memory_order_relaxed);
    if (impl_->deviceInitialized) {
        ma_device_stop(&impl_->device);
    }
}

bool AudioPlayer::IsPlaying() const {
    return impl_->playing.load(std::memory_order_relaxed);
}
