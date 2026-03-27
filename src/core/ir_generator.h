#pragma once

#include "tracer.h"
#include <string>
#include <vector>

constexpr uint32_t kIRSampleRate = 48000;

// ── IR Generation ────────────────────────────────────────────────────────────

/// Generate a frequency-dependent impulse response from traced paths.
/// Each band is bandpass-filtered via FFT, then summed to produce the final IR.
/// Returns the final IR samples (mono, 48kHz).
std::vector<float> GenerateFilteredIR(const std::vector<PathRecord>& paths,
                                      uint32_t sampleRate = kIRSampleRate);

// ── WAV Output ───────────────────────────────────────────────────────────────

/// Write mono float samples to a 16-bit PCM WAV file using dr_wav.
bool WriteWav(const std::string& filePath,
              const std::vector<float>& samples,
              uint32_t sampleRate);
