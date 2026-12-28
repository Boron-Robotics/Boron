#pragma once

#include "core/terrain/brush.h"

// The shapes of the Stamp brush. To add one: a kind at the end of StampKind, a function and a line in stamps.cpp, and its
// name in studio/terrain/brush_looks.cpp.
namespace boron::core {

struct StampSpec {
    StampKind kind;
    bool square = false;  // fills a square instead of a circle
    // Its height at a point, as a share of the height the user set. It reaches from -1 to 1 along x and y, and is 0 beyond.
    float (*shape)(float x, float y);
};
const StampSpec& SpecOf(StampKind kind);
// In the order of StampKind.
std::span<const StampSpec* const> AllStampSpecs();

}  // namespace boron::core
