#include "core/terrain/landscapes/landscapes.h"

namespace boron::core {

namespace {

float Height(const Vec2&, const LandscapeScale&) { return 0; }

}  // namespace

constinit const LandscapeSpec kFlatLand = {.kind = LandscapeKind::Flat, .height = Height};

}  // namespace boron::core
