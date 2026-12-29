#pragma once

#include "core/math3d.h"
#include "core/scene_data.h"

#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace boron::core {

// A scene as it is built, standing still, to ask where things are: what is in some direction, and how far one thing is
// from another. Uses the shapes that collide. Later edits to the project do not reach it.
class Surroundings {
public:
    // Null when the scene cannot be built; `out_error` then says why. Hidden things are not in it.
    static std::unique_ptr<Surroundings> Create(const ProjectData& p, std::string& out_error);
    ~Surroundings();
    Surroundings(const Surroundings&) = delete;
    Surroundings& operator=(const Surroundings&) = delete;

    struct Hit {
        std::string id;      // empty = the ground
        float distance = 0;  // m
    };
    // The first thing from `from` along `dir`, both in the world, within `reach`. Never a trigger, nor what is in
    // `ignored`. `groups` has a bit for every geom group that counts, as in SensorMount.
    std::optional<Hit> Look(const Vec3& from, const Vec3& dir, float reach, const std::set<std::string>& ignored = {}, uint32_t groups = ~0u) const;

    // How far the shapes of two things are apart, below 0 = that deep in each other. Nothing when it is more than
    // `reach`, or one of them has no shape. Only of the two themselves, not of what is on them.
    std::optional<float> Gap(std::string_view a, std::string_view b, float reach) const;

private:
    struct State;
    Surroundings();
    std::unique_ptr<State> s_;
};

}  // namespace boron::core
