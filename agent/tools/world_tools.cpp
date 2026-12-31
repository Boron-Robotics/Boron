#include "agent/tools/areas.h"
#include "agent/tools/things.h"
#include "core/components/trigger_kinds.h"
#include "core/components/sensor_kinds.h"
#include "core/components/shapes.h"
#include "core/numbers.h"
#include "core/placing.h"
#include "core/settings/setting.h"
#include "core/surroundings.h"
#include "core/terrain/ground.h"
#include "core/text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>

// Measuring the world, for whoever cannot see it.
namespace boron::agent {

namespace {

using core::EntityKind;
using core::Say;
using core::Vec3;
using core::Word;
using core::operator+;
using core::operator-;
using core::operator*;

// Millimetres are exact enough, and shorter to read.
float Rounded(float v) {
    const float r = std::round(v * 1000) / 1000;
    return r == 0 ? 0 : r;  // not -0
}
std::string Metres(float v) { return core::FormatNumber(Rounded(v)) + " m"; }
std::string Point(const Vec3& v) { return core::PointText({Rounded(v[0]), Rounded(v[1]), Rounded(v[2])}); }
std::string Degrees(float v) { return core::FormatNumber(std::round(v)) + " deg"; }

const char* NameOfDirection(core::Direction d) {
    switch (d) {
        case core::Direction::Forward: return Word("mount.forward");
        case core::Direction::Left: return Word("mount.left");
        case core::Direction::Up: return Word("mount.up");
        case core::Direction::Back: return Word("mount.back");
        case core::Direction::Right: return Word("mount.right");
        case core::Direction::Down: break;
    }
    return Word("mount.down");
}
constexpr std::array kDirections = {core::Direction::Forward, core::Direction::Back, core::Direction::Left, core::Direction::Right, core::Direction::Up, core::Direction::Down};
std::vector<std::string> DirectionNames() {
    std::vector<std::string> out;
    for (const auto d : kDirections) out.push_back(NameOfDirection(d));
    return out;
}

// "Forward", or "between Forward and Up" for what points somewhere in between. Seen from the robot.
std::string DirectionText(const Vec3& dir) {
    constexpr float kStraight = 0.996f;  // within 5 degrees
    std::vector<std::pair<float, core::Direction>> near;
    for (const auto d : kDirections) near.push_back({core::Dot(dir, core::VectorOf(d)), d});
    std::sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    if (near[0].first > kStraight) return NameOfDirection(near[0].second);
    return Say("ai_tool.world.between", {{"a", NameOfDirection(near[0].second)}, {"b", NameOfDirection(near[1].second)}});
}

core::Mat3 RobotTurn(const core::ProjectData& p) { return core::MatFromEulerDeg(p.robot_pose.rot_deg); }

// The box of one shape, seen from its own thing.
struct OwnBox {
    Vec3 middle, half;
};
std::optional<OwnBox> OwnBoxOf(const core::ProjectData& p, std::string_view id) {
    const auto of = [](const auto& e) {
        OwnBox out{e.proxy_center, core::HalfBoxOf(e.shape, e.half_extents)};
        for (size_t i = 0; i < 3; ++i) out.middle[i] *= e.transform.scale[i], out.half[i] = std::abs(out.half[i] * e.transform.scale[i]);
        return out;
    };
    const auto ref = core::FindEntity(p, id);
    if (ref->kind == EntityKind::Part) return of(p.parts[ref->index]);
    if (ref->kind == EntityKind::Obstacle) return of(p.obstacles[ref->index]);
    if (ref->kind == EntityKind::Trigger) return OwnBox{{0, 0, 0}, p.triggers[ref->index].half_extents};
    return std::nullopt;
}

Vec3 MiddleOf(const core::ProjectData& p, std::string_view id) {
    const auto frame = core::EntityFrame(p, id);
    if (const auto box = OwnBoxOf(p, id); box && frame) return frame->Apply(box->middle);
    if (const auto box = core::BoundsOf(p, id)) return (box->lo + box->hi) * 0.5f;
    return frame ? frame->pos : Vec3{0, 0, 0};
}

bool IsMount(const core::ProjectData& p, std::string_view id) { return core::FindEntity(p, id)->kind >= EntityKind::Engine; }

// Everything with a shape, parts included.
std::vector<std::string> Shapes(const core::ProjectData& p) {
    std::vector<std::string> out;
    for (const auto& o : p.obstacles) if (!core::IsHidden(p, o.id)) out.push_back(o.id);
    for (const auto& part : p.parts) if (!core::IsHidden(p, part.id)) out.push_back(part.id);
    return out;
}
std::vector<std::string> ShapesOf(const core::ProjectData& p, std::string_view id) {
    auto out = Shapes(p);
    std::erase_if(out, [&](const auto& s) { return !core::IsWithin(p, s, id); });
    return out;
}

// The smallest gap between two things with everything on them.
std::optional<float> GapBetween(const core::Surroundings& world, const std::vector<std::string>& a, const std::vector<std::string>& b, float reach) {
    std::optional<float> out;
    for (const auto& x : a) for (const auto& y : b) if (const auto gap = world.Gap(x, y, out.value_or(reach))) out = *gap;
    return out;
}

// ---- The tools ----

std::string SidesText(const core::ProjectData& p, const std::string& id, const OwnBox& box) {
    const core::Mat3 to_robot = core::Transposed(RobotTurn(p)) * core::EntityFrame(p, id)->rot;
    std::string out = Say("ai_tool.world.sides", {{"name", NameOf(p, id)}});
    for (const auto side : kDirections) {
        const Vec3 dir = core::VectorOf(side);
        Vec3 at = box.middle;
        for (size_t i = 0; i < 3; ++i) at[i] += dir[i] * box.half[i];
        out += "\n- " + Say("ai_tool.world.side", {{"position", Point(at)}, {"direction", DirectionText(to_robot * dir)}});
    }
    return out;
}

ToolResult Measure(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    const Found item = FindThing(p, in.Text("item"));
    if (!item) return Failed(item.why);
    const std::string name = NameOf(p, item.id);

    if (in.Has("to")) {
        const Found to = FindThing(p, in.Text("to"));
        if (!to) return Failed(to.why);
        const std::string other = NameOf(p, to.id);
        const Vec3 way = MiddleOf(p, to.id) - MiddleOf(p, item.id);
        std::string out = Say("ai_tool.world.apart", {{"from", name}, {"to", other}, {"distance", Metres(core::Length(way))}, {"way", Point(way)}});
        const auto a = ShapesOf(p, item.id), b = ShapesOf(p, to.id);
        if (a.empty() || b.empty() || core::IsWithin(p, item.id, to.id) || core::IsWithin(p, to.id, item.id)) return Answer(out);
        std::string err;
        const auto world = core::Surroundings::Create(p, err);
        if (!world) return Failed(err);
        if (const auto gap = GapBetween(*world, a, b, 1e4f)) {
            out += "\n" + (*gap < -0.0005f ? Say("ai_tool.world.overlap", {{"depth", Metres(-*gap)}}) : *gap < 0.0005f ? std::string(Word("ai_tool.world.touch")) : Say("ai_tool.world.gap", {{"gap", Metres(*gap)}}));
        }
        return Answer(out);
    }

    std::string out = "# " + name;
    const auto line = [&](const char* label, const std::string& value) { out += "\n- " + std::string(label) + ": " + value; };
    line(Word("ai_tool.world.middle"), Point(MiddleOf(p, item.id)) + " m");
    if (IsMount(p, item.id)) {
        line(Word("field.point_along"), DirectionText(core::PointsAlong(p, item.id)));
        return Answer(out);
    }
    if (const auto box = core::BoundsOf(p, item.id)) line(Word("ai_tool.world.reaches"), Say("ai_tool.world.from_to", {{"from", Point(box->lo)}, {"to", Point(box->hi)}}));
    if (item.id == core::kRobotId) {
        float mass = 0;
        Vec3 middle{0, 0, 0};
        for (const auto& part : p.parts) {
            if (core::IsHidden(p, part.id)) continue;
            mass += part.mass;
            middle = middle + MiddleOf(p, part.id) * part.mass;
        }
        if (mass > 0) {
            line(Word("field.mass"), core::FormatNumber(Rounded(mass)) + " kg");
            line(Word("ai_tool.world.mass_middle"), Point(middle * (1 / mass)) + " m");
        }
        return Answer(out);
    }
    const auto ref = core::FindEntity(p, item.id);
    const auto box = OwnBoxOf(p, item.id);
    if (!box) return Answer(out);
    line(Word("ai_tool.scene.size"), Point(box->half * 2) + " m");
    if (ref->kind == EntityKind::Trigger) return Answer(out);
    out += "\n\n" + SidesText(p, item.id, *box);
    std::string on;
    for (const auto& id : core::MountsWithin(p, item.id)) {
        const auto* part = core::OwningPart(p, id);
        if (!part || part->id != item.id) continue;
        const Vec3 where = core::EntityFrame(p, item.id)->ApplyInverse(core::EntityFrame(p, id)->pos);
        on += "\n- " + Say("ai_tool.world.mounted", {{"name", NameOf(p, id)}, {"kind", KindOf(p, id)}, {"position", Point(where)}, {"direction", DirectionText(core::PointsAlong(p, id))}});
    }
    if (!on.empty()) out += "\n\n" + std::string(Word("ai_tool.world.already")) + on;
    if (ref->kind == EntityKind::Part ? !p.parts[ref->index].glb_relpath.empty() : !p.obstacles[ref->index].glb_relpath.empty()) out += "\n\n" + std::string(Word("ai_tool.world.model"));
    return Answer(out);
}

ToolResult Ground(const Workplace& at, const Inputs& in) {
    const float x = *in.Number("x"), y = *in.Number("y");
    const core::GroundView ground(at.project);
    std::string out = Say("ai_tool.world.height", {{"height", Metres(core::TerrainHeightAt(at.project, x, y))}});
    if (!ground) return Answer(out);
    if (!ground.Contains({x, y})) return Failed(Say("ai_tool.world.off_map", {{"x", Metres(ground.LengthX() * 0.5f)}, {"y", Metres(ground.LengthY() * 0.5f)}}));
    return Answer(out + " " + Say("ai_tool.world.slope", {{"slope", Degrees(ground.SlopeAt({x, y}))}}));
}

std::string ThingName(const core::ProjectData& p, const std::string& id) { return id.empty() ? Word("ai_tool.world.the_ground") : NameOf(p, id); }

// What a sensor with beams finds, without its noise.
ToolResult SensorView(const core::ProjectData& p, const core::Surroundings& world, const core::SensorMount& sensor) {
    const auto frame = *core::EntityFrame(p, sensor.id);
    const auto* own = core::OwningPart(p, sensor.id);
    const std::set<std::string> ignored = own ? std::set{own->id} : std::set<std::string>{};
    const auto rays = core::SensorRays(sensor);
    struct Seen {
        float nearest = std::numeric_limits<float>::max();
        size_t rays = 0;
    };
    std::map<std::string, Seen> all;
    for (const auto& ray : rays) {
        const float stretch = core::StretchOf(sensor, ray[0]);
        if (!(stretch > 0)) continue;
        const auto hit = world.Look(frame.pos, frame.rot * ray, sensor.max_range * stretch, ignored, sensor.geomgroup_mask);
        if (!hit) continue;
        const float distance = hit->distance / stretch;
        if (distance < sensor.min_range) continue;
        auto& seen = all[hit->id];
        seen.nearest = std::min(seen.nearest, distance);
        ++seen.rays;
    }
    const std::string name = NameOf(p, sensor.id);
    if (all.empty()) return Answer(Say("ai_tool.world.sees_nothing", {{"name", name}, {"range", Metres(sensor.max_range)}}));
    std::vector<std::pair<std::string, Seen>> near(all.begin(), all.end());
    std::sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.second.nearest < b.second.nearest; });
    std::string out = Say("ai_tool.world.sees", {{"name", name}, {"rays", rays.size()}});
    for (const auto& [id, seen] : near) out += "\n- " + Say("ai_tool.world.seen", {{"name", ThingName(p, id)}, {"distance", Metres(seen.nearest)}, {"rays", seen.rays}});
    return Answer(out);
}

