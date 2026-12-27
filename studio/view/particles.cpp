#include "studio/view/particles.h"

#include <algorithm>
#include <cmath>

namespace boron::studio::particles {

std::vector<Particle> BlownAir(float power, double seconds, bool around) {
    constexpr int kCount = 36;
    constexpr double kPerSecond = 2.5;  // how often each of them starts again
    constexpr float kBack = -1, kFront = 0.6f;  // the ends of the drawn nozzle
    const float share = std::min(std::abs(power), 1.0f);
    if (!(share >= 0.01f)) return {};
    std::vector<Particle> out;
    for (int i = 0; i < kCount; ++i) {
        const double turns = seconds * kPerSecond + static_cast<double>(i) / kCount;
        const auto way = static_cast<float>(turns - std::floor(turns));  // 0 = just left it, 1 = gone
        const float away = way * (3 + 9 * share) * (around ? 2.0f : 1.0f);
        // Some are thicker than others, so that it is seen to move.
        const float gust = 0.5f + 0.5f * std::cos(6.2831853f * 3 * static_cast<float>(i) / kCount);
        out.push_back({power > 0 ? kBack - away : kFront + away, ((around ? 2.0f : 0.35f) + 1.1f * way) * (0.8f + 0.2f * gust), (around ? 0.06f : 0.16f) * (0.4f + 0.6f * share) * (0.3f + 0.7f * gust) * (1 - way)});
    }
    return out;
}

}  // namespace boron::studio::particles
