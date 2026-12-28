#include "core/terrain/landscapes/landscapes.h"

namespace boron::core {

constinit const LandscapeSpec kFlatLand = {.kind = LandscapeKind::Flat, .height = [](const Vec2&, const LandscapeScale&) { return 0.0f; }};

}  // namespace boron::core
