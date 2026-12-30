#include "core/finish.h"

#include <algorithm>

namespace boron::core {

namespace {

constexpr float kCos8 = 0.990f, kCos20 = 0.940f, kCos25 = 0.906f, kCos45 = 0.707f, kCos60 = 0.5f;

float OfLight(const Struck& at) {
    switch (at.finish) {
        case Finish::Dark: return 0.5f;  // small laser sensors: 6 of 12 m, 7 of 12 m; a chip: 1.3 of 3.5 m
        case Finish::Shiny: return at.facing >= kCos20 ? 1.0f : 0.0f;  // like a mirror, it sends the light elsewhere
        case Finish::Glass: return at.facing >= kCos8 ? 0.5f : 0.0f;
        case Finish::Normal: case Finish::Soft: return 1;
    }
    return 1;
}

// Smooth things are a mirror for sound. Rough ground and cloth are not.
float OfSound(const Struck& at) {
    if (at.ground) return at.facing >= kCos60 ? 1.0f : 0.0f;
    if (at.finish == Finish::Soft) return at.facing >= kCos45 ? 0.5f : 0.0f;
    return at.facing >= kCos25 ? 1.0f : 0.0f;
}

float OfRadio(const Struck& at) { return at.finish == Finish::Soft ? 0.6f : at.finish == Finish::Glass ? 0.7f : 1.0f; }

}  // namespace

float RangeShare(Wave wave, const Struck& at) {
    switch (wave) {
        case Wave::Light: return OfLight(at);
        case Wave::Sound: return OfSound(at);
        case Wave::Radio: return OfRadio(at);
        case Wave::None: return 1;
    }
    return 1;
}

bool GoesThrough(Wave wave, const Struck& at) { return wave == Wave::Light && at.finish == Finish::Glass && at.facing < kCos8; }

float SunShare(float sunlight, float limit) { return limit > 0 && sunlight > limit ? limit / sunlight : 1.0f; }

}  // namespace boron::core
