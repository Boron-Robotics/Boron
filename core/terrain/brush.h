#pragma once

#include "core/terrain/ground.h"

#include <cstdint>
#include <span>
#include <vector>

// Brushes change the shape of the ground while the user drags the mouse over it.
//
// To add one: a kind at the end of BrushKind, a file in core/terrain/brushes/ with its BrushSpec, a line in the list in
// brush.cpp, and how it looks in studio/terrain/brush_looks.cpp. The mouse, the ring, undo, the panel and the objects on
// the ground then work by themselves.
namespace boron::core {

enum class BrushKind : uint8_t { Raise, Smooth, Flatten, Roughen, Ramp, Stamp };
enum class StampKind : uint8_t { Hill, Rock, Step, Ditch, Crater };

// What the user sets. Each brush uses what it needs of it.
struct Brush {
    BrushKind kind = BrushKind::Raise;
    float size = 0;           // m across. 0 = not chosen yet, see SetUsualSizes()
    float strength = 50;      // %
    float edge = 70;          // %: how much of it fades out towards the rim
    bool to_height = false;   // Flatten: to `height` instead of the height where the stroke began
    float height = 0;         // m
    float bump_size = 0;      // Roughen: m from one bump to the next
    StampKind stamp = StampKind::Hill;
    float stamp_height = 0;   // m
    float turn = 0;           // Stamp: degrees, to the left
};
// Chooses the sizes that are not chosen yet, to fit the robot and the ground.
void SetUsualSizes(const ProjectData& p, Brush& brush);
// Half of its size. Never so small that it falls between the points of the ground.
float RadiusOf(const GroundView& ground, const Brush& brush);

// One step of a stroke, as a brush gets it.
struct BrushStep {
    const Brush& brush;
    GroundView before;      // the ground when the stroke began
    Vec2 from;              // where that was
    Vec2 at;                // where the mouse is now
    float radius = 1;       // m
    float seconds = 0;      // since the last step
    bool opposite = false;  // Shift is held

    float Strength() const { return 0.01f * brush.strength; }
    // How much of the brush counts this far from its middle: 1 inside, falling to 0 at the rim.
    float Weight(float distance) const;
    // How far something moves in this step that covers `share` of the way each second at full strength.
    float Approach(float share) const { return 1 - std::exp(-share * Strength() * seconds); }
};

struct BrushSpec {
    BrushKind kind;
    // Off: works while the mouse is held, a bit more in every step.
    // On: makes one shape from where the stroke began to where the mouse is. Each step starts from the ground as it was.
    bool one_shape = false;
    bool has_opposite = false;  // Shift does the opposite
    void (*apply)(const Ground& ground, const BrushStep& step);
};
const BrushSpec& SpecOf(BrushKind kind);
// In the order of BrushKind.
std::span<const BrushSpec* const> AllBrushSpecs();

// Calls `change(height, x, y, weight)` for every point the brush reaches at `step.at`.
template <typename Fn>
void ForBrushPoints(const Ground& ground, const BrushStep& step, Fn&& change) {
    const GroundArea area = AreaAround(ground, step.at, step.at, step.radius);
    for (int iy = area.y0; iy <= area.y1; ++iy) {
        for (int ix = area.x0; ix <= area.x1; ++ix) {
            const float x = ground.XOf(ix), y = ground.YOf(iy), weight = step.Weight(Distance({x, y}, step.at));
            if (weight > 0) change(ground.At(ix, iy), x, y, weight);
        }
    }
}

// From pressing the mouse button to letting go.
class BrushStroke {
public:
    // Sizes of `brush` have to be chosen.
    BrushStroke(const ProjectData& p, const Brush& brush, const Vec2& from);
    // The mouse is at `to`. Returns whether the ground changed.
    bool Move(ProjectData& p, const Vec2& to, float seconds, bool opposite = false);

    const Vec2& From() const { return from_; }
    // The ground when it began. The mouse should point at that: a hill growing towards the camera would otherwise
    // pull the brush along.
    GroundView Before(const ProjectData& p) const { return {p, before_}; }

private:
    Brush brush_;
    Vec2 from_, at_;
    std::vector<float> before_;
    Standing standing_;
    bool started_ = false, opposite_ = false;
};

}  // namespace boron::core
