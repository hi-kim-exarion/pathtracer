#include "room.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_map>

// ── Material Presets ─────────────────────────────────────────────────────────
// Absorption coefficients per octave band (63–8000 Hz)
// Sources: various acoustic engineering references

static const std::unordered_map<std::string, MaterialPreset> kPresets = {
    {"concrete",
     {"concrete",
      {0.01f, 0.01f, 0.02f, 0.02f, 0.02f, 0.03f, 0.04f, 0.05f}}},
    {"brick",
     {"brick",
      {0.02f, 0.02f, 0.03f, 0.03f, 0.04f, 0.05f, 0.06f, 0.07f}}},
    {"wood",
     {"wood",
      {0.15f, 0.11f, 0.10f, 0.07f, 0.06f, 0.07f, 0.07f, 0.06f}}},
    {"glass",
     {"glass",
      {0.35f, 0.25f, 0.18f, 0.12f, 0.07f, 0.05f, 0.04f, 0.03f}}},
    {"carpet",
     {"carpet",
      {0.02f, 0.06f, 0.14f, 0.37f, 0.60f, 0.65f, 0.70f, 0.72f}}},
    {"curtain",
     {"curtain",
      {0.07f, 0.31f, 0.49f, 0.75f, 0.70f, 0.60f, 0.55f, 0.50f}}},
    {"plaster",
     {"plaster",
      {0.01f, 0.02f, 0.02f, 0.03f, 0.04f, 0.05f, 0.05f, 0.05f}}},
    {"acoustic_tile",
     {"acoustic_tile",
      {0.20f, 0.40f, 0.70f, 0.80f, 0.60f, 0.60f, 0.55f, 0.50f}}},
};

const MaterialPreset& GetMaterialPreset(const std::string& name) {
    auto it = kPresets.find(name);
    if (it == kPresets.end()) {
        throw std::runtime_error("Unknown material preset: " + name);
    }
    return it->second;
}

// ── ShoeboxRoom ──────────────────────────────────────────────────────────────

ShoeboxRoom::ShoeboxRoom(float width, float height, float depth)
    : width_(width), height_(height), depth_(depth) {
    // Default: concrete walls
    SetAllWallsMaterial("concrete");
}

void ShoeboxRoom::SetWallMaterial(Wall wall, const BandArray& absorption) {
    absorption_[static_cast<int>(wall)] = absorption;
}

void ShoeboxRoom::SetAllWallsMaterial(const BandArray& absorption) {
    for (int i = 0; i < 6; ++i) {
        absorption_[i] = absorption;
    }
}

void ShoeboxRoom::SetAllWallsMaterial(const std::string& presetName) {
    SetAllWallsMaterial(GetMaterialPreset(presetName).absorption);
}

bool ShoeboxRoom::Intersect(const Ray& ray, HitRecord& hit) const {
    // Test 6 axis-aligned planes, find closest positive t
    float tMin = std::numeric_limits<float>::max();
    bool found = false;

    // Plane definitions: {axis, position, normal direction, wall index}
    struct Plane {
        int axis;       // 0=x, 1=y, 2=z
        float pos;      // plane position along axis
        float normalDir; // +1 or -1 (inward-facing normal)
        int wallIndex;
    };

    const Plane planes[6] = {
        {0, 0.0f,    +1.0f, 0}, // x=0      (XNeg, normal +x)
        {0, width_,  -1.0f, 1}, // x=width  (XPos, normal -x)
        {1, 0.0f,    +1.0f, 2}, // y=0      (YNeg, normal +y)
        {1, height_, -1.0f, 3}, // y=height (YPos, normal -y)
        {2, 0.0f,    +1.0f, 4}, // z=0      (ZNeg, normal +z)
        {2, depth_,  -1.0f, 5}, // z=depth  (ZPos, normal -z)
    };

    for (const auto& p : planes) {
        float d = ray.direction[p.axis];
        if (std::abs(d) < 1e-8f) continue; // parallel to plane

        float t = (p.pos - ray.origin[p.axis]) / d;
        if (t < 1e-5f) continue; // behind ray or too close

        if (t < tMin) {
            // Check if hit point is inside room bounds on other axes
            glm::vec3 pt = ray.origin + t * ray.direction;
            int a1 = (p.axis + 1) % 3;
            int a2 = (p.axis + 2) % 3;
            float bounds[3] = {width_, height_, depth_};

            if (pt[a1] >= -1e-4f && pt[a1] <= bounds[a1] + 1e-4f &&
                pt[a2] >= -1e-4f && pt[a2] <= bounds[a2] + 1e-4f) {
                tMin = t;
                hit.t = t;
                hit.point = pt;
                hit.normal = glm::vec3(0.0f);
                hit.normal[p.axis] = p.normalDir;
                hit.wallIndex = p.wallIndex;
                found = true;
            }
        }
    }

    return found;
}