// Where to look or measure from: a thing or a position.
struct Start {
    std::string id;  // empty = only a position
    Vec3 at{0, 0, 0};
    std::string why;
};
Start StartOf(const core::ProjectData& p, const Inputs& in) {
    if (in.Has("item") == in.Has("position")) return {.why = Word("ai_tool.world.one_start")};
    if (in.Has("position")) return {.at = *in.Point("position")};
    const Found item = FindThing(p, in.Text("item"));
    if (!item) return {.why = item.why};
    return {.id = item.id, .at = MiddleOf(p, item.id)};
}

ToolResult Look(const Workplace& at, const Inputs& in) {
    constexpr float kReach = 1000;
    auto& p = at.project;
    const Start start = StartOf(p, in);
    if (!start.why.empty()) return Failed(start.why);
    std::string err;
    const auto world = core::Surroundings::Create(p, err);
    if (!world) return Failed(err);
    const auto ref = start.id.empty() ? std::nullopt : core::FindEntity(p, start.id);
    if (ref && ref->kind == EntityKind::Sensor && !in.Has("along") && !core::SensorRays(p.sensors[ref->index]).empty() && !core::SpecOf(p.sensors[ref->index].kind).follows) return SensorView(p, *world, p.sensors[ref->index]);

    std::set<std::string> ignored;
    if (ref && ref->kind >= EntityKind::Engine) {
        if (const auto* own = core::OwningPart(p, start.id)) ignored.insert(own->id);
    } else if (ref) {
        for (const auto& id : ShapesOf(p, start.id)) ignored.insert(id);
    }
    std::vector<core::Direction> ways(kDirections.begin(), kDirections.end());
    if (in.Has("along")) std::erase_if(ways, [&](auto d) { return in.Text("along") != NameOfDirection(d); });
    std::string out = Word("ai_tool.world.around");
    for (const auto way : ways) {
        const auto hit = world->Look(start.at, RobotTurn(p) * core::VectorOf(way), kReach, ignored);
        out += "\n- " + std::string(NameOfDirection(way)) + ": " + (hit ? Say("ai_tool.world.in", {{"name", ThingName(p, hit->id)}, {"distance", Metres(hit->distance)}}) : std::string(Word("ai_tool.world.nothing")));
    }
    return Answer(out);
}

