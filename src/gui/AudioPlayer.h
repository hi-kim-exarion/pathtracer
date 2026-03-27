#pragma once

#include <cstdint>
#include <vector>

/// Simple audio player using miniaudio for playing float PCM buffers.
class AudioPlayer {
public:
    AudioPlayer();
    ~AudioPlayer();

    AudioPlayer(const AudioPlayer&) = delete;
    AudioPlayer& operator=(const AudioPlayer&) = delete;

    /// Play mono float samples at the given sample rate.
    /// Stops any currently playing audio first.
    void Play(const std::vector<float>& samples, uint32_t sampleRate);

    /// Stop playback.
    void Stop();

    /// Is audio currently playing?
    bool IsPlaying() const;

    struct Impl;
private:
    Impl* impl_ = nullptr;
};
