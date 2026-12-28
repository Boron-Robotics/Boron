#include "studio/components/shape_looks.h"

namespace boron::studio {

namespace {

using core::ProxyShape;
using ui::AssetIcon;

constexpr ShapeLook kBox = {.shape = ProxyShape::Box, .icon = AssetIcon::Box, .asset = "Box_Proxy", .menu = "shape.box"};
constexpr ShapeLook kSphere = {.shape = ProxyShape::Sphere, .icon = AssetIcon::Sphere, .asset = "Rock_Proxy", .menu = "asset.rock"};
constexpr ShapeLook kCapsule = {.shape = ProxyShape::Capsule, .icon = AssetIcon::Cylinder};
constexpr ShapeLook kCylinder = {.shape = ProxyShape::Cylinder, .icon = AssetIcon::Cylinder, .asset = "Cylinder_Proxy", .menu = "shape.cylinder"};

constexpr const ShapeLook* kAll[] = {&kBox, &kSphere, &kCapsule, &kCylinder};

}  // namespace

const ShapeLook& LookOf(ProxyShape shape) { return *kAll[static_cast<size_t>(shape)]; }
std::span<const ShapeLook* const> AllShapeLooks() { return kAll; }

}  // namespace boron::studio
