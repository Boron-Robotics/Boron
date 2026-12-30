#pragma once

#include "core/scene_data.h"

#include <optional>

// How dragging a handle changes the size of something. No size is a dead end: what was made flat can be pulled open again.
namespace boron::core {

// The new scale of something that was dragged.
//   scale  what it had when the drag began. Its signs stay: negative = mirrored
//   half   its half extents without that scale
//   drag   how far each handle was pulled since then, 1 = not at all
//   shape  of something drawn as that shape. A round one has one size for all its round directions. None = drawn as it is
Vec3 DraggedScale(const Vec3& scale, const Vec3& half, const Vec3& drag, std::optional<ProxyShape> shape = {});

}  // namespace boron::core
