#include "studio/view/particles.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>

TEST_CASE("A thruster blows air out of its nozzle, further with more power") {
    using boron::studio::particles::BlownAir;
    CHECK(BlownAir(0, 1).empty());
    const auto furthest = [](float power) {
        float most = 0;
        for (const auto& ball : BlownAir(power, 1.23)) {
            CHECK((ball.at < 0) == (power > 0));  // the other way than it pushes
            CHECK(ball.alpha >= 0);
            CHECK(ball.alpha <= 0.3f);
            most = std::max(most, std::abs(ball.at));
        }
        return most;
    };
    CHECK(furthest(1) > 1.5f * furthest(0.2f));
    CHECK(furthest(-1) > 1);
    CHECK(BlownAir(1, 1, true)[0].radius > 2 * BlownAir(1, 1)[0].radius);  // past the robot itself
    // It moves with time, and stands still while the time does.
    CHECK(BlownAir(1, 1)[0].at != BlownAir(1, 1.1)[0].at);
    CHECK(BlownAir(1, 1)[0].at == BlownAir(1, 1)[0].at);
}
