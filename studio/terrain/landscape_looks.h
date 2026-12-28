#pragma once

#include "core/terrain/landscape.h"
#include "studio/editor.h"

#include <glm/glm.hpp>

#include <span>

// How the studio shows every ready-made terrain: its name, its place in the Content Browser and the colors of its ground.
// Its shape is in core/terrain. To add one, see core/terrain/landscape.h.
namespace boron::studio {

// A point of the ground, for its color.
struct GroundPoint {
    glm::vec3 pos;
    float up;    // 1 = level, 0 = upright
    float half;  // m: from the middle to the nearer edge of the map
    float cell;  // m between two points
};

struct LandscapeLook {
    core::LandscapeKind kind;
    const char* asset;  // in the Content Browser
    const char* name;   // the key of its text
    const char* hint;   // likewise: what it is
    ImVec4 color;       // of its icon
    glm::vec3 (*ground)(const GroundPoint& at);
};
const LandscapeLook& LookOf(core::LandscapeKind kind);
// In the order of LandscapeKind.
std::span<const LandscapeLook* const> AllLandscapeLooks();

// Makes the ground of the project this one. Undo brings the old one back.
void UseLandscape(Editor& ed, core::LandscapeKind kind);

}  // namespace boron::studio
