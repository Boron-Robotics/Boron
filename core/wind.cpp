#include "core/wind.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace boron::core {

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kFullHeight = 10;     // m, from where the ground does not slow the wind
constexpr float kRoughness = 0.03f;   // m, of open ground with short grass

// 0 to 1, the same on every system.
float Share(std::mt19937& random) { return static_cast<float>(random()) / 4294967296.0f; }

}  // namespace

Gusts::Gusts(uint32_t seed, float amplitude) {
    // Slow and strong to quick and weak. Together the axes never exceed 1.
    constexpr std::array kStrength = {0.4f, 0.3f, 0.2f, 0.1f}, kSeconds = {9.0f, 3.7f, 1.6f, 0.6f};
    constexpr std::array kAxis = {0.7f, 0.65f, 0.29f};  // gusts are mostly level
    std::mt19937 random(seed ^ 0x57a9e11u);  // not the numbers that the sensors use
    const auto share = [&] { return Share(random); };
    for (size_t axis = 0; axis < 3; ++axis) {
        for (size_t i = 0; i < 4; ++i) {
            const float rate = 2 * kPi / kSeconds[i] * (0.75f + 0.5f * share());
            waves_[axis][i] = {std::max(0.0f, amplitude) * kAxis[axis] * kStrength[i], rate, 2 * kPi * share()};
        }
    }
}

Vec3 Gusts::At(double seconds) const {
    Vec3 out = {0, 0, 0};
    for (size_t axis = 0; axis < 3; ++axis) {
        for (const Wave& w : waves_[axis]) if (w.strength > 0) out[axis] += w.strength * static_cast<float>(std::sin(w.rate * seconds + w.phase));
    }
    return out;
}

Vec3 WindChange(uint32_t seed, float most) {
    if (seed == 0 || most <= 0) return {0, 0, 0};
    std::mt19937 random(seed ^ 0x3c6ef372u);  // not the numbers of the gusts or the sensors
    const float strength = most * std::sqrt(Share(random)), angle = 2 * kPi * Share(random);  // evenly over the disc
    return {strength * std::cos(angle), strength * std::sin(angle), 0};
}

float WindShare(float height) {
    if (height >= kFullHeight) return 1;
    static const float kFull = std::log1p(kFullHeight / kRoughness);
    return std::log1p(std::max(0.0f, height) / kRoughness) / kFull;
}

bool HasWind(const SimulationSettings& s) { return Length(s.base_wind) > 0 || s.wind_gust_amplitude > 0 || s.wind_change > 0; }

Wind::Wind(uint32_t seed, const SimulationSettings& s) : steady_(s.base_wind + WindChange(seed, s.wind_change)), gusts_(seed, s.wind_gust_amplitude) {}

}  // namespace boron::core