ToolResult Near(const Workplace& at, const Inputs& in) {
    constexpr size_t kMost = 20;
    auto& p = at.project;
    const Start start = StartOf(p, in);
    if (!start.why.empty()) return Failed(start.why);
    struct Item {
        std::string id;
        float distance;
        Vec3 way;
    };
    std::vector<Item> items;
    const bool from_robot = !start.id.empty() && core::InRobot(p, start.id);
    const auto add = [&](const std::string& id) {
        if (core::IsHidden(p, id) || (!start.id.empty() && (core::IsWithin(p, id, start.id) || core::IsWithin(p, start.id, id)))) return;
        const Vec3 way = MiddleOf(p, id) - start.at;
        items.push_back({id, core::Length(way), way});
    };
    for (const auto& o : p.obstacles) add(o.id);
    for (const auto& t : p.triggers) add(t.id);
    if (from_robot) for (const auto& part : p.parts) add(part.id);  // from outside it is one thing
    else if (!p.parts.empty()) add(core::kRobotId);
    std::sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.distance < b.distance; });
    const float within = in.Number("within").value_or(std::numeric_limits<float>::max());
    std::erase_if(items, [&](const auto& i) { return i.distance > within; });
    if (items.empty()) return Answer(Word("ai_tool.world.nothing_near"));
    std::string out = Word("ai_tool.world.nearest");
    for (size_t i = 0; i < std::min(items.size(), kMost); ++i) {
        out += "\n- " + Say("ai_tool.world.near", {{"name", NameOf(p, items[i].id)}, {"kind", KindOf(p, items[i].id)}, {"distance", Metres(items[i].distance)}, {"way", Point(items[i].way)}});
    }
    if (items.size() > kMost) out += "\n" + Say("ai_tool.world.and_more", {{"count", items.size() - kMost}});
    return Answer(out);
}

