#pragma once

#include "core/math3d.h"
#include "core/scene_data.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <string>
#include <vector>

// The ground of a project: a grid of heights, centred on the origin. Everything that reads or changes it goes through
// here. What changes its shape by hand are the brushes, see brush.h.
namespace boron::core {

struct Vec2 {
    float x = 0, y = 0;
};
inline float Distance(const Vec2& a, const Vec2& b) { return std::hypot(b.x - a.x, b.y - a.y); }

// Heights of the size a project says. Nothing when they do not fit it. Points outside are clamped to the edge.
struct GroundView {
    int width = 0, height = 0;  // points along X and Y
    float cell = 1;             // m between two points
    const float* z = nullptr;

    explicit GroundView(const ProjectData& p) : GroundView(p, p.terrain_heights) {}
    GroundView(const ProjectData& p, std::span<const float> heights);

    explicit operator bool() const { return z != nullptr; }
    float LengthX() const { return static_cast<float>(width - 1) * cell; }
    float LengthY() const { return static_cast<float>(height - 1) * cell; }
    float XOf(int ix) const { return (static_cast<float>(ix) - 0.5f * static_cast<float>(width - 1)) * cell; }
    float YOf(int iy) const { return (static_cast<float>(iy) - 0.5f * static_cast<float>(height - 1)) * cell; }
    size_t Index(int ix, int iy) const { return static_cast<size_t>(iy) * static_cast<size_t>(width) + static_cast<size_t>(ix); }
    float At(int ix, int iy) const { return z[Index(std::clamp(ix, 0, width - 1), std::clamp(iy, 0, height - 1))]; }
    float HeightAt(float x, float y) const;
    float HeightAt(const Vec2& at) const { return HeightAt(at.x, at.y); }
    bool Contains(const Vec2& at) const { return std::abs(at.x) <= 0.5f * LengthX() && std::abs(at.y) <= 0.5f * LengthY(); }
    float SlopeAt(const Vec2& at) const;  // degrees, 0 = level
};

// The same, to change.
struct Ground : GroundView {
    explicit Ground(ProjectData& p) : GroundView(p), out(z ? p.terrain_heights.data() : nullptr) {}
    float& At(int ix, int iy) const { return out[Index(ix, iy)]; }
    float* out;
};

// The points of the ground within `reach` of `at`, as a box of whole points. Empty when that is outside.
struct GroundArea {
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;  // both ends belong to it
};
GroundArea AreaAround(const GroundView& ground, const Vec2& from, const Vec2& to, float reach);

float TerrainHeightAt(const ProjectData& p, float x, float y);

// ---- Its size ----
inline constexpr float kFinestGround = 0.05f;     // m between two points
inline constexpr int kMostGroundPoints = 1024;    // along a side, for new sizes
inline constexpr int kManyGroundPoints = 512;     // along a side: works, but takes noticeably more memory and time

struct GroundSize {
    float x = 0, y = 0;  // m
    float cell = 1;      // m between two points

    int PointsX() const;
    int PointsY() const;
    bool operator==(const GroundSize&) const = default;
};
GroundSize SizeOfGround(const ProjectData& p);
// What can be made of it: not too many points, and at least two along each side.
GroundSize PossibleSize(GroundSize wanted);
// Keeps the shape around the middle. New ground beyond the old edge continues at the height of the edge. What stands
// on the ground stays on it.
void ResizeGround(ProjectData& p, const GroundSize& size);
// How close the points should be for the robot to feel the shape of the ground, without making them too many for this
// map. Nothing without a robot.
std::optional<float> CellForRobot(const ProjectData& p);

// ---- What stands on it ----
// Keeps objects, triggers and the robot on the ground while its shape changes. What floats, or is stuck in something
// else, stays where it is unless told otherwise. Create it before the change, and call Follow() after each step.
class Standing {
public:
    // What floats stays where it is, or keeps its height above the ground as well.
    enum class Floating : uint8_t { Stays, Follows };
    explicit Standing(const ProjectData& p, Floating floating = Floating::Stays);
    void Follow(ProjectData& p) const;

private:
    struct Item {
        std::string id;
        Vec2 lo, hi;   // what it covers
        bool rests;    // on the highest point below it, like the robot and loose objects. Fixed ones, such as trees and
                       // long walls, follow the ground below their middle
        float z;       // in the world, at the start
        float ground;  // below it, at the start
    };
    static float GroundBelow(const GroundView& ground, const Item& item);
    std::vector<Item> items_;
};

}  // namespace boron::core
