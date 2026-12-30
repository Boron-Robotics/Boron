#pragma once

#include "core/math3d.h"

#include <mujoco/mujoco.h>

#include <cstddef>

// Places and speeds from a running MuJoCo scene, in Boron's own types. Only for .cpp files in core/.
namespace boron::core {

inline Vec3 ToVec(const mjtNum* v) { return {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])}; }

inline Rigid BodyPose(const mjData* d, int body) {
    Rigid r;
    for (size_t i = 0; i < 3; ++i) r.rot[i] = ToVec(d->xmat + 9 * body + 3 * i);
    r.pos = ToVec(d->xpos + 3 * body);
    return r;
}

// Velocity of the point of a body that is now at `at`.
inline Vec3 PointVelocity(const mjModel* m, const mjData* d, int body, const Vec3& at) {
    mjtNum v[6];  // rotation, then movement, in world directions
    mj_objectVelocity(m, d, mjOBJ_XBODY, body, v, 0);
    return ToVec(v + 3) + Cross(ToVec(v), at - ToVec(d->xpos + 3 * body));
}

}  // namespace boron::core
