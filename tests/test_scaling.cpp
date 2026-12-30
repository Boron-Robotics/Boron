#include "core/scaling.h"

#include <doctest/doctest.h>

using namespace boron::core;

TEST_CASE("Dragging a handle scales one direction and keeps what is mirrored") {
    const Vec3 to = DraggedScale({1, -2, 1}, {1, 1, 1}, {1, 1.5f, 1}, ProxyShape::Box);
    CHECK(to[0] == 1);
    CHECK(to[1] == doctest::Approx(-3));
    CHECK(to[2] == 1);
}

TEST_CASE("What was made flat can be pulled open again") {
    for (const auto shape : {ProxyShape::Box, ProxyShape::Cylinder, ProxyShape::Capsule, ProxyShape::Sphere}) {
        CAPTURE(static_cast<int>(shape));
        const Vec3 half = {0.4f, 0.4f, 3};
        Vec3 scale = DraggedScale({1, 1, 1}, half, {0.001f, 1, 1}, shape);
        CHECK(scale[0] * half[0] == doctest::Approx(0.0005f));  // not thinner, however often it is pushed
        CHECK(DraggedScale(scale, half, {0.001f, 1, 1}, shape)[0] == doctest::Approx(scale[0]));
        // Two drags to about three lengths of the handle.
        for (int i = 0; i < 2; ++i) scale = DraggedScale(scale, half, {3, 1, 1}, shape);
        CHECK(scale[0] * half[0] > (shape == ProxyShape::Sphere ? 0.02f : 0.4f));
    }
    // Projects saved before had this scale, where the old handle got stuck.
    CHECK(DraggedScale({1e-4f, 1, 1}, {0.4f, 0.4f, 3}, {2, 1, 1}, ProxyShape::Box)[0] > 0.5f);
    CHECK(DraggedScale({0, 1, 1}, {0.4f, 0.4f, 3}, {2, 1, 1}, ProxyShape::Box)[0] > 0.5f);
}

TEST_CASE("Opening something flat starts where it is") {
    const Vec3 half = {1, 1, 0.001f};
    CHECK(DraggedScale({1, 1, 1}, half, {1, 1, 1.0001f}, ProxyShape::Box)[2] == doctest::Approx(1).epsilon(0.02));
    CHECK(DraggedScale({1, 1, 1}, half, {2, 2, 2}, ProxyShape::Box)[2] == doctest::Approx(2));  // all of it at once keeps its proportions
    CHECK(DraggedScale({1, 1, 1}, {1, 1, 0.05f}, {1, 1, 2}, ProxyShape::Box)[2] == doctest::Approx(2));  // a thin wall is not flat
}

TEST_CASE("A round shape stays round, whichever handle is pulled") {
    const Vec3 half = {0.4f, 0.4f, 3};
    for (const Vec3& drag : {Vec3{2, 1, 1}, Vec3{1, 2, 1}}) {
        const Vec3 to = DraggedScale({1, 1, 1}, half, drag, ProxyShape::Cylinder);
        CHECK(to[0] == doctest::Approx(2));
        CHECK(to[1] == doctest::Approx(2));
        CHECK(to[2] == 1);
    }
    const Vec3 ball = DraggedScale({1, 1, 1}, {1, 1, 1}, {1, 1, 0.5f}, ProxyShape::Sphere);
    CHECK(ball == Vec3{0.5f, 0.5f, 0.5f});
    // Its height leaves the other sizes alone, and a model is stretched as it is.
    CHECK(DraggedScale({1, 3, 1}, half, {1, 1, 2}, ProxyShape::Cylinder) == Vec3{1, 3, 2});
    CHECK(DraggedScale({1, 1, 1}, half, {1, 2, 1}) == Vec3{1, 2, 1});
}
