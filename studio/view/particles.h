#pragma once

#include <vector>

// Simple animations for the 3D view, made of see-through balls. They remember nothing: the time alone says where each
// ball is, so an animation stands still while the time does. The viewport draws them.
namespace boron::studio::particles {

// All measures are shares of the size of what it belongs to.
struct Particle {
    float at;      // along the way that thing points
    float radius;
    float alpha;
};

// The air that a thruster blows out, as a row of balls that move away from it, grow and fade. In shares of MountSize().
// More power blows further and is easier to see; below 0 it blows out of the front.
// `around` is for a thruster with its own robot in the way, such as a propeller at the nose: wide enough to flow past it.
std::vector<Particle> BlownAir(float power, double seconds, bool around = false);

}  // namespace boron::studio::particles
