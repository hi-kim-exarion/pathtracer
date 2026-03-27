#include "ir_generator.h"
#include "room.h"
#include "tracer.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// ── Simple CLI argument parsing ──────────────────────────────────────────────

static void PrintUsage(const char* progName) {
    std::printf(
        "Usage: %s [options]\n"
        "\n"
        "Room Impulse Response simulator using path tracing.\n"
        "\n"
        "Room:\n"
        "  --width <m>         Room width  / x-axis (default: 10.0)\n"
        "  --depth <m>         Room depth  / z-axis (default: 8.0)\n"
        "  --height <m>        Room height / y-axis (default: 3.0)\n"
        "  --material <name>   Wall material preset (default: concrete)\n"
        "                      Options: concrete, brick, wood, glass, carpet,\n"
        "                               curtain, plaster, acoustic_tile\n"
        "\n"
        "Source / Listener:\n"
        "  --source <x,y,z>    Source position (default: 2.0,1.5,2.0)\n"
        "  --listener <x,y,z>  Listener position (default: 7.0,1.5,5.0)\n"
        "\n"
        "Simulation:\n"
        "  --rays <n>          Number of rays (default: 100000)\n"
        "  --no-air            Disable air absorption\n"
        "\n"
        "Output:\n"
        "  --output <file>     Output WAV file (default: rir.wav)\n"
        "  --sample-rate <hz>  Sample rate (default: 48000)\n"
        "\n",
        progName);
}

static glm::vec3 ParseVec3(const char* str) {
    float x, y, z;
    if (std::sscanf(str, "%f,%f,%f", &x, &y, &z) != 3) {
        std::fprintf(stderr, "Error: Invalid vec3 format '%s' (expected x,y,z)\n", str);
        std::exit(1);
    }
    return {x, y, z};
}

int main(int argc, char* argv[]) {
    // Defaults
    float roomWidth  = 10.0f;
    float roomDepth  = 8.0f;
    float roomHeight = 3.0f;
    std::string material = "concrete";
    std::string outputFile = "rir.wav";
    uint32_t sampleRate = kIRSampleRate;

    TracerConfig tracerConfig;

    // Parse arguments
    for (int i = 1; i < argc; ++i) {
        auto arg = [&](const char* name) { return std::strcmp(argv[i], name) == 0; };
        auto next = [&]() -> const char* {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "Error: %s requires an argument\n", argv[i]);
                std::exit(1);
            }
            return argv[++i];
        };

        if (arg("--help") || arg("-h")) { PrintUsage(argv[0]); return 0; }
        else if (arg("--width"))       roomWidth  = std::atof(next());
        else if (arg("--depth"))       roomDepth  = std::atof(next());
        else if (arg("--height"))      roomHeight = std::atof(next());
        else if (arg("--material"))    material = next();
        else if (arg("--source"))      tracerConfig.sourcePos = ParseVec3(next());
        else if (arg("--listener"))    tracerConfig.listenerPos = ParseVec3(next());
        else if (arg("--rays"))        tracerConfig.numRays = std::atoi(next());
        else if (arg("--no-air"))      tracerConfig.airAbsorption = false;
        else if (arg("--output"))      outputFile = next();
        else if (arg("--sample-rate")) sampleRate = std::atoi(next());
        else {
            std::fprintf(stderr, "Unknown option: %s\n", argv[i]);
            PrintUsage(argv[0]);
            return 1;
        }
    }

    // ── Setup ────────────────────────────────────────────────────────────────
    std::printf("=== Path Tracer RIR Simulator ===\n");
    std::printf("Room: %.1f x %.1f x %.1f m (%s)\n",
                roomWidth, roomHeight, roomDepth, material.c_str());
    std::printf("Source:   (%.1f, %.1f, %.1f)\n",
                tracerConfig.sourcePos.x, tracerConfig.sourcePos.y,
                tracerConfig.sourcePos.z);
    std::printf("Listener: (%.1f, %.1f, %.1f)\n",
                tracerConfig.listenerPos.x, tracerConfig.listenerPos.y,
                tracerConfig.listenerPos.z);
    std::printf("Rays: %d, Sample rate: %u Hz\n\n",
                tracerConfig.numRays, sampleRate);

    ShoeboxRoom room(roomWidth, roomHeight, roomDepth);
    room.SetAllWallsMaterial(material);

    // ── Trace ────────────────────────────────────────────────────────────────
    std::printf("[1/3] Tracing rays...\n");
    auto t0 = std::chrono::high_resolution_clock::now();

    auto paths = TraceRays(room, tracerConfig);

    auto t1 = std::chrono::high_resolution_clock::now();
    double traceSec = std::chrono::duration<double>(t1 - t0).count();
    std::printf("  Done: %zu paths found (%.2f sec)\n\n", paths.size(), traceSec);

    if (paths.empty()) {
        std::fprintf(stderr, "Error: No paths found. Check source/listener positions.\n");
        return 1;
    }

    // ── Generate IR ──────────────────────────────────────────────────────────
    std::printf("[2/3] Generating per-band filtered IR...\n");
    auto t2 = std::chrono::high_resolution_clock::now();

    auto ir = GenerateFilteredIR(paths, sampleRate);

    auto t3 = std::chrono::high_resolution_clock::now();
    double irSec = std::chrono::duration<double>(t3 - t2).count();
    std::printf("  Done (%.2f sec)\n\n", irSec);

    // ── Write WAV ────────────────────────────────────────────────────────────
    std::printf("[3/3] Writing WAV: %s\n", outputFile.c_str());

    if (WriteWav(outputFile, ir, sampleRate)) {
        std::printf("  Done: %zu samples, %.1f ms\n",
                    ir.size(), static_cast<float>(ir.size()) / sampleRate * 1000.0f);
    } else {
        std::fprintf(stderr, "Error: Failed to write WAV file.\n");
        return 1;
    }

    std::printf("\nTotal time: %.2f sec\n",
                std::chrono::duration<double>(
                    std::chrono::high_resolution_clock::now() - t0).count());

    return 0;
}
