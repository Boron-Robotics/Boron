#pragma once

#include "core/terrain/ground.h"

#include <span>
#include <vector>

// Ready-made ground for a whole map. The user calls them terrains.
//
// To add one: a kind at the end of LandscapeKind and its saved name (scene_data.h, scene_json.cpp), a file in
// core/terrain/landscapes/ with its LandscapeSpec, a line in the list in landscape.cpp, and its name and colors in
// studio/terrain/landscape_looks.cpp. The Content Browser, the Terrain panel, undo, level starts and goals, and the
// objects on the ground then work by themselves.
namespace boron::core {

// What a landscape is sized by.
struct LandscapeScale {
    float half = 64;   // m: from the middle to the nearer edge of the map
    float robot = 1;   // m: how long the robot is, but not less than the map can show
    float cell = 1;    // m between two points
};

struct LandscapeSpec {
    LandscapeKind kind;
    // The height at a point, in m. Every point on its own, so that it looks the same with any number of points.
    float (*height)(const Vec2& at, const LandscapeScale& scale);
};
const LandscapeSpec& SpecOf(LandscapeKind kind);
// In the order of LandscapeKind.
std::span<const LandscapeSpec* const> AllLandscapeSpecs();

// A box seen from above that stays level.
struct LevelArea {
    Vec2 lo, hi;
};
// Where robots start and arrive, and below wide objects such as walls and tables. Those that touch are one.
std::vector<LevelArea> LevelAreas(const ProjectData& p);

// Replaces the whole ground, and keeps the size of the map. It may get finer, so that the shapes show. What stands on
// the ground or floats above it keeps its height above it. `also` stays level too.
void ApplyLandscape(ProjectData& p, LandscapeKind kind, std::span<const LevelArea> also = {});

}  // namespace boron::core
