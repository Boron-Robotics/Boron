#include "core/terrain/ground.h"

#include "core/scene_ops.h"

namespace boron::core {

GroundView::GroundView(const ProjectData& p, std::span<const float> heights) {
    if (p.terrain_width < 2 || p.terrain_height < 2 || heights.size() != static_cast<size_t>(p.terrain_width) * p.terrain_height) return;
    width = static_cast<int>(p.terrain_width);
    height = static_cast<int>(p.terrain_height);
    cell = p.terrain_cell_size;
    z = heights.data();
}

float GroundView::HeightAt(float x, float y) const {
    if (!z) return 0;
    const float gx = std::clamp(x / cell + 0.5f * static_cast<float>(width - 1), 0.0f, static_cast<float>(width - 1));
    const float gy = std::clamp(y / cell + 0.5f * static_cast<float>(height - 1), 0.0f, static_cast<float>(height - 1));
    const int ix = std::min(static_cast<int>(gx), width - 2), iy = std::min(static_cast<int>(gy), height - 2);
    const float fx = gx - static_cast<float>(ix), fy = gy - static_cast<float>(iy);
    const float* row = z + Index(ix, iy);
    return std::lerp(std::lerp(row[0], row[1], fx), std::lerp(row[width], row[width + 1], fx), fy);
}

float GroundView::SlopeAt(const Vec2& at) const {
    const float half = 0.5f * cell;
    const float dx = HeightAt(at.x + half, at.y) - HeightAt(at.x - half, at.y), dy = HeightAt(at.x, at.y + half) - HeightAt(at.x, at.y - half);
    return std::atan(std::hypot(dx, dy) / cell) * kDegPerRad;
}

GroundArea AreaAround(const GroundView& g, const Vec2& from, const Vec2& to, float reach) {
    if (!g) return {};
    const auto first = [&](float v, int count) { return std::max(0, static_cast<int>(std::ceil(std::max(v / g.cell + 0.5f * static_cast<float>(count - 1), 0.0f)))); };
    const auto last = [&](float v, int count) { return static_cast<int>(std::floor(std::min(v / g.cell + 0.5f * static_cast<float>(count - 1), static_cast<float>(count - 1)))); };
    return {first(std::min(from.x, to.x) - reach, g.width), first(std::min(from.y, to.y) - reach, g.height),
            last(std::max(from.x, to.x) + reach, g.width), last(std::max(from.y, to.y) + reach, g.height)};
}

float TerrainHeightAt(const ProjectData& p, float x, float y) { return GroundView(p).HeightAt(x, y); }

int GroundSize::PointsX() const { return static_cast<int>(std::lround(x / cell)) + 1; }
int GroundSize::PointsY() const { return static_cast<int>(std::lround(y / cell)) + 1; }

GroundSize SizeOfGround(const ProjectData& p) {
    return {static_cast<float>(p.terrain_width - 1) * p.terrain_cell_size, static_cast<float>(p.terrain_height - 1) * p.terrain_cell_size, p.terrain_cell_size};
}

GroundSize PossibleSize(GroundSize s) {
    s.cell = std::max(s.cell, kFinestGround);
    s.x = std::max(s.x, s.cell);
    s.y = std::max(s.y, s.cell);
    if (const float fits = std::max(s.x, s.y) / static_cast<float>(kMostGroundPoints - 1); s.cell < fits) s.cell = std::ceil(fits * 1000) / 1000;
    return s;
}

void ResizeGround(ProjectData& p, const GroundSize& wanted) {
    const GroundSize size = PossibleSize(wanted);
    const Standing standing(p);
    ProjectData next;  // only its ground
    next.terrain_width = static_cast<uint32_t>(std::clamp(size.PointsX(), 2, kMostGroundPoints));
    next.terrain_height = static_cast<uint32_t>(std::clamp(size.PointsY(), 2, kMostGroundPoints));
    next.terrain_cell_size = size.cell;
    next.terrain_heights.resize(static_cast<size_t>(next.terrain_width) * next.terrain_height);
    const GroundView old(p);
    const Ground ground(next);
    for (int y = 0; y < ground.height; ++y) for (int x = 0; x < ground.width; ++x) ground.At(x, y) = old.HeightAt(ground.XOf(x), ground.YOf(y));
    p.terrain_width = next.terrain_width;
    p.terrain_height = next.terrain_height;
    p.terrain_cell_size = next.terrain_cell_size;
    p.terrain_heights = std::move(next.terrain_heights);
    standing.Follow(p);
}

std::optional<float> CellForRobot(const ProjectData& p) {
    const auto box = BoundsOf(p, kRobotId);
    if (!box) return std::nullopt;
    const float eighth = std::max({box->hi[0] - box->lo[0], box->hi[1] - box->lo[1], box->hi[2] - box->lo[2]}) / 8;
    const GroundSize size = SizeOfGround(p);
    const float fits = std::max(size.x, size.y) / static_cast<float>(kManyGroundPoints - 1);
    float out = kFinestGround;
    for (const float step : {0.1f, 0.25f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f}) if (step <= eighth * 1.01f || out < fits) out = step;
    return out;
}

Standing::Standing(const ProjectData& p, Floating floating) {
    const GroundView ground(p);
    if (!ground) return;
    const auto add = [&](const std::string& id, const Box& box, bool rests) {
        Item item = {id, {box.lo[0], box.lo[1]}, {box.hi[0], box.hi[1]}, true, 0, 0};
        const float highest = GroundBelow(ground, item);
        item.rests = rests;
        item.ground = GroundBelow(ground, item);
        const float slack = std::max(0.02f, 0.05f * (box.hi[2] - box.lo[2]));
        if ((box.lo[2] > highest + slack && floating == Floating::Stays) || box.hi[2] < item.ground) return;
        item.z = EntityFrame(p, id)->pos[2];
        items_.push_back(std::move(item));
    };
    std::vector<Rigid> parts, obstacles;
    for (const auto& part : p.parts) parts.push_back(*EntityFrame(p, part.id));
    for (const auto& o : p.obstacles) obstacles.push_back(*EntityFrame(p, o.id));
    // What is attached to an object goes along with that object.
    const auto on_object = [&](std::string id) {
        for (id = ParentOf(p, id); !id.empty(); id = ParentOf(p, id)) {
            if (const auto ref = FindEntity(p, id); ref && ref->kind != EntityKind::Container) return true;
        }
        return false;
    };
    for (const auto& o : p.obstacles) if (!on_object(o.id)) if (const auto box = BoundsOf(p, o.id, parts, obstacles)) add(o.id, *box, o.mass > 0);
    for (const auto& t : p.triggers) {
        if (on_object(t.id)) continue;
        const Vec3 at = EntityFrame(p, t.id)->pos;
        add(t.id, {at - t.half_extents, at + t.half_extents}, false);
    }
    if (const auto box = BoundsOf(p, kRobotId, parts, obstacles)) add(kRobotId, *box, true);
}

float Standing::GroundBelow(const GroundView& ground, const Item& item) {
    float out = ground.HeightAt(0.5f * (item.lo.x + item.hi.x), 0.5f * (item.lo.y + item.hi.y));
    if (!item.rests) return out;
    constexpr int kSteps = 6;
    for (int y = 0; y <= kSteps; ++y) {
        for (int x = 0; x <= kSteps; ++x) {
            out = std::max(out, ground.HeightAt(std::lerp(item.lo.x, item.hi.x, static_cast<float>(x) / kSteps), std::lerp(item.lo.y, item.hi.y, static_cast<float>(y) / kSteps)));
        }
    }
    return out;
}

void Standing::Follow(ProjectData& p) const {
    const GroundView ground(p);
    for (const auto& item : items_) {
        auto frame = EntityFrame(p, item.id);
        if (!frame) continue;
        const float z = item.z + GroundBelow(ground, item) - item.ground;
        if (z == frame->pos[2]) continue;
        frame->pos[2] = z;
        SetEntityFrame(p, item.id, *frame);
    }
}

}  // namespace boron::core
