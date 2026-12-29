#include "core/components/sensors/sensors.h"

#include "core/text.h"

#include <algorithm>
#include <cmath>

// Where one chosen thing is: its direction and distance. Nothing blocks its view.
namespace boron::core {

std::optional<EntityRef> TargetOf(const ProjectData& p, const SensorMount& s) {
    if (!SpecOf(s.kind).follows || s.target_id.empty() || IsHidden(p, s.target_id)) return std::nullopt;
    const auto ref = FindEntity(p, s.target_id);
    return ref && (ref->kind == EntityKind::Obstacle || ref->kind == EntityKind::Trigger) ? ref : std::nullopt;
}

bool FollowsNext(const SensorMount& s) { return SpecOf(s.kind).follows && s.target_id == kNextObject; }

bool HasTarget(const ProjectData& p, const SensorMount& s) {
    if (!FollowsNext(s)) return TargetOf(p, s).has_value();
    return std::any_of(p.obstacles.begin(), p.obstacles.end(), [&](const auto& o) { return o.mass > 0 && !IsHidden(p, o.id); });
}

SensorReading TrackerReading(const SensorMount& s, const Rigid& at, const std::optional<Vec3>& target) {
    SensorReading out;
    out.origin = at.pos;
    out.nearest = s.max_range;
    auto& ray = out.rays.emplace_back();
    ray.dir = at.rot * Vec3{1, 0, 0};
    ray.distance = s.max_range;
    if (!target) return out;
    const Vec3 way = *target - at.pos;
    const float distance = Length(way);
    const Vec3 dir = distance > 1e-6f ? way * (1 / distance) : ray.dir;
    const float angle = std::acos(std::clamp(Dot(dir, ray.dir), -1.0f, 1.0f));
    ray.dir = dir;
    if (distance < s.min_range || distance > s.max_range || angle > 0.5f * std::clamp(s.fov_deg, 0.0f, 360.0f) * kDegToRad + 1e-3f) return out;
    ray.hit = true;
    ray.distance = out.nearest = distance;
    out.toward = Transposed(at.rot) * dir;
    return out;
}

namespace sensors {

namespace {

void Usual(const ProjectData& p, SensorMount& s) {
    s.num_rays = 1;
    s.fov_deg = 360;
    // What the robot can move is the most likely thing to follow.
    const auto moves = std::find_if(p.obstacles.begin(), p.obstacles.end(), [&](const auto& o) { return o.mass > 0 && !IsHidden(p, o.id); });
    if (moves != p.obstacles.end()) s.target_id = moves->id;
}

void Write(const SensorMount& s, const SensorReading& reading, std::span<float> out) {
    for (size_t i = 0; i < 3; ++i) out[i] = reading.toward[i];
    out[3] = reading.rays.empty() ? 1.0f : reading.nearest / RangeOf(s);
}

std::string Meaning(const ProjectData& p, const SensorMount& s) {
    const auto target = TargetOf(p, s);
    const std::string what = target ? EntityName(p, *target) : FollowsNext(s) ? "the nearest object that is not at its goal yet" : "its target";
    return "Direction to " + what + ", length 1, seen from the sensor: x ahead, y left, z up. Then the distance divided by max_range. 0, 0, 0, 1 while it is not seen";
}

// It follows any object or trigger of the scene.
std::vector<Setting> Settings(const ProjectData& p, SensorMount& s) {
    Choice target{.names = {Word("field.none")}, .ids = {""}};
    if (std::any_of(p.obstacles.begin(), p.obstacles.end(), [](const auto& o) { return o.mass > 0; }) || FollowsNext(s)) target.Add(Word("sensor.next_object"), std::string(kNextObject));
    for (const auto& o : p.obstacles) target.Add(o.name, o.id);
    for (const auto& t : p.triggers) target.Add(t.name, t.id);
    target.now = target.IndexOf(s.target_id);
    target.set = [&s, ids = target.ids](int i) { s.target_id = ids[static_cast<size_t>(i)]; };
    return {{.name = "field.follows", .value = std::move(target)}, ViewSetting(s, 360)};
}

}  // namespace

constinit const SensorSpec kTracker = {
    .kind = SensorKind::ObjectTracker,
    .saved = "ObjectTracker",
    .new_name = "Object_Tracker",
    .name = "kind.tracker.name",
    .a = "kind.tracker.a",
    .follows = true,
    .usual = Usual,
    .settings = Settings,
    .rays = [](const SensorMount&) -> std::vector<Vec3> { return {{1, 0, 0}}; },
    .shape = [](const SensorMount&) -> std::vector<int> { return {4}; },
    .write = Write,
    .meaning = Meaning,
};

}  // namespace sensors

}  // namespace boron::core
