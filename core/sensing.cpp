#include "core/sensing.h"

#include "core/mujoco_math.h"
#include "core/scene_ops.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace boron::core {

namespace {

constexpr size_t kThinRays = 5;       // that stand for a wide one
constexpr float kMostDelay = 2;       // s
constexpr float kGravity = 9.81f;     // m/s2 in one g

float Rounded(float value, float step) { return step > 0 ? step * std::round(value / step) : value; }

// Two directions across this one.
std::pair<Vec3, Vec3> Across(const Vec3& dir) {
    const Vec3 side = Normalized(Cross(std::abs(dir[2]) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0}, dir));
    return {side, Cross(dir, side)};
}

// The groups a sensor sees, as MuJoCo wants them.
struct Groups {
    explicit Groups(uint32_t mask) { for (int g = 0; g < mjNGROUP; ++g) sees[g] = mask >> g & 1; }
    mjtByte sees[mjNGROUP];
};

}  // namespace

Sensing::Sensing(const ProjectData& p, const CompiledScene& scene, FindTarget target) : p_(&p), scene_(&scene), target_(std::move(target)) {
    finishes_.assign(static_cast<size_t>(scene.model->ngeom), Finish::Normal);
    for (size_t i = 0; i < p.obstacles.size(); ++i) {
        if (scene.obstacles[i].geom < 0 || p.obstacles[i].finish == Finish::Normal) continue;
        finishes_[static_cast<size_t>(scene.obstacles[i].geom)] = p.obstacles[i].finish;
        any_finish_ = true;
    }
    ground_ = mj_name2id(scene.model.get(), mjOBJ_GEOM, kTerrainGeom);
    for (const auto& sensor : p.sensors) {
        auto& mount = mounts_.emplace_back();
        Rigid offset;
        if (const auto* part = OwningPart(p, sensor.id, &offset)) {
            mount.body = scene.parts[static_cast<size_t>(part - p.parts.data())];
            mount.local = offset * Rigid{MatFromEulerDeg(sensor.rot_deg), sensor.pos};
            for (const Vec3& dir : SensorRays(sensor)) mount.dirs.push_back(mount.local.rot * dir);
        }
        if (SpecOf(sensor.kind).wave == Wave::Light) mount.sun = SunShare(p.sim.sunlight, sensor.errors.sun_limit);
        mount.needs_facing = SpecOf(sensor.kind).wave == Wave::Sound ? sensor.errors.needs_echo : any_finish_;
    }
    running_.resize(mounts_.size());
    readings_.resize(mounts_.size());
}

Vec3 Sensing::PlaceOf(size_t sensor, const mjData* d) const { return BodyPose(d, mounts_[sensor].body).Apply(mounts_[sensor].local.pos); }

void Sensing::Restart(mjData* d, std::mt19937& random, bool differs) {
    accelerations_ready_ = false;
    std::uniform_real_distribution<float> around(-1, 1);
    for (size_t i = 0; i < mounts_.size(); ++i) {
        const SensorErrors& e = p_->sensors[i].errors;
        Running& r = running_[i];
        r = {};
        r.delay = static_cast<double>(std::clamp(e.delay_ms / 1000, 0.0f, kMostDelay));
        if (differs && e.fixed_error > 0) for (float& v : r.fixed_error) v = e.fixed_error * around(random);
        if (differs && r.delay > 0) r.delay *= 1 + 0.3 * static_cast<double>(around(random));
        if (mounts_[i].body >= 0) Begin(i, d, random, d->time, true);
    }
}

void Sensing::Update(mjData* d, std::mt19937& random) {
    accelerations_ready_ = false;
    // Half a step of slack, so that rounding never delays an update by a whole step.
    const double now = d->time, until = now + 0.5 * scene_->model->opt.timestep;
    for (size_t i = 0; i < mounts_.size(); ++i) {
        if (mounts_[i].body < 0) continue;
        Running& r = running_[i];
        if (r.turning) GoOnTurning(i, d, random, until);
        if (until >= r.next_update) Begin(i, d, random, now, false);
        while (!r.on_the_way.empty() && r.on_the_way.front().first <= until) {
            readings_[i] = std::move(r.on_the_way.front().second);
            r.on_the_way.pop_front();
        }
    }
}

void Sensing::ContinueFrom(const Sensing& other) {
    running_ = other.running_;
    readings_ = other.readings_;
}