ToolResult Check(const Workplace& at, const Inputs&) {
    constexpr float kMatters = 0.01f, kFloats = 0.05f;  // m
    constexpr size_t kMost = 30;
    auto& p = at.project;
    std::string err;
    const auto world = core::Surroundings::Create(p, err);
    if (!world) return Failed(err);
    std::vector<std::string> notes;
    const auto shapes = Shapes(p);
    const bool spawns = core::HasVisibleTrigger(p, core::TriggerKind::SpawnPoint);

    for (const auto& t : p.triggers) {
        if (core::IsHidden(p, t.id)) continue;
        const Vec3 middle = MiddleOf(p, t.id);
        const float below = core::TerrainHeightAt(p, middle[0], middle[1]) - middle[2];
        if (below > kMatters) notes.push_back(Say("ai_tool.world.trigger_below", {{"name", NameOf(p, t.id)}, {"depth", Metres(below)}}));
    }
    for (const auto& o : p.obstacles) {
        if (core::IsHidden(p, o.id)) continue;
        const std::string name = NameOf(p, o.id);
        std::optional<float> nearest;
        for (const auto& other : shapes) {
            if (other == o.id) continue;
            const auto gap = world->Gap(o.id, other, nearest.value_or(kFloats));
            if (!gap) continue;
            nearest = std::min(*gap, nearest.value_or(*gap));
            // Fixed things may be built into each other. Loose ones are thrown out when it starts.
            const auto ref = core::FindEntity(p, other);
            const bool part = ref->kind == EntityKind::Part, loose = !part && p.obstacles[ref->index].mass > 0;
            const bool said = loose && other < o.id;
            const bool one_piece = !part && !loose && core::IsWithin(p, other, o.id);
            const bool elsewhere = part && spawns;  // the robot starts there, not where it is built
            if (o.mass > 0 && *gap < -kMatters && !said && !one_piece && !elsewhere) notes.push_back(Say("ai_tool.world.stuck", {{"name", name}, {"other", NameOf(p, other)}, {"depth", Metres(-*gap)}}));
        }
        // Heights, as the ground is no shape that a gap can be measured to.
        const auto box = OwnBoxOf(p, o.id);
        const auto frame = *core::EntityFrame(p, o.id);
        float lowest = std::numeric_limits<float>::max(), highest = -lowest;  // above the ground
        for (int corner = 0; corner < 8; ++corner) {
            Vec3 v = box->middle;
            for (size_t i = 0; i < 3; ++i) v[i] += corner >> i & 1 ? box->half[i] : -box->half[i];
            v = frame.Apply(v);
            const float above = v[2] - core::TerrainHeightAt(p, v[0], v[1]);
            lowest = std::min(lowest, above);
            highest = std::max(highest, above);
        }
        if (highest < 0) notes.push_back(Say("ai_tool.world.buried", {{"name", name}}));
        else if (o.mass > 0 && lowest < -kFloats) notes.push_back(Say("ai_tool.world.in_ground", {{"name", name}, {"depth", Metres(-lowest)}}));
        else if (lowest > kFloats && !nearest) notes.push_back(o.mass > 0 ? Say("ai_tool.world.falls", {{"name", name}, {"height", Metres(lowest)}}) : Say("ai_tool.world.floats", {{"name", name}, {"height", Metres(lowest)}}));
    }
    size_t parts = 0;
    for (const auto& part : p.parts) parts += !core::IsHidden(p, part.id);
    if (parts > 1) {
        // Wheels and fins often sit a little beside the body.
        const auto robot = core::BoundsOf(p, core::kRobotId);
        const float beside = std::max(kMatters, 0.05f * core::Length(robot->hi - robot->lo));
        for (const auto& part : p.parts) {
            if (core::IsHidden(p, part.id)) continue;
            std::optional<float> nearest;
            for (const auto& other : p.parts) {
                if (other.id == part.id || nearest.value_or(1) <= 0) continue;
                if (const auto gap = world->Gap(part.id, other.id, nearest.value_or(1e4f))) nearest = *gap;
            }
            if (nearest && *nearest > beside) notes.push_back(Say("ai_tool.world.loose_part", {{"name", NameOf(p, part.id)}, {"gap", Metres(*nearest)}}));
        }
    }
    if (notes.empty()) return Answer(Word("ai_tool.world.fine"));
    std::string out = Word("ai_tool.world.notes");
    for (size_t i = 0; i < std::min(notes.size(), kMost); ++i) out += "\n- " + notes[i];
    if (notes.size() > kMost) out += "\n" + Say("ai_tool.world.and_more", {{"count", notes.size() - kMost}});
    return Answer(out);
}

