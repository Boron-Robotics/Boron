#include "core/components/sensors/sensors.h"

#include <algorithm>
#include <cmath>

// Like a small depth camera: a distance for every cell of a grid.
namespace boron::core {

std::array<uint32_t, 2> GridOf(const SensorMount& s) { return {std::clamp(s.num_rays, 1u, kMaxGridSide), std::clamp(s.rows, 1u, kMaxGridSide)}; }

namespace sensors {

namespace {

// Every row from the right to the left, from the top row down.
std::vector<Vec3> GridRays(const SensorMount& s) {
    const auto [columns, rows] = GridOf(s);
    const float fov = std::clamp(s.fov_deg, 0.0f, 360.0f) * kDegToRad, up = std::clamp(s.fov_up_deg, 0.0f, 180.0f) * kDegToRad;
    const auto at = [](uint32_t i, uint32_t count, float angle) { return count == 1 ? 0.0f : angle * (static_cast<float>(i) / static_cast<float>(count - 1) - 0.5f); };
    std::vector<Vec3> out;
    for (uint32_t r = 0; r < rows; ++r) {
        const float pitch = -at(r, rows, up);
        for (uint32_t c = 0; c < columns; ++c) {
            const float yaw = at(c, columns, fov);
            out.push_back({std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)});
        }
    }
    return out;
}

void Usual(const ProjectData&, SensorMount& s) {
    s.num_rays = s.rows = 8;
    s.fov_deg = 60;
    s.fov_up_deg = 45;
    s.max_range = 10;
    s.min_range = std::min(s.min_range, s.max_range);
    s.update_hz = 30;
}

}  // namespace

constinit const SensorSpec kDepthGrid = {
    .kind = SensorKind::DepthGrid,
    .saved = "DepthGrid",
    .new_name = "Depth_Grid",
    .name = "kind.depth_grid.name",
    .a = "kind.depth_grid.a",
    .is_grid = true,
    .usual = Usual,
    .rays = GridRays,
    .shape = [](const SensorMount& s) -> std::vector<int> { return {static_cast<int>(GridOf(s)[1]), static_cast<int>(GridOf(s)[0])}; },
    .write = WriteDistances,
    .meaning = [](const ProjectData&, const SensorMount&) {
        return std::string("A grid of distances, each divided by max_range (1 = nothing in range). Row by row from the top one down, each from the right to the left");
    },
};

}  // namespace sensors

}  // namespace boron::core
