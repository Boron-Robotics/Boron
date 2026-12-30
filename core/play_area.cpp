#include "core/play_area.h"

#include <algorithm>

namespace boron::core {

namespace {
constexpr float kLeastRoom = 20;  // m around and above, also on a small map
constexpr float kBelow = 1;       // m under the lowest thing, as for EpisodeEnd::Fell

void Add(Box& box, const Vec3& lo, const Vec3& hi) {
    for (size_t i = 0; i < 3; ++i) {
        box.lo[i] = std::min(box.lo[i], lo[i]);
        box.hi[i] = std::max(box.hi[i], hi[i]);
    }
}
}  // namespace

Box PlayArea(const ProjectData& p) {
    const auto side = [&](uint32_t points) { return static_cast<float>(std::max(points, 2u) - 1) * p.terrain_cell_size; };
    const float x = side(p.terrain_width), y = side(p.terrain_height);
    Box box{{-x / 2, -y / 2, 0}, {x / 2, y / 2, 0}};
    if (!p.terrain_heights.empty()) {
        const auto [low, high] = std::minmax_element(p.terrain_heights.begin(), p.terrain_heights.end());
        box.lo[2] = *low;
        box.hi[2] = *high;
    }
    for (const auto& o : p.obstacles) {
        if (const auto bounds = BoundsOf(p, o.id)) Add(box, bounds->lo, bounds->hi);
    }
    for (const auto& t : p.triggers) {
        const Box zone = BoundsOf(p, t);
        Add(box, zone.lo, zone.hi);
    }
    const Vec3 start = SpawnPose(p).pos;
    Add(box, start, start);

    const float room = std::max(kLeastRoom, std::max(x, y) / 2);
    return {box.lo - Vec3{room, room, kBelow}, box.hi + Vec3{room, room, room}};
}

bool Contains(const Box& box, const Vec3& at) {
    for (size_t i = 0; i < 3; ++i) {
        if (at[i] < box.lo[i] || at[i] > box.hi[i]) return false;
    }
    return true;
}

}  // namespace boron::core
