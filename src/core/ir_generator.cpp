#include "ir_generator.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <thread>

#include <pocketfft_hdronly.h>

#define DR_WAV_IMPLEMENTATION
#include <dr_wav.h>

// ── Helper: next power of 2 ──────────────────────────────────────────────────
static size_t NextPow2(size_t n) {
    size_t p = 1;
    while (p < n) p <<= 1;
    return p;
}

// ── Helper: apply Hann-tapered bandpass in frequency domain ──────────────────
// Creates a smooth bandpass mask for the given frequency range.
// Uses a Hann taper over `taperBins` bins at each edge for smooth rolloff.
static void ApplyBandpass(std::vector<std::complex<float>>& freq,
                          size_t fftLen, uint32_t sampleRate,
                          float lowHz, float highHz, int taperBins = 8) {
    size_t complexLen = freq.size();
    float binWidth = static_cast<float>(sampleRate) / static_cast<float>(fftLen);

    int lowBin  = static_cast<int>(lowHz / binWidth);
    int highBin = static_cast<int>(highHz / binWidth);

    // Clamp
    lowBin  = std::max(0, std::min(lowBin,  static_cast<int>(complexLen) - 1));
    highBin = std::max(0, std::min(highBin, static_cast<int>(complexLen) - 1));

    for (size_t i = 0; i < complexLen; ++i) {
        int bin = static_cast<int>(i);
        float gain = 0.0f;

        if (bin >= lowBin && bin <= highBin) {
            gain = 1.0f;

            // Hann taper at low edge
            int distFromLow = bin - lowBin;
            if (distFromLow < taperBins && taperBins > 0) {
                float t = static_cast<float>(distFromLow) / static_cast<float>(taperBins);
                gain *= 0.5f * (1.0f - std::cos(3.14159265f * t));
            }

            // Hann taper at high edge
            int distFromHigh = highBin - bin;
            if (distFromHigh < taperBins && taperBins > 0) {
                float t = static_cast<float>(distFromHigh) / static_cast<float>(taperBins);
                gain *= 0.5f * (1.0f - std::cos(3.14159265f * t));
            }
        }

        freq[i] *= gain;
    }
}

// ── Generate per-band filtered IR ────────────────────────────────────────────
std::vector<float> GenerateFilteredIR(const std::vector<PathRecord>& paths,
                                      uint32_t sampleRate) {
    if (paths.empty()) return {};

    // Find max TOA to determine IR length
    float maxToa = 0.0f;
    for (const auto& p : paths) {
        if (p.toa_sec > maxToa) maxToa = p.toa_sec;
    }

    // Add 50ms tail padding
    float irDurationSec = maxToa + 0.05f;
    size_t irLength = static_cast<size_t>(irDurationSec * sampleRate);
    if (irLength < 1) irLength = 1;

    // 1. Build per-band impulse arrays
    std::array<std::vector<float>, kNumBands> bandIR;
    for (int b = 0; b < kNumBands; ++b) {
        bandIR[b].assign(irLength, 0.0f);
    }

    int placedCount = 0;
    for (const auto& path : paths) {
        size_t idx = static_cast<size_t>(path.toa_sec * sampleRate);
        if (idx >= irLength) continue;

        for (int b = 0; b < kNumBands; ++b) {
            if (path.energy[b] > 0.0f) {
                bandIR[b][idx] += std::sqrt(path.energy[b]);
            }
        }
        ++placedCount;
    }

    std::printf("  IR: %zu samples (%.1f ms), %d paths placed\n",
                irLength, irDurationSec * 1000.0f, placedCount);

    // 2. FFT bandpass filtering per band, then sum
    size_t fftLen = NextPow2(irLength);
    size_t complexLen = fftLen / 2 + 1;

    // pocketfft setup
    pocketfft::shape_t shape = {fftLen};
    pocketfft::stride_t strideReal = {static_cast<ptrdiff_t>(sizeof(float))};
    pocketfft::stride_t strideCplx = {static_cast<ptrdiff_t>(sizeof(std::complex<float>))};
    pocketfft::shape_t axes = {0};

    // Per-band filtered results (independent buffers for parallel processing)
    std::array<std::vector<float>, kNumBands> bandResult;
    for (auto& br : bandResult) br.resize(fftLen, 0.0f);

    // 8 bands in parallel
    std::vector<std::thread> bandThreads;
    bandThreads.reserve(kNumBands);

    for (int b = 0; b < kNumBands; ++b) {
        bandThreads.emplace_back([&, b]() {
            // Zero-pad to fftLen
            std::vector<float> padded(fftLen, 0.0f);
            std::copy(bandIR[b].begin(), bandIR[b].end(), padded.begin());

            // Forward FFT
            std::vector<std::complex<float>> freq(complexLen);
            pocketfft::r2c(shape, strideReal, strideCplx, axes, pocketfft::FORWARD,
                            padded.data(), freq.data(), 1.0f);

            // Apply bandpass filter
            ApplyBandpass(freq, fftLen, sampleRate, kBandLowHz[b], kBandHighHz[b]);

            // Inverse FFT
            pocketfft::c2r(shape, strideCplx, strideReal, axes, pocketfft::BACKWARD,
                            freq.data(), bandResult[b].data(),
                            1.0f / static_cast<float>(fftLen));

            // Trim to irLength (bandResult already sized to irLength)
        });
    }

    for (auto& t : bandThreads) t.join();

    // Sum all bands
    std::vector<float> finalIR(irLength, 0.0f);
    for (int b = 0; b < kNumBands; ++b) {
        for (size_t i = 0; i < irLength; ++i) {
            finalIR[i] += bandResult[b][i];
        }
    }

    // 3. Normalize
    float maxAbs = 0.0f;
    for (size_t i = 0; i < irLength; ++i) {
        float v = std::abs(finalIR[i]);
        if (v > maxAbs) maxAbs = v;
    }
    if (maxAbs > 1e-8f) {
        float scale = 0.95f / maxAbs;
        for (auto& s : finalIR) s *= scale;
    }

    std::printf("  IR peak before normalize: %.6f\n", maxAbs);

    return finalIR;
}

// ── WAV Writer (dr_wav) ──────────────────────────────────────────────────────
bool WriteWav(const std::string& filePath,
              const std::vector<float>& samples,
              uint32_t sampleRate) {
    if (samples.empty()) return false;

    drwav_data_format format;
    format.container = drwav_container_riff;
    format.format = DR_WAVE_FORMAT_PCM;
    format.channels = 1;
    format.sampleRate = sampleRate;
    format.bitsPerSample = 16;

    drwav wav;
    if (!drwav_init_file_write(&wav, filePath.c_str(), &format, nullptr)) {
        std::fprintf(stderr, "Error: Failed to open WAV file for writing: %s\n",
                     filePath.c_str());
        return false;
    }

    // Convert float [-1,1] to int16
    std::vector<int16_t> pcm(samples.size());
    for (size_t i = 0; i < samples.size(); ++i) {
        float clamped = std::max(-1.0f, std::min(1.0f, samples[i]));
        pcm[i] = static_cast<int16_t>(clamped * 32767.0f);
    }

    drwav_write_pcm_frames(&wav, samples.size(), pcm.data());
    drwav_uninit(&wav);

    return true;
}