void Sensing::Begin(size_t i, mjData* d, std::mt19937& random, double now, bool at_once) {
    const SensorMount& spec = p_->sensors[i];
    const SensorSpec& kind = SpecOf(spec.kind);
    Running& r = running_[i];
    const double start = r.next_update;
    r.next_update = std::max(start + 1.0 / std::max(1u, spec.update_hz), now);
    if (kind.follows) return Report(i, Follow(i, d, random), now, at_once);
    if (kind.feels) {
        // One that gets lost leaves the last one.
        if (!at_once && spec.dropout > 0 && std::uniform_real_distribution<float>(0, 1)(random) < spec.dropout) return;
        return Report(i, Feel(i, d, random), now, at_once);
    }
    if (spec.errors.spins && !at_once) {
        r.turning = true;
        r.turned = 0;
        r.turn_start = std::max(start, now - scene_->model->opt.timestep);
        r.turn.rays.resize(mounts_[i].dirs.size());
        return GoOnTurning(i, d, random, now + 0.5 * scene_->model->opt.timestep);
    }
    // Into the old one where that is not needed any more, to use its memory again.
    SensorReading reading;
    if (at_once || r.delay <= 0) reading = std::move(readings_[i]);
    reading.rays.resize(mounts_[i].dirs.size());
    Measure(i, 0, reading.rays.size(), d, random, reading);
    Report(i, std::move(reading), now, at_once);
}

void Sensing::GoOnTurning(size_t i, mjData* d, std::mt19937& random, double until) {
    const SensorMount& spec = p_->sensors[i];
    Running& r = running_[i];
    const size_t rays = r.turn.rays.size();
    // It goes all the way around, also where it has no rays.
    const double each = static_cast<double>(std::clamp(spec.fov_deg, 0.0f, 360.0f)) / 360 / std::max(1u, spec.update_hz) / static_cast<double>(std::max<size_t>(1, rays));
    size_t to = r.turned;
    while (to < rays && r.turn_start + static_cast<double>(to) * each <= until) ++to;
    if (to > r.turned) Measure(i, r.turned, to - r.turned, d, random, r.turn);
    r.turned = to;
    if (to < rays) return;
    r.turning = false;
    Report(i, SensorReading(r.turn), d->time, false);
}

void Sensing::Report(size_t i, SensorReading&& reading, double now, bool at_once) {
    Running& r = running_[i];
    if (at_once || r.delay <= 0) readings_[i] = std::move(reading);
    else r.on_the_way.emplace_back(now + r.delay, std::move(reading));
}

Struck Sensing::StruckAt(int geom, const Vec3& dir, const mjtNum* normal) const {
    return {finishes_[static_cast<size_t>(geom)], geom == ground_, std::abs(Dot(dir, ToVec(normal)))};
}

int Sensing::LookBehind(mjData* d, const Vec3& from, const Vec3& dir, const mjtByte* sees, int own_body, Wave wave, float reach, int geom, float& distance, Struck& at) const {
    constexpr float kPast = 1e-3f;  // m, to get out of the surface
    const mjtNum ray[3] = {dir[0], dir[1], dir[2]};
    for (int i = 0; i < 16 && geom >= 0 && GoesThrough(wave, at); ++i) {
        const float gone = distance + kPast;
        if (gone >= reach) return -1;
        const Vec3 next = from + dir * gone;
        const mjtNum origin[3] = {next[0], next[1], next[2]};
        mjtNum more = -1, normal[3] = {0, 0, 0};
        mj_multiRay(scene_->model.get(), d, origin, ray, sees, 1, own_body, &geom, &more, normal, 1, static_cast<mjtNum>(reach - gone));
        if (geom < 0) return -1;
        distance = gone + static_cast<float>(more);
        at = StruckAt(geom, dir, normal);
    }
    return geom;
}

