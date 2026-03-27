#include "tracer.h"

#include <atomic>
#include <cmath>
#include <random>
#include <thread>

#include <glm/geometric.hpp>

// ── Helper: random unit direction on sphere ──────────────────────────────────
static glm::vec3 RandomUnitDirection(std::mt19937& rng) {
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
    while (true) {
        glm::vec3 v(dist(rng), dist(rng), dist(rng));
        float len2 = glm::dot(v, v);
        if (len2 > 1e-4f && len2 <= 1.0f) {
            return v / std::sqrt(len2);
        }
    }
}

// ── Helper: closest distance from point to ray segment ───────────────────────
static float RayPointDistance(const Ray& ray, float tMax, const glm::vec3& point) {
    glm::vec3 op = point - ray.origin;
    float proj = glm::dot(op, ray.direction);
    proj = std::max(0.0f, std::min(proj, tMax));
    glm::vec3 closest = ray.origin + proj * ray.direction;
    return glm::length(point - closest);
}

// ── Trace a single ray, appending results to localPaths ──────────────────────
static void TraceSingleRay(const ShoeboxRoom& room,
                           const TracerConfig& config,
                           std::mt19937& rng,
                           std::vector<PathRecord>& localPaths) {
    Ray ray;
    ray.origin = config.sourcePos;
    ray.direction = RandomUnitDirection(rng);

    std::array<float, kNumBands> energy;
    energy.fill(1.0f);

    float distance = 0.0f;
    int depth = 0;

    while (true) {
        HitRecord hit;
        if (!room.Intersect(ray, hit)) {
            break;
        }

        distance += hit.t;

        // Air absorption
        if (config.airAbsorption) {
            for (int b = 0; b < kNumBands; ++b) {
                energy[b] *= std::exp(-kAirAbsorption[b] * hit.t);
            }
        }

        // Check if ray passes near listener
        float dist = RayPointDistance(ray, hit.t, config.listenerPos);
        if (dist <= config.listenerRadius) {
            glm::vec3 op = config.listenerPos - ray.origin;
            float proj = glm::dot(op, ray.direction);
            float actualDist = distance - hit.t + std::max(0.0f, proj);
            float toa = actualDist / kSpeedOfSound;

            PathRecord rec;
            rec.toa_sec = toa;
            rec.energy = energy;
            rec.depth = depth;
            localPaths.push_back(rec);
        }

        // Wall absorption
        const auto& wallAbs = room.GetAbsorption(hit.wallIndex);
        for (int b = 0; b < kNumBands; ++b) {
            energy[b] *= (1.0f - wallAbs[b]);
        }

        // Energy threshold check
        float totalEnergy = 0.0f;
        for (int b = 0; b < kNumBands; ++b) {
            totalEnergy += energy[b];
        }
        if (totalEnergy < config.energyThreshold) {
            break;
        }

        // Specular reflection
        ray.origin = hit.point + 1e-4f * hit.normal;
        ray.direction = glm::reflect(ray.direction, hit.normal);
        ++depth;
    }
}

// ── Main trace function (multi-threaded) ─────────────────────────────────────
std::vector<PathRecord> TraceRays(const ShoeboxRoom& room,
                                  const TracerConfig& config,
                                  ProgressCallback progress) {
    int nThreads = config.numThreads > 0
        ? config.numThreads
        : static_cast<int>(std::thread::hardware_concurrency());
    if (nThreads < 1) nThreads = 1;

    std::atomic<int> raysCompleted{0};
    std::vector<std::vector<PathRecord>> threadPaths(nThreads);

    // Pre-reserve per-thread storage
    int raysPerThread = config.numRays / nThreads;
    for (auto& tp : threadPaths) {
        tp.reserve(raysPerThread * 4);
    }

    // Launch worker threads
    std::vector<std::thread> workers;
    workers.reserve(nThreads);

    for (int t = 0; t < nThreads; ++t) {
        int start = t * raysPerThread;
        int end = (t == nThreads - 1) ? config.numRays : start + raysPerThread;

        workers.emplace_back([&room, &config, &raysCompleted, &threadPaths, t, start, end]() {
            std::mt19937 rng(42 + t); // per-thread independent seed
            auto& localPaths = threadPaths[t];

            for (int i = start; i < end; ++i) {
                TraceSingleRay(room, config, rng, localPaths);
                raysCompleted.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }

    // Progress reporting from calling thread
    if (progress) {
        while (true) {
            int completed = raysCompleted.load(std::memory_order_relaxed);
            progress(completed, config.numRays);
            if (completed >= config.numRays) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    // Join all workers
    for (auto& w : workers) w.join();

    // Final progress report
    if (progress) {
        progress(config.numRays, config.numRays);
    }

    // Merge results
    size_t totalPaths = 0;
    for (const auto& tp : threadPaths) totalPaths += tp.size();

    std::vector<PathRecord> paths;
    paths.reserve(totalPaths);
    for (auto& tp : threadPaths) {
        paths.insert(paths.end(),
                     std::make_move_iterator(tp.begin()),
                     std::make_move_iterator(tp.end()));
    }

    return paths;
}
