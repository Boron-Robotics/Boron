#pragma once

#include "core/scene_data.h"

// How the finish of an object, and sunlight, change what a sensor gets back from it. The shares come from data sheets
// where those say something (light on dark things, sunlight); the others are estimates.
namespace boron::core {

// What a sensor sends out to measure distances.
enum class Wave : uint8_t { None, Light, Sound, Radio };

// One place that something hit. `facing` is how directly: 1 = head-on, 0 = along the surface.
struct Struck {
    Finish finish = Finish::Normal;
    bool ground = false;  // rough, so it sends something back in every direction
    float facing = 1;
};

// The share of the sensor's range that is left on it. 0 = nothing comes back.
float RangeShare(Wave wave, const Struck& at);
// It goes on behind it.
bool GoesThrough(Wave wave, const Struck& at);
// The share of the range that sunlight leaves, both in klux. A limit of 0 = sunlight does nothing.
float SunShare(float sunlight, float limit);

}  // namespace boron::core
