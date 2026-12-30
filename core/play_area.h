#pragma once

#include "core/scene_ops.h"

// How far from the scene a robot can still be up to something. Outside, an episode ends as a crash, and Preview puts
// the robot back when the user drives.
namespace boron::core {

// The ground and everything placed on or above it, with room around it to fly and turn back. Below the ground there
// is none: what is under it has fallen off the edge. Hidden things count like the others.
Box PlayArea(const ProjectData& p);
bool Contains(const Box& box, const Vec3& at);

}  // namespace boron::core
