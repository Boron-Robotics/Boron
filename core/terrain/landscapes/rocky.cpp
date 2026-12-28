#include "core/terrain/landscapes/landscapes.h"
#include "core/terrain/scatter.h"

#include <numbers>

namespace boron::core {

namespace {

// A boulder with flat sides, each of them cut at another place. As a share of its radius.
float Boulder(const Scattered& rock) {
    constexpr int kSides = 7;
    const auto dice = [&](int side, float which) { return 0.5f + 0.5f * Bumps(std::floor(3 * rock.middle.x) + 17 * static_cast<float>(side), std::floor(3 * rock.middle.y) + 23 * which); };
    float z = 0.55f + 0.35f * dice(0, 3) + 0.3f * (dice(1, 3) - 0.5f) * rock.at.x + 0.3f * (dice(2, 3) - 0.5f) * rock.at.y;  // its top leans
    for (int side = 0; side < kSides; ++side) {
        const float turn = 2 * std::numbers::pi_v<float> * (static_cast<float>(side) + 0.5f * dice(side, 1)) / kSides;
        z = std::min(z, (0.62f + 0.25f * dice(side, 2) - std::cos(turn) * rock.at.x - std::sin(turn) * rock.at.y) * (1.3f + 1.6f * dice(side, 4)));
    }
    return std::max(z, 0.0f);
}

// Uneven ground with rocks to go around. The large ones stand further out.
float Height(const Vec2& at, const LandscapeScale& s) {
    const float wide = 0.5f * s.half, bumps = std::max(3 * s.robot, 8 * s.cell);
    float z = 0.07f * wide * Bumps(at.x / wide + 6.5f, at.y / wide + 1.4f) + 0.05f * bumps * Bumps(at.x / bumps + 2.2f, at.y / bumps + 8.8f);
    const auto rocks = [&](const Scatter& scatter, float free) {
        float most = 0;
        ForScattered(at, scatter, [&](const Scattered& rock) {
            if (std::hypot(rock.middle.x, rock.middle.y) > free) most = std::max(most, rock.radius * Boulder(rock));
        });
        z += most;
    };
    const float small = std::max(0.7f * s.robot, 2 * s.cell), large = std::max(0.07f * s.half, 2.5f * small);
    rocks({.spacing = 6 * small, .smallest = 0.6f * small, .largest = 1.4f * small, .share = 0.6f, .seed = 13}, 0);
    rocks({.spacing = 4 * large, .smallest = 0.6f * large, .largest = 2 * large, .share = 0.55f, .seed = 71}, 0.4f * s.half);
    return z;
}

}  // namespace

constinit const LandscapeSpec kRockyLand = {.kind = LandscapeKind::Rocky, .height = Height};

}  // namespace boron::core
