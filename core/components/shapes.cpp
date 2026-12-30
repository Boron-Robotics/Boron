#include "core/components/shapes.h"

#include "core/math3d.h"

#include <algorithm>
#include <cmath>

namespace boron::core {

namespace {

float Beyond(float v, float most) { return std::max(0.0f, std::abs(v) - most); }

constexpr ShapeSpec kBox = {
    .shape = ProxyShape::Box,
    .saved = "Box",
    .new_name = "Box",
    .name = "shape.box",
    .half_extents = {1, 1, 1},
    .round = 0,
    .half_box = [](const Vec3& half) { return half; },
    .distance = [](const Vec3& half, const Vec3& at) { return std::hypot(Beyond(at[0], half[0]), Beyond(at[1], half[1]), Beyond(at[2], half[2])); },
};

constexpr ShapeSpec kSphere = {
    .shape = ProxyShape::Sphere,
    .saved = "Sphere",
    .new_name = "Sphere",
    .name = "shape.sphere",
    .half_extents = {1, 1, 1},
    .round = 3,
    .half_box = [](const Vec3& half) { return Vec3{half[0], half[0], half[0]}; },
    .distance = [](const Vec3& half, const Vec3& at) { return std::max(0.0f, Length(at) - half[0]); },
};

constexpr ShapeSpec kCapsule = {
    .shape = ProxyShape::Capsule,
    .saved = "Capsule",
    .new_name = "Capsule",
    .name = "shape.capsule",
    .half_extents = {0.4f, 0.4f, 1.5f},
    .round = 2,
    .half_box = [](const Vec3& half) { return Vec3{half[0], half[0], half[2] + half[0]}; },
    .distance = [](const Vec3& half, const Vec3& at) { return std::max(0.0f, std::hypot(at[0], at[1], Beyond(at[2], half[2])) - half[0]); },
};

constexpr ShapeSpec kCylinder = {
    .shape = ProxyShape::Cylinder,
    .saved = "Cylinder",
    .new_name = "Tree",
    .name = "shape.cylinder",
    .half_extents = {0.4f, 0.4f, 3.0f},
    .round = 2,
    .half_box = [](const Vec3& half) { return Vec3{half[0], half[0], half[2]}; },
    .distance = [](const Vec3& half, const Vec3& at) { return std::hypot(Beyond(std::hypot(at[0], at[1]), half[0]), Beyond(at[2], half[2])); },
};

constexpr const ShapeSpec* kAll[] = {&kBox, &kSphere, &kCapsule, &kCylinder};

}  // namespace

const ShapeSpec& SpecOf(ProxyShape shape) { return *kAll[static_cast<size_t>(shape)]; }
std::span<const ShapeSpec* const> AllShapeSpecs() { return kAll; }

}  // namespace boron::core
