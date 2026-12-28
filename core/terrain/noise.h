#pragma once

#include <cmath>
#include <cstdint>

// Natural looking irregularity that is the same on every computer.
namespace boron::core {

// Soft at both ends: from 0 to 1, and level beyond.
inline float Ease(float t) {
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return t * t * (3 - 2 * t);
}

// Smooth bumps about 1 wide, from -1 to 1, on average 0.
inline float Bumps(float x, float y) {
    const auto corner = [](int32_t ix, int32_t iy) {
        uint32_t h = static_cast<uint32_t>(ix) * 374761393u + static_cast<uint32_t>(iy) * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return static_cast<float>((h ^ (h >> 16)) & 0xFFFFu) / 32767.5f - 1.0f;
    };
    const float fx = std::floor(x), fy = std::floor(y);
    const float tx = Ease(x - fx), ty = Ease(y - fy);
    const auto ix = static_cast<int32_t>(fx), iy = static_cast<int32_t>(fy);
    return std::lerp(std::lerp(corner(ix, iy), corner(ix + 1, iy), tx), std::lerp(corner(ix, iy + 1), corner(ix + 1, iy + 1), tx), ty);
}

}  // namespace boron::core
