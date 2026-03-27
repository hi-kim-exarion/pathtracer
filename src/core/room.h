#pragma once

#include <array>
#include <glm/glm.hpp>
#include <string>

// ── Constants ────────────────────────────────────────────────────────────────
constexpr int kNumBands = 8;
constexpr float kSpeedOfSound = 343.0f; // m/s

// ISO 266 / IEC 61260 standard octave band center frequencies (Hz)
constexpr float kBandCenterHz[kNumBands] = {
    63.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f};

// Crossover frequencies: center * 2^(-1/2) and center * 2^(+1/2)
constexpr float kBandLowHz[kNumBands] = {
    44.194f, 88.388f, 176.777f, 353.553f,
    707.107f, 1414.214f, 2828.427f, 5656.854f};

constexpr float kBandHighHz[kNumBands] = {
    88.388f, 176.777f, 353.553f, 707.107f,
    1414.214f, 2828.427f, 5656.854f, 11313.708f};

// Air absorption coefficients per band (Np/m) — simplified ISO 9613-1
// (20°C, 50% RH, 1 atm)
constexpr float kAirAbsorption[kNumBands] = {
    0.0001f, 0.0003f, 0.0006f, 0.0012f,
    0.0025f, 0.0065f, 0.0220f, 0.0700f};

// ── Enums ────────────────────────────────────────────────────────────────────
enum class Wall : int {
    XNeg = 0, // left   (x = 0)
    XPos = 1, // right  (x = width)
    YNeg = 2, // floor  (y = 0)
    YPos = 3, // ceiling(y = height)
    ZNeg = 4, // back   (z = 0)
    ZPos = 5, // front  (z = depth)
    Count = 6
};

// ── Material presets ─────────────────────────────────────────────────────────
using BandArray = std::array<float, kNumBands>;

struct MaterialPreset {
    std::string name;
    BandArray absorption; // per-band absorption coefficients [0,1]
};

const MaterialPreset& GetMaterialPreset(const std::string& name);

// ── Ray / Hit ────────────────────────────────────────────────────────────────
struct Ray {
    glm::vec3 origin;
    glm::vec3 direction;
};

struct HitRecord {
    float t;           // distance to hit
    glm::vec3 point;   // hit position
    glm::vec3 normal;  // outward normal
    int wallIndex;     // which wall was hit (0-5)
};

// ── Shoebox Room ─────────────────────────────────────────────────────────────
class ShoeboxRoom {
public:
    ShoeboxRoom(float width, float height, float depth);

    void SetWallMaterial(Wall wall, const BandArray& absorption);
    void SetAllWallsMaterial(const BandArray& absorption);
    void SetAllWallsMaterial(const std::string& presetName);

    bool Intersect(const Ray& ray, HitRecord& hit) const;

    const BandArray& GetAbsorption(int wallIndex) const {
        return absorption_[wallIndex];
    }

    float Width()  const { return width_; }
    float Height() const { return height_; }
    float Depth()  const { return depth_; }

private:
    float width_, height_, depth_;
    std::array<BandArray, 6> absorption_;
};
