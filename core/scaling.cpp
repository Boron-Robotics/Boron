#include "core/scaling.h"

#include "core/components/shapes.h"

#include <algorithm>
#include <cmath>

namespace boron::core {

namespace {

constexpr float kThinnest = 0.0005f;   // m, half of it. The physics takes nothing thinner either
constexpr float kFlatShare = 0.01f;    // of its longest side: thinner than this is flat
constexpr float kOpenShare = 0.1f;     // of its longest side: how much a flat one opens for each length of the handle
constexpr float kLeastLongest = 0.1f;  // m, for something that is tiny in every direction

}  // namespace

Vec3 DraggedScale(const Vec3& scale, const Vec3& half, const Vec3& drag, std::optional<ProxyShape> shape) {
    Vec3 pull = drag, size;
    for (size_t i = 0; i < 3; ++i) size[i] = std::abs(scale[i] * half[i]);

    const size_t round = shape ? static_cast<size_t>(SpecOf(*shape).round) : 0;
    bool round_changed = false;
    if (round > 0) {
        // The first size counts for all of them, so whichever handle was pulled changes that one.
        const auto far = [](float a, float b) { return std::abs(a - 1) < std::abs(b - 1); };
        const float most = *std::max_element(drag.begin(), drag.begin() + static_cast<std::ptrdiff_t>(round), far);
        round_changed = most != 1.0f;
        for (size_t i = 0; i < round; ++i) pull[i] = most, size[i] = size[0];
    }

    const bool as_a_whole = drag[0] == drag[1] && drag[1] == drag[2];
    const float longest = std::max({size[0], size[1], size[2], kLeastLongest});
    Vec3 out = scale;
    for (size_t i = 0; i < 3; ++i) {
        if (pull[i] == 1.0f && !(i < round && round_changed)) continue;
        // Many times almost nothing is still almost nothing, so a flat side grows by a length instead.
        const bool opens = !as_a_whole && pull[i] > 1 && size[i] < kFlatShare * longest;
        const float now = std::max(opens ? size[i] + (pull[i] - 1) * kOpenShare * longest : size[i] * pull[i], kThinnest);
        // A model can be flat by itself, then no scale gives it a thickness.
        const float to = std::abs(half[i]) > 1e-6f ? now / std::abs(half[i]) : std::max(std::abs(scale[i]) * pull[i], 0.001f);
        out[i] = std::copysign(to, scale[i]);
    }
    return out;
}

}  // namespace boron::core