SensorReading Sensing::Follow(size_t i, mjData* d, std::mt19937& random) {
    const mjModel* m = scene_->model.get();
    const SensorMount& spec = p_->sensors[i];
    const SensorErrors& e = spec.errors;
    std::normal_distribution<float> noise(0, 1);
    std::uniform_real_distribution<float> chance(0, 1);
    const Rigid at = BodyPose(d, mounts_[i].body) * mounts_[i].local;
    auto target = target_(i, at.pos);
    if (target && e.can_be_blocked) {
        const Vec3 way = target->at - at.pos;
        const float distance = Length(way);
        // Of a zone, what is inside does not hide it.
        const float reach = distance - (m->geom_group[target->geom] == kGeomGroupTrigger ? static_cast<float>(m->geom_rbound[target->geom]) : 0.0f);
        if (reach > 0) {
            const Vec3 dir = Normalized(way);
            const Groups groups(spec.geomgroup_mask);
            const mjtNum origin[3] = {at.pos[0], at.pos[1], at.pos[2]}, ray[3] = {dir[0], dir[1], dir[2]};
            mjtNum first = -1, normal[3] = {0, 0, 0};
            int geom = -1;
            mj_multiRay(m, d, origin, ray, groups.sees, 1, mounts_[i].body, &geom, &first, normal, 1, static_cast<mjtNum>(reach));
            auto hit = static_cast<float>(first);
            Struck struck = geom >= 0 ? StruckAt(geom, dir, normal) : Struck{};
            geom = LookBehind(d, at.pos, dir, groups.sees, mounts_[i].body, Wave::Light, reach, geom, hit, struck);
            if (geom >= 0 && geom != target->geom && hit < reach) target.reset();
        }
    }
    if (target && spec.dropout > 0 && chance(random) < spec.dropout) target.reset();
    SensorReading out = TrackerReading(spec, at, target ? std::optional(target->at) : std::nullopt);
    auto& ray = out.rays[0];
    if (!ray.hit) return out;
    float distance = ray.distance;
    const float spread = spec.noise_std + e.noise_growth / 100 * distance;
    if (spread > 0) distance += spread * noise(random);
    distance = Rounded(distance + running_[i].fixed_error[0], e.step);
    out.nearest = ray.distance = std::clamp(distance, spec.min_range, spec.max_range);
    if (e.direction_noise > 0) {
        const auto [side, up] = Across(out.toward);
        const float off = e.direction_noise * kDegToRad, to_side = off * noise(random), to_top = off * noise(random);
        out.toward = Normalized(out.toward + side * to_side + up * to_top);
        ray.dir = at.rot * out.toward;
    }
    return out;
}

SensorReading Sensing::Feel(size_t i, mjData* d, std::mt19937& random) {
    const mjModel* m = scene_->model.get();
    const SensorMount& spec = p_->sensors[i];
    if (!std::exchange(accelerations_ready_, true)) mj_rnePostConstraint(m, d);
    const int body = mounts_[i].body;
    const Rigid at = BodyPose(d, body) * mounts_[i].local;
    mjtNum a[6], v[6];  // turning, then moving, in world directions, at the origin of the body
    mj_objectAcceleration(m, d, mjOBJ_XBODY, body, a, 0);
    mj_objectVelocity(m, d, mjOBJ_XBODY, body, v, 0);
    const Vec3 arm = at.pos - ToVec(d->xpos + 3 * body), turn = ToVec(v);
    SensorReading out;
    out.origin = at.pos;
    out.felt = Transposed(at.rot) * (ToVec(a + 3) + Cross(ToVec(a), arm) + Cross(turn, Cross(turn, arm)));
    std::normal_distribution<float> noise(0, 1);
    const float most = spec.max_range * kGravity;
    for (size_t k = 0; k < 3; ++k) {
        if (spec.noise_std > 0) out.felt[k] += spec.noise_std * noise(random);
        out.felt[k] = std::clamp(Rounded(out.felt[k] + running_[i].fixed_error[k], spec.errors.step), -most, most);
    }
    return out;
}

