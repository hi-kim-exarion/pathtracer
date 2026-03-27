#pragma once

#include "room.h"
#include <functional>
#include <vector>

// Progress callback: (currentRay, totalRays)
using ProgressCallback = std::function<void(int, int)>;

// ── Path Record ──────────────────────────────────────────────────────────────
struct PathRecord {
    float toa_sec;                       // time of arrival (seconds)
    std::array<float, kNumBands> energy; // per-band remaining energy
    int depth;                           // number of reflections
};

// ── Tracer Configuration ─────────────────────────────────────────────────────
struct TracerConfig {
    glm::vec3 sourcePos   = {2.0f, 1.5f, 2.0f};
    glm::vec3 listenerPos = {7.0f, 1.5f, 5.0f};
    int numRays            = 100000;
    float listenerRadius   = 0.1f;     // detection sphere radius (m)
    float energyThreshold  = 1e-6f;    // stop tracing when total energy drops below
    bool airAbsorption     = true;
    int numThreads         = 0;       // 0 = auto (hardware_concurrency)
};

// ── Trace function ───────────────────────────────────────────────────────────
/// Trace rays through the shoebox room, collecting path records.
std::vector<PathRecord> TraceRays(const ShoeboxRoom& room,
                                  const TracerConfig& config,
                                  ProgressCallback progress = nullptr);
