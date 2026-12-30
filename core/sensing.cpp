#include "core/sensing.h"

#include "core/mujoco_math.h"
#include "core/scene_ops.h"

#include <algorithm>
#include <utility>

namespace boron::core {

Sensing::Sensing(const ProjectData& p, const CompiledScene& scene, FindTarget target) : p_(&p), scene_(&scene), target_(std::move(target)) {
    for (const auto& sensor : p.sensors) {
        auto& mount = mounts_.emplace_back();
        Rigid offset;
        if (const auto* part = OwningPart(p, sensor.id, &offset)) {
            mount.body = scene.parts[static_cast<size_t>(part - p.parts.data())];
            mount.local = offset * Rigid{MatFromEulerDeg(sensor.rot_deg), sensor.pos};
            for (const Vec3& dir : SensorRays(sensor)) mount.dirs.push_back(mount.local.rot * dir);
        }
        readings_.emplace_back();
    }
}

Vec3 Sensing::PlaceOf(size_t sensor, const mjData* d) const { return BodyPose(d, mounts_[sensor].body).Apply(mounts_[sensor].local.pos); }

void Sensing::Restart(mjData* d, std::mt19937& random) {
    for (auto& mount : mounts_) mount.next_update = 0;
    Update(d, random);
}

void Sensing::Update(mjData* d, std::mt19937& random) {
    // Half a step of slack, so that rounding never delays an update by a whole step.
    const double now = d->time, slack = 0.5 * scene_->model->opt.timestep;
    for (size_t i = 0; i < mounts_.size(); ++i) {
        auto& mount = mounts_[i];
        if (mount.body < 0 || now + slack < mount.next_update) continue;
        if (SpecOf(p_->sensors[i].kind).follows) Follow(i, d, random);
        else Measure(i, d, random);
        mount.next_update = std::max(mount.next_update + 1.0 / std::max(1u, p_->sensors[i].update_hz), now);
    }
}

void Sensing::ContinueFrom(const Sensing& other) {
    for (size_t i = 0; i < mounts_.size(); ++i) mounts_[i].next_update = other.mounts_[i].next_update;
    readings_ = other.readings_;
}

void Sensing::Follow(size_t i, const mjData* d, std::mt19937& random) {
    const SensorMount& spec = p_->sensors[i];
    SensorReading& out = readings_[i];
    std::normal_distribution<float> noise(0, 1);
    std::uniform_real_distribution<float> chance(0, 1);
    auto target = target_(i, PlaceOf(i, d));
    if (target && spec.dropout > 0 && chance(random) < spec.dropout) target.reset();
    out = TrackerReading(spec, BodyPose(d, mounts_[i].body) * mounts_[i].local, target);
    if (out.rays[0].hit && spec.noise_std > 0) {
        out.nearest = out.rays[0].distance = std::clamp(out.nearest + spec.noise_std * noise(random), spec.min_range, spec.max_range);
    }
}

void Sensing::Measure(size_t i, mjData* d, std::mt19937& random) {
    const mjModel* m = scene_->model.get();
    const SensorMount& spec = p_->sensors[i];
    const auto& mount = mounts_[i];
    SensorReading& out = readings_[i];

    const Rigid body = BodyPose(d, mount.body);
    std::normal_distribution<float> noise(0, 1);
    std::uniform_real_distribution<float> chance(0, 1);
    out.origin = body.Apply(mount.local.pos);
    out.rays.resize(mount.dirs.size());
    dirs_.resize(3 * mount.dirs.size());
    distances_.resize(mount.dirs.size());
    geoms_.resize(mount.dirs.size());
    for (size_t r = 0; r < mount.dirs.size(); ++r) {
        out.rays[r].dir = Normalized(body.rot * mount.dirs[r]);
        for (size_t k = 0; k < 3; ++k) dirs_[3 * r + k] = out.rays[r].dir[k];
    }
    mjtByte groups[mjNGROUP];
    for (int g = 0; g < mjNGROUP; ++g) groups[g] = spec.geomgroup_mask >> g & 1;
    const mjtNum origin[3] = {out.origin[0], out.origin[1], out.origin[2]};
    mj_multiRay(m, d, origin, dirs_.data(), groups, 1, mount.body, geoms_.data(), distances_.data(), nullptr, static_cast<int>(out.rays.size()), spec.max_range);

    const Vec3 own_velocity = PointVelocity(m, d, mount.body, out.origin);
    out.nearest = spec.max_range;
    const bool measures_speed = SpecOf(spec.kind).measures_speed;
    for (size_t r = 0; r < out.rays.size(); ++r) {
        auto& ray = out.rays[r];
        const float distance = static_cast<float>(distances_[r]);
        // Closer than the blind zone, the sensor sees nothing.
        ray.hit = geoms_[r] >= 0 && distance >= spec.min_range && distance <= spec.max_range;
        if (ray.hit && spec.dropout > 0 && chance(random) < spec.dropout) ray.hit = false;
        ray.distance = spec.max_range;
        ray.closing = 0;
        if (!ray.hit) continue;
        ray.distance = distance;
        if (spec.noise_std > 0) ray.distance = std::clamp(distance + spec.noise_std * noise(random), spec.min_range, spec.max_range);
        if (measures_speed) {
            const Vec3 at = out.origin + ray.dir * distance;
            ray.closing = Dot(own_velocity - PointVelocity(m, d, m->geom_bodyid[geoms_[r]], at), ray.dir);
        }
        out.nearest = std::min(out.nearest, ray.distance);
    }
}

}  // namespace boron::core
