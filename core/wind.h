#pragma once

#include "core/math3d.h"
#include "core/scene_data.h"

#include <array>
#include <cstdint>

// The wind of one episode: the steady wind, how it differs from episode to episode, its gusts, and how the ground slows it.
namespace boron::core {

// How the wind changes over time. No gust is stronger than the amplitude, and the same seed always gives the
// same gusts.
class Gusts {
public:
    Gusts() = default;
    Gusts(uint32_t seed, float amplitude);
    Vec3 At(double seconds) const;        // m/s, to add to the steady wind

private:
    struct Wave { float strength, rate, phase; };
    std::array<std::array<Wave, 4>, 3> waves_{};
};

// Added to the steady wind for one episode: level, in any direction, by up to `most` m/s. Seed 0 changes nothing.
Vec3 WindChange(uint32_t seed, float most);

// The share of the wind that is left at a height above the ground, 0 to 1. All of it from 10 m, where wind is usually
// measured; about 60 % at 1 m, as over short grass.
float WindShare(float height);

// Whether there can be any wind with these settings.
bool HasWind(const SimulationSettings& s);

// All of it together.
class Wind {
public:
    Wind() = default;
    Wind(uint32_t seed, const SimulationSettings& s);
    const Vec3& Steady() const noexcept { return steady_; }                 // without the gusts
    Vec3 At(double seconds) const { return steady_ + gusts_.At(seconds); }  // m/s, high above the ground

private:
    Vec3 steady_ = {0, 0, 0};
    Gusts gusts_;
};

}  // namespace boron::core
