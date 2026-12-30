#pragma once

#include "core/scene_data.h"

#include <span>

// Every shape of a 3D object or part has one description, in shapes.cpp, with its geometry. Its icon and its mesh are in
// studio/components/shape_looks.cpp and studio/view/mesh.cpp, how the air slows it in core/air.cpp.
namespace boron::core {

struct ShapeSpec {
    ProxyShape shape;
    const char* saved;     // in project files, so it never changes
    const char* new_name;  // of a new object
    const char* name;      // the key of its text, "Capsule"
    Vec3 half_extents;     // of a new object, see Obstacle::half_extents
    int round;             // how many of its sizes, from X on, are its radius: 0, 2 or 3. Only the first of them counts
    // Of the box around it, for these half extents.
    Vec3 (*half_box)(const Vec3& half);
    // How far a point is from its outside, 0 inside. The point is seen from its middle.
    float (*distance)(const Vec3& half, const Vec3& at);
};

const ShapeSpec& SpecOf(ProxyShape shape);
// In the order of ProxyShape.
std::span<const ShapeSpec* const> AllShapeSpecs();

inline Vec3 HalfBoxOf(ProxyShape shape, const Vec3& half) { return SpecOf(shape).half_box(half); }

}  // namespace boron::core
