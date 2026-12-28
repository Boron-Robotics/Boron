#include "core/terrain/landscape.h"

#include "core/scene_ops.h"
#include "core/terrain/landscapes/landscapes.h"
#include "core/terrain/noise.h"

namespace boron::core {

namespace {

constexpr const LandscapeSpec* kAll[] = {&kFlatLand, &kMeadowLand, &kDesertLand, &kRockyLand, &kMountainsLand, &kMoonLand};
constexpr float kUsualPoints = 256;  // along the longer side: shows the shapes, and costs next to nothing in training

// Not less than a landscape can show.
float RobotLength(const ProjectData& p) {
    const auto box = BoundsOf(p, kRobotId);
    const GroundSize size = SizeOfGround(p);
    return std::max(box ? std::max(box->hi[0] - box->lo[0], box->hi[1] - box->lo[1]) : 0.0f, 2 * std::max(size.x, size.y) / kUsualPoints);
}

// 1 inside, falling to 0 at `fade` away from it.
float WeightAt(const LevelArea& area, const Vec2& at, float fade) {
    const float dx = std::max({area.lo.x - at.x, at.x - area.hi.x, 0.0f}), dy = std::max({area.lo.y - at.y, at.y - area.hi.y, 0.0f});
    return Ease(1 - std::hypot(dx, dy) / fade);
}

void MakeOneOfTouching(std::vector<LevelArea>& areas) {
    for (size_t i = 0; i < areas.size(); ++i) {
        for (size_t k = i + 1; k < areas.size(); ++k) {
            LevelArea &a = areas[i], &b = areas[k];
            if (a.lo.x > b.hi.x || b.lo.x > a.hi.x || a.lo.y > b.hi.y || b.lo.y > a.hi.y) continue;
            a = {{std::min(a.lo.x, b.lo.x), std::min(a.lo.y, b.lo.y)}, {std::max(a.hi.x, b.hi.x), std::max(a.hi.y, b.hi.y)}};
            areas.erase(areas.begin() + static_cast<std::ptrdiff_t>(k));
            k = i;  // the larger one may touch others now
        }
    }
}

}  // namespace

const LandscapeSpec& SpecOf(LandscapeKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const LandscapeSpec* const> AllLandscapeSpecs() { return kAll; }

std::vector<LevelArea> LevelAreas(const ProjectData& p) {
    std::vector<LevelArea> out;
    const GroundView ground(p);
    const float robot = RobotLength(p);
    const auto box = BoundsOf(p, kRobotId);
    const float tall = box ? box->hi[2] - box->lo[2] : 2;
    const auto add = [&](const Vec3& lo, const Vec3& hi, float reach) {
        if (lo[2] - ground.HeightAt(0.5f * (lo[0] + hi[0]), 0.5f * (lo[1] + hi[1])) > reach) return;  // up in the air
        out.push_back({{lo[0] - robot, lo[1] - robot}, {hi[0] + robot, hi[1] + robot}});
    };
    for (const auto& t : p.triggers) {
        if (t.kind == TriggerKind::KillZone) continue;
        const Vec3 at = EntityFrame(p, t.id)->pos;
        add(at - t.half_extents, at + t.half_extents, tall);
    }
    for (const auto& o : p.obstacles) {
        const auto of = BoundsOf(p, o.id);
        // Narrow ones, such as trees, stand on a slope as well.
        if (of && o.mass <= 0 && std::max(of->hi[0] - of->lo[0], of->hi[1] - of->lo[1]) > robot) add(of->lo, of->hi, 0.05f);
    }
    MakeOneOfTouching(out);
    return out;
}

void ApplyLandscape(ProjectData& p, LandscapeKind kind, std::span<const LevelArea> also) {
    const Standing standing(p, Standing::Floating::Follows);
    std::vector<LevelArea> areas = LevelAreas(p);
    areas.insert(areas.begin(), also.begin(), also.end());
    MakeOneOfTouching(areas);

    GroundSize size = SizeOfGround(p);
    if (kind != LandscapeKind::Flat) {
        // Finer in halves, so that the points it has stay where they are.
        while (std::max(size.x, size.y) / size.cell < 0.75f * kUsualPoints && 0.5f * size.cell >= kFinestGround) size.cell *= 0.5f;
        size = PossibleSize(size);
        p.terrain_width = static_cast<uint32_t>(size.PointsX());
        p.terrain_height = static_cast<uint32_t>(size.PointsY());
        p.terrain_cell_size = size.cell;
    }
    p.terrain_heights.assign(static_cast<size_t>(p.terrain_width) * p.terrain_height, 0.0f);
    p.landscape = kind;

    const LandscapeSpec& spec = SpecOf(kind);
    const LandscapeScale scale = {0.5f * std::min(size.x, size.y), RobotLength(p), size.cell};
    const auto middle_height = [&](const LevelArea& area) {
        constexpr int kSteps = 6;
        float sum = 0;
        for (int y = 0; y <= kSteps; ++y) for (int x = 0; x <= kSteps; ++x) {
            sum += spec.height({std::lerp(area.lo.x, area.hi.x, static_cast<float>(x) / kSteps), std::lerp(area.lo.y, area.hi.y, static_cast<float>(y) / kSteps)}, scale);
        }
        return sum / ((kSteps + 1) * (kSteps + 1));
    };
    std::vector<float> levels;
    for (const auto& area : areas) levels.push_back(middle_height(area));
    const float fade = std::max({3 * scale.robot, 6 * scale.cell, 0.1f * scale.half});
    const auto height_at = [&](const Vec2& at) {
        float z = spec.height(at, scale), sum = z, weights = 1;
        for (size_t i = 0; i < areas.size(); ++i) {
            const float w = WeightAt(areas[i], at, fade);
            if (w >= 1) return levels[i];
            sum += w / (1 - w) * levels[i];
            weights += w / (1 - w);
        }
        return sum / weights;
    };
    // The start stays at the height 0.
    const Vec3 start = SpawnPose(p).pos;
    const float zero = height_at({start[0], start[1]});
    const Ground ground(p);
    for (int y = 0; y < ground.height; ++y) for (int x = 0; x < ground.width; ++x) ground.At(x, y) = height_at({ground.XOf(x), ground.YOf(y)}) - zero;
    standing.Follow(p);
}

}  // namespace boron::core