void Sensing::Measure(size_t i, size_t first, size_t count, mjData* d, std::mt19937& random, SensorReading& out) {
    const mjModel* m = scene_->model.get();
    const SensorMount& spec = p_->sensors[i];
    const SensorSpec& kind = SpecOf(spec.kind);
    const SensorErrors& e = spec.errors;
    const auto& mount = mounts_[i];

    const Rigid body = BodyPose(d, mount.body);
    std::normal_distribution<float> noise(0, 1);
    std::uniform_real_distribution<float> chance(0, 1);
    out.origin = body.Apply(mount.local.pos);
    // A wide ray is one in its middle and some around it, turned a bit every time, so that thin things flicker.
    const bool wide = kind.has_beam && e.beam_deg > 0;
    const size_t thin = wide ? kThinRays : 1, all = count * thin;
    const float spread = wide ? std::tan(0.5f * std::min(e.beam_deg, 90.0f) * kDegToRad) : 0;
    const float turned = wide ? 2 * std::numbers::pi_v<float> * chance(random) : 0;
    dirs_.resize(3 * all);
    distances_.resize(all);
    geoms_.resize(all);
    const auto put = [&](size_t at, const Vec3& dir) { for (size_t k = 0; k < 3; ++k) dirs_[3 * at + k] = dir[k]; };
    for (size_t r = 0; r < count; ++r) {
        const Vec3 dir = out.rays[first + r].dir = Normalized(body.rot * mount.dirs[first + r]);
        put(r * thin, dir);
        if (!wide) continue;
        const auto [side, up] = Across(dir);
        for (size_t k = 1; k < thin; ++k) {
            const float around = turned + 2.39996323f * static_cast<float>(k + r * thin), off = spread * std::sqrt(static_cast<float>(k) / static_cast<float>(thin - 1));
            put(r * thin + k, Normalized(dir + side * (off * std::cos(around)) + up * (off * std::sin(around))));
        }
    }
    const Vec3 ahead = body.rot * (mount.local.rot * Vec3{1, 0, 0});
    const auto stretch_of = [&](const Vec3& dir) { return StretchOf(spec, Dot(dir, ahead)); };
    float longest = 1;
    stretches_.resize(all);
    for (size_t k = 0; k < all; ++k) longest = std::max(longest, stretches_[k] = stretch_of(ToVec(dirs_.data() + 3 * k)));
    const float way = spec.max_range * longest;
    const Groups groups(spec.geomgroup_mask);
    const mjtNum origin[3] = {out.origin[0], out.origin[1], out.origin[2]};
    if (mount.needs_facing) normals_.resize(3 * all);
    mj_multiRay(m, d, origin, dirs_.data(), groups.sees, 1, mount.body, geoms_.data(), distances_.data(), mount.needs_facing ? normals_.data() : nullptr, static_cast<int>(all), way);

    echoes_.resize(all);
    for (size_t k = 0; k < all; ++k) {
        float distance = static_cast<float>(distances_[k]), reach = spec.max_range * mount.sun;
        if (geoms_[k] >= 0 && mount.needs_facing) {
            const Vec3 dir = ToVec(dirs_.data() + 3 * k);
            Struck at = StruckAt(geoms_[k], dir, normals_.data() + 3 * k);
            geoms_[k] = LookBehind(d, out.origin, dir, groups.sees, mount.body, kind.wave, way, geoms_[k], distance, at);
            reach *= RangeShare(kind.wave, at);
        }
        const float stretch = stretches_[k];
        if (stretch > 0) distance /= stretch;
        // Closer than the blind zone, the sensor sees nothing.
        echoes_[k] = {distance, geoms_[k] >= 0 && stretch > 0 && distance >= spec.min_range && distance <= reach};
    }
    if (kind.choose) kind.choose(spec, echoes_, thin);

    const Vec3 own_velocity = kind.measures_speed ? PointVelocity(m, d, mount.body, out.origin) : Vec3{0, 0, 0};
    for (size_t r = 0; r < count; ++r) {
        auto& ray = out.rays[first + r];
        size_t best = all;
        for (size_t k = r * thin; k < (r + 1) * thin; ++k) if (echoes_[k].heard && (best == all || echoes_[k].distance < echoes_[best].distance)) best = k;
        ray.hit = best < all;
        if (ray.hit && spec.dropout > 0 && chance(random) < spec.dropout) ray.hit = false;
        ray.distance = spec.max_range;
        ray.closing = 0;
        ray.stretch = stretch_of(ray.dir);
        if (ray.hit) {
            const float distance = echoes_[best].distance, uneven = spec.noise_std + e.noise_growth / 100 * distance;
            ray.distance = distance;
            if (uneven > 0) ray.distance += uneven * noise(random);
            ray.distance = std::clamp(Rounded(ray.distance + running_[i].fixed_error[0], e.step), spec.min_range, spec.max_range);
            if (kind.measures_speed) {
                const Vec3 dir = ToVec(dirs_.data() + 3 * best), at = out.origin + dir * (distance * stretches_[best]);
                ray.closing = Dot(own_velocity - PointVelocity(m, d, m->geom_bodyid[geoms_[best]], at), dir);
            }
        }
        if (kind.spoil) kind.spoil(spec, std::span(echoes_).subspan(r * thin, thin), random, ray);
    }
    out.nearest = spec.max_range;
    for (const auto& ray : out.rays) if (ray.hit) out.nearest = std::min(out.nearest, ray.distance);
}

}  // namespace boron::core
