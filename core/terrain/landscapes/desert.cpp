#include "core/terrain/landscapes/landscapes.h"
#include "core/terrain/noise.h"

namespace boron::core {

namespace {

// Dunes, as the wind leaves them: long and gentle on one side, short and steep on the other.
float Height(const Vec2& at, const LandscapeScale& s) {
    constexpr float kWindX = 0.906f, kWindY = 0.423f, kGentle = 0.7f;  // the part of a dune that faces the wind
    const float apart = std::max(0.42f * s.half, 7 * s.robot);
    const float along = (kWindX * at.x + kWindY * at.y) / apart, across = (kWindX * at.y - kWindY * at.x) / apart;
    const float phase = along + 0.55f * Bumps(0.8f * across + 5.2f, 0.35f * along + 1.7f), t = phase - std::floor(phase);
    const float dune = Ease(t < kGentle ? t / kGentle : (1 - t) / (1 - kGentle));
    const float tall = 0.6f + 0.4f * Bumps(0.6f * across + 8.1f, 0.45f * along + 4.4f);
    return apart * (0.11f * dune * tall + 0.03f * Bumps(0.5f * along + 2.5f, 0.5f * across + 9.5f));
}

}  // namespace

constinit const LandscapeSpec kDesertLand = {.kind = LandscapeKind::Desert, .height = Height};

}  // namespace boron::core
