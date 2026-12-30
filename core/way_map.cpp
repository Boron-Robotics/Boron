#include "core/way_map.h"

#include "core/components/shapes.h"
#include "core/math3d.h"
#include "core/scene_ops.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>

namespace boron::core {
namespace {

constexpr float kCell = 0.25f;         // m, larger on a ground that is larger than kMost cells
constexpr uint32_t kMost = 512;        // cells along one side
constexpr float kFar = std::numeric_limits<float>::infinity();

// How far a point is from the outside of an object, 0 inside.
float DistanceTo(const Obstacle& o, const Rigid& frame, const Vec3& at) {
    Vec3 p = frame.ApplyInverse(at), half = o.half_extents;
    for (size_t i = 0; i < 3; ++i) {
        p[i] -= o.proxy_center[i] * o.transform.scale[i];
        half[i] = std::abs(half[i] * o.transform.scale[i]);
    }
    return SpecOf(o.shape).distance(half, p);
}

// A box in any direction, seen from above.
class Footprint {
public:
    Footprint(const Rigid& frame, const Vec3& half) {
        std::vector<Point> all;
        for (int i = 0; i < 8; ++i) {
            const Vec3 at = frame.Apply({i & 1 ? half[0] : -half[0], i & 2 ? half[1] : -half[1], i & 4 ? half[2] : -half[2]});
            all.push_back({at[0], at[1]});
        }
        std::sort(all.begin(), all.end());
        all.erase(std::unique(all.begin(), all.end()), all.end());
        // The outermost corners, counterclockwise: along one side, then back along the other.
        for (const bool back : {false, true}) {
            const size_t first = corners_.size();
            for (const Point& p : all) {
                while (corners_.size() >= first + 2 && Side(corners_[corners_.size() - 2], corners_.back(), p) <= 0) corners_.pop_back();
                corners_.push_back(p);
            }
            corners_.pop_back();  // the other side starts with it
            if (!back) std::reverse(all.begin(), all.end());
        }
    }
    float DistanceTo(float x, float y) const {  // 0 inside
        const Point at{x, y};
        bool inside = corners_.size() > 2;
        float out = kFar;
        for (size_t i = 0; i < corners_.size(); ++i) {
            const Point &a = corners_[i], &b = corners_[(i + 1) % corners_.size()];
            const float dx = b[0] - a[0], dy = b[1] - a[1], length = dx * dx + dy * dy;
            const float t = length > 0 ? std::clamp(((x - a[0]) * dx + (y - a[1]) * dy) / length, 0.0f, 1.0f) : 0.0f;
            out = std::min(out, std::hypot(x - a[0] - t * dx, y - a[1] - t * dy));
            inside = inside && Side(a, b, at) >= 0;
        }
        return inside ? 0 : out;
    }

private:
    using Point = std::array<float, 2>;
    static float Side(const Point& a, const Point& b, const Point& p) { return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]); }
    std::vector<Point> corners_;
};

}  // namespace

std::shared_ptr<const WayMap> WayMap::Build(const ProjectData& p) {
    const auto body = BoundsOf(p, kRobotId);
    if (!body || p.parts.empty()) return nullptr;
    const float reach_x = static_cast<float>(p.terrain_width) * p.terrain_cell_size, reach_y = static_cast<float>(p.terrain_height) * p.terrain_cell_size;
    if (!(reach_x > 0 && reach_y > 0)) return nullptr;
    auto map = std::make_shared<WayMap>();
    WayMap& m = *map;
    m.size_ = std::max(kCell, std::max(reach_x, reach_y) / static_cast<float>(kMost));
    m.width_ = std::max(1u, static_cast<uint32_t>(std::ceil(reach_x / m.size_)));
    m.height_ = std::max(1u, static_cast<uint32_t>(std::ceil(reach_y / m.size_)));
    m.cells_.assign(static_cast<size_t>(m.width_) * m.height_, Cell::Free);

    const auto middle = [&](uint32_t cx, uint32_t cy) {
        return std::pair((static_cast<float>(cx) + 0.5f - 0.5f * static_cast<float>(m.width_)) * m.size_, (static_cast<float>(cy) + 0.5f - 0.5f * static_cast<float>(m.height_)) * m.size_);
    };
    // Calls fn(cell, x, y) for every cell within `far` of a place.
    const auto around = [&](const Vec3& at, float far_x, float far_y, const auto& fn) {
        const auto first = [&](float v, uint32_t count) { return static_cast<uint32_t>(std::clamp(std::floor(v / m.size_ + 0.5f * static_cast<float>(count)), 0.0f, static_cast<float>(count - 1))); };
        for (uint32_t cy = first(at[1] - far_y, m.height_); cy <= first(at[1] + far_y, m.height_); ++cy) {
            for (uint32_t cx = first(at[0] - far_x, m.width_); cx <= first(at[0] + far_x, m.width_); ++cx) {
                const auto [x, y] = middle(cx, cy);
                fn(cy * m.width_ + cx, x, y);
            }
        }
    };
    // Thick enough that no way slips through a thin wall between two cells.
    const float solid = 0.71f * m.size_, wide = std::max(solid, 0.5f * std::min(body->hi[0] - body->lo[0], body->hi[1] - body->lo[1]));
    const float tall = std::max(0.05f, body->hi[2] - body->lo[2]);
    const auto mark = [&](uint32_t cell, float away) {
        if (away < solid) m.cells_[cell] = Cell::Blocked;
        else if (away < wide && m.cells_[cell] == Cell::Free) m.cells_[cell] = Cell::Near;
    };
    for (const auto& o : p.obstacles) {
        const auto frame = EntityFrame(p, o.id);
        const auto box = BoundsOf(p, o.id);
        if (o.mass > 0 || !frame || !box) continue;
        const Vec3 at = (box->lo + box->hi) * 0.5f;
        around(at, 0.5f * (box->hi[0] - box->lo[0]) + wide, 0.5f * (box->hi[1] - box->lo[1]) + wide, [&](uint32_t cell, float x, float y) {
            const float ground = TerrainHeightAt(p, x, y);
            float away = kFar;
            for (const float part : {0.25f, 0.5f, 0.75f, 1.0f}) away = std::min(away, DistanceTo(o, *frame, {x, y, ground + part * tall}));
            mark(cell, away);
        });
    }
    std::vector<uint32_t> goal;
    for (const auto& t : p.triggers) {
        const auto frame = EntityFrame(p, t.id);
        if (!frame || t.kind == TriggerKind::SpawnPoint) continue;
        const bool kill = t.kind == TriggerKind::KillZone;
        const float more = kill ? wide : 0;
        const Box box = BoundsOf(p, t);
        const Footprint seen(*frame, t.half_extents);
        around(frame->pos, 0.5f * (box.hi[0] - box.lo[0]) + more, 0.5f * (box.hi[1] - box.lo[1]) + more, [&](uint32_t cell, float x, float y) {
            const float away = seen.DistanceTo(x, y);
            if (!kill) {
                if (away < 0.5f * m.size_) goal.push_back(cell);
                return;
            }
            const float ground = TerrainHeightAt(p, x, y);
            if (ground + tall > box.lo[2] && ground < box.hi[2]) mark(cell, away);
        });
    }
    std::erase_if(goal, [&](uint32_t cell) { return m.cells_[cell] == Cell::Blocked; });
    if (goal.empty()) return nullptr;
    m.Spread(std::move(goal));
    return m.Distance(SpawnPose(p).pos) ? map : nullptr;
}

