#include "studio/components/sensors/looks.h"
#include "core/text.h"
#include "studio/amount.h"

#include <algorithm>
#include <vector>

namespace boron::studio::sensors {

namespace {

using namespace ui;
using core::Say;
using core::Word;

bool Rows(const Editor& ed, core::SensorMount& s) {
    bool c = false;
    const auto [columns, rows] = core::GridOf(s);
    uint32_t across = columns, down = rows;
    if (PropertyNumber("cols", Word("field.columns"), &across, {.min = 1, .max = core::kMaxGridSide})) s.num_rays = across, c = true;
    if (PropertyNumber("rows", Word("field.rows"), &down, {.min = 1, .max = core::kMaxGridSide})) s.rows = down, c = true;
    if (std::max(columns, rows) > kEditGridSide && ed.mode == StudioMode::Edit) {
        Paragraph(TextVariant::Label, TextTone::Disabled, Say("mount.fewer_rays", {{"shown", std::min(columns, kEditGridSide) * std::min(rows, kEditGridSide)}, {"count", columns * rows}}));
    }
    c |= ViewRow(s, 180);
    c |= PropertyNumber("fovup", Word("field.field_of_view_up"), &s.fov_up_deg, {.min = 1, .max = 180, .slider_min = 1, .slider_max = 180, .unit = "deg"});
    return c;
}

void Reading(const core::SensorMount& s, const core::SensorReading& now, size_t hits) {
    RaysHit(now, hits);
    std::vector<float> values;
    for (const auto& ray : now.rays) values.push_back(ray.hit ? ray.distance / s.max_range : 1.0f);
    Gap(tokens::SpaceXs);
    DepthImage("##depth", values, core::GridOf(s)[0], Amount(s.max_range, "m", 0));
}

// The frame of its picture, and of its blind zone.
void Guide(const Pen& pen, const SensorScene& scene) {
    const auto& [s, mount, seen] = scene;
    const glm::vec3 at = ToGlm(mount.pose.pos);
    const size_t columns = std::min(core::GridOf(s)[0], kEditGridSide), rows = seen.rays.size() / columns;
    const auto side = [&](size_t from, size_t to) {
        const glm::vec3 a = ToGlm(seen.rays[from].dir), b = ToGlm(seen.rays[to].dir);
        pen.Line(at + a * s.max_range, at + b * s.max_range, RimColor());
        if (s.min_range > 0) pen.Line(at + a * s.min_range, at + b * s.min_range, BlindColor());
    };
    for (const size_t r : {size_t{0}, rows - 1}) for (size_t c = 0; c + 1 < columns; ++c) side(r * columns + c, r * columns + c + 1);
    for (const size_t c : {size_t{0}, columns - 1}) for (size_t r = 0; r + 1 < rows; ++r) side(r * columns + c, (r + 1) * columns + c);
}

}  // namespace

constinit const SensorLook kDepthGrid = {
    .kind = core::SensorKind::DepthGrid,
    .icon = AssetIcon::DepthGrid,
    .asset = "Depth_Grid",
    .menu = "kind.depth_grid.name",
    .choice = "sensor_kind.depth_grid",
    .rows = Rows,
    .reading = Reading,
    .guide = Guide,
};

}  // namespace boron::studio::sensors
