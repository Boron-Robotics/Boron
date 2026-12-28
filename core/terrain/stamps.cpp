#include "core/terrain/stamps.h"

#include "core/terrain/noise.h"

namespace boron::core {

namespace {

float Ease(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
bool InSquare(float x, float y) { return std::max(std::abs(x), std::abs(y)) <= 1.0001f; }

float Hill(float x, float y) { return Ease(1 - std::hypot(x, y)); }

// Round but uneven, with steep sides.
float Rock(float x, float y) {
    const float r = std::hypot(x, y) * (1.15f + 0.15f * Bumps(1.7f * x + 5, 1.7f * y + 3));
    return r >= 1 ? 0 : std::sqrt(1 - r * r) * (0.9f + 0.1f * Bumps(4 * x, 4 * y));
}

// Level on top, straight sides.
float Step(float x, float y) { return InSquare(x, y) ? 1.0f : 0.0f; }

// Along x, a third as wide as it is long, with a level bottom.
float Ditch(float x, float y) { return InSquare(x, y) ? -Ease(2 * (1 - 3 * std::abs(y))) : 0; }

// A bowl with a raised rim.
float Crater(float x, float y) {
    const float r = std::hypot(x, y);
    return r < 0.75f ? -1 + 1.25f * (r / 0.75f) * (r / 0.75f) : 0.25f * Ease((1 - r) / 0.25f);
}

constexpr StampSpec kHill = {.kind = StampKind::Hill, .shape = Hill};
constexpr StampSpec kRock = {.kind = StampKind::Rock, .shape = Rock};
constexpr StampSpec kStep = {.kind = StampKind::Step, .square = true, .shape = Step};
constexpr StampSpec kDitch = {.kind = StampKind::Ditch, .square = true, .shape = Ditch};
constexpr StampSpec kCrater = {.kind = StampKind::Crater, .shape = Crater};
constexpr const StampSpec* kAll[] = {&kHill, &kRock, &kStep, &kDitch, &kCrater};

}  // namespace

const StampSpec& SpecOf(StampKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const StampSpec* const> AllStampSpecs() { return kAll; }

}  // namespace boron::core