// ---- The list ----

constexpr ToolInput kPosition{"position", "ai_tool.input.world_position", InputKind::Point, false};
constexpr ToolInput kMaybeItem{"item", "ai_tool.input.item", InputKind::Text, false};

constexpr ToolInput kMeasure[] = {{"item", "ai_tool.input.item"}, {"to", "ai_tool.input.measure_to", InputKind::Text, false}};
constexpr ToolInput kGround[] = {{"x", "ai_tool.input.x", InputKind::Number}, {"y", "ai_tool.input.y", InputKind::Number}};
constexpr ToolInput kLook[] = {kMaybeItem, kPosition, {"along", "ai_tool.input.look_along", InputKind::Text, false, DirectionNames}};
constexpr ToolInput kNear[] = {kMaybeItem, kPosition, {"within", "ai_tool.input.within", InputKind::Number, false}};

constexpr Tool kTools[] = {
    {ToolArea::World, "measure", "ai_tool.about.world_measure", kMeasure, false, Measure},
    {ToolArea::World, "ground", "ai_tool.about.world_ground", kGround, false, Ground},
    {ToolArea::World, "look", "ai_tool.about.world_look", kLook, false, Look},
    {ToolArea::World, "near", "ai_tool.about.world_near", kNear, false, Near},
    {ToolArea::World, "check", "ai_tool.about.world_check", {}, false, Check},
};

}  // namespace

std::span<const Tool> WorldTools() { return kTools; }

}  // namespace boron::agent