// Dijkstra from the goal. Sixteen directions, so that a slanted way is at most 3 % too long.
void WayMap::Spread(std::vector<uint32_t> goal) {
    struct Step { int x, y; float length; };
    static const auto kSteps = [] {
        std::array<Step, 16> all{};
        size_t n = 0;
        for (int x = -2; x <= 2; ++x) {
            for (int y = -2; y <= 2; ++y) {
                const int a = std::abs(x), b = std::abs(y);
                if ((a <= 1 && b <= 1 && a + b > 0) || a + b == 3) all[n++] = {x, y, std::hypot(static_cast<float>(x), static_cast<float>(y))};
            }
        }
        return all;
    }();
    distance_.assign(cells_.size(), kFar);
    using Entry = std::pair<float, uint32_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    for (const uint32_t cell : goal) {
        distance_[cell] = 0;
        open.push({0.0f, cell});
    }
    while (!open.empty()) {
        const auto [so_far, cell] = open.top();
        open.pop();
        if (so_far > distance_[cell]) continue;
        const int x = static_cast<int>(cell % width_), y = static_cast<int>(cell / width_);
        const auto at = [&](int dx, int dy) -> std::optional<uint32_t> {
            const int nx = x + dx, ny = y + dy;
            if (nx < 0 || ny < 0 || nx >= static_cast<int>(width_) || ny >= static_cast<int>(height_)) return std::nullopt;
            return static_cast<uint32_t>(ny) * width_ + static_cast<uint32_t>(nx);
        };
        const auto blocked = [&](int dx, int dy) { const auto i = at(dx, dy); return !i || cells_[*i] == Cell::Blocked; };
        for (const Step& s : kSteps) {
            const auto next = at(s.x, s.y);
            if (!next || cells_[*next] == Cell::Blocked) continue;
            // A way close to a wall only leads away from it: the robot does not fit along there.
            if (cells_[cell] == Cell::Near && cells_[*next] == Cell::Free) continue;
            if (std::abs(s.x) + std::abs(s.y) == 3) {  // like a knight: over the two cells between
                const int hx = s.x / 2, hy = s.y / 2;
                if (blocked(hx, hy) || blocked(s.x - hx, s.y - hy)) continue;
            }
            const float then = so_far + s.length * size_;
            if (then >= distance_[*next]) continue;
            distance_[*next] = then;
            open.push({then, *next});
        }
    }
}

std::optional<float> WayMap::Distance(const Vec3& at) const {
    // Smooth between the middles of the four cells around it, without those that are blocked.
    const float x = at[0] / size_ + 0.5f * static_cast<float>(width_) - 0.5f, y = at[1] / size_ + 0.5f * static_cast<float>(height_) - 0.5f;
    if (!std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
    const float fx = x - std::floor(x), fy = y - std::floor(y);
    float sum = 0, weight = 0;
    for (const int i : {0, 1, 2, 3}) {
        const float cx = std::floor(x) + static_cast<float>(i & 1), cy = std::floor(y) + static_cast<float>(i >> 1);
        if (cx < 0 || cy < 0 || cx >= static_cast<float>(width_) || cy >= static_cast<float>(height_)) continue;
        const float d = distance_[static_cast<size_t>(cy) * width_ + static_cast<size_t>(cx)];
        if (!std::isfinite(d)) continue;
        const float w = (i & 1 ? fx : 1 - fx) * (i >> 1 ? fy : 1 - fy) + 1e-6f;
        sum += w * d;
        weight += w;
    }
    return weight > 0 ? std::optional(sum / weight) : std::nullopt;
}

}  // namespace boron::core
