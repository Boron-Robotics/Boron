#include "core/play_area.h"
#include "core/robot_pool.h"
#include "core/scoring.h"
#include "studio/preview.h"
#include "tests/robot_helpers.h"

#include <doctest/doctest.h>

using namespace boron;
using namespace boron::core;

namespace {

// Flat ground of 100 x 40 m, and a robot of one box that starts at `start`.
ProjectData Map(const Vec3& start) {
    ProjectData p;
    p.terrain_width = 101;
    p.terrain_height = 41;
    p.terrain_heights.assign(size_t{101} * 41, 0.0f);
    AddTrigger(p, TriggerKind::SpawnPoint, start);
    p.triggers[0].half_extents = {0, 0, 0};
    tests::AddPart(p);
    p.parts[0].mass = 1;
    p.parts[0].touch_ground = TouchRule::Allowed;
    return p;
}

// Drives for up to `seconds`. True when the robot was put back.
bool PutBack(studio::PreviewSession& session, double seconds) {
    for (int i = 0; i < static_cast<int>(seconds * 60); ++i) {
        session.Advance(1.0 / 60);
        if (session.TakeRobotLeft()) return true;
    }
    return false;
}

}  // namespace

TEST_CASE("The play area has room around the ground and everything in the scene") {
    ProjectData p = Map({0, 0, 3});
    Box area = PlayArea(p);
    CHECK(Contains(area, {0, 0, 0}));
    CHECK(Contains(area, {80, 0, 5}));  // past the edge, but it can still turn back
    CHECK_FALSE(Contains(area, {101, 0, 5}));
    CHECK_FALSE(Contains(area, {0, -71, 5}));
    CHECK_FALSE(Contains(area, {0, 0, 54}));
    CHECK_FALSE(Contains(area, {60, 0, -1.5f}));
    // What the user placed far away can be reached.
    AddTrigger(p, TriggerKind::GoalZone, {300, 0, 200});
    AddObstacle(p, ProxyShape::Box, {0, -500, 0});
    area = PlayArea(p);
    CHECK(Contains(area, {300, 0, 200}));
    CHECK(Contains(area, {0, -500, 0}));
    // A small map has room as well.
    ProjectData small = Map({0, 0, 1});
    small.terrain_cell_size = 0.05f;
    CHECK(Contains(PlayArea(small), {15, 15, 15}));
}

TEST_CASE("Flying too far from the map ends an episode as a crash, in training as well") {
    ProjectData p = Map({0, 0, 3});
    REQUIRE_FALSE(AddEngine(p, EngineKind::Thruster, p.parts[0].id).empty());
    p.engines[0].max_force = 400;
    p.sim.max_episode_sec = 30;
    p.rewards = {};
    p.rewards.crash_penalty = 50;
    std::string err;
    const auto pool = RobotPool::Create(p, 2, 1, err);
    REQUIRE_MESSAGE(pool, err);
    const std::vector<float> actions(2, 1.0f);
    for (uint32_t i = 0; i < DecisionsPerEpisode(p.sim) && !pool->Results()[0].ended; ++i) pool->Step(actions);
    REQUIRE(pool->Results()[0].ended);
    CHECK(pool->Results()[0].end == EpisodeEnd::LeftMap);
    CHECK(pool->Results()[0].reward < -40);

    // The same limit as in Preview, and it says why.
    const auto sim = Simulation::Create(p, Driver::Hand, err);
    REQUIRE_MESSAGE(sim, err);
    CHECK_FALSE(sim->Event());
    sim->SetCommand(0, 100);
    while (!sim->Event() && sim->Time() < 30) REQUIRE(sim->Step());
    REQUIRE(sim->Event());
    CHECK(sim->LeftMap());
    CHECK(EventText(*sim->Event()) == "The robot went too far from the map");
}

TEST_CASE("In Preview a robot that fell off the terrain is put back at the start") {
    ProjectData p = Map({60, 0, 3});  // beside the ground
    studio::PreviewSession session;
    session.Start(p, 1);
    REQUIRE(session.Sim());
    CHECK(PutBack(session, 5));
    CHECK(session.playing);
    CHECK(session.Sim()->Time() == 0);
    CHECK(session.Sim()->PartPose(0).pos[2] == doctest::Approx(3));
    CHECK_FALSE(session.Score().Over());
    CHECK_FALSE(session.TakeRobotLeft());  // said once
    CHECK(PutBack(session, 5));            // and again the next time
}

TEST_CASE("In Preview a robot that flies away is put back, with its engines released") {
    ProjectData p = Map({0, 0, 3});
    REQUIRE_FALSE(AddEngine(p, EngineKind::Thruster, p.parts[0].id).empty());
    p.engines[0].max_force = 400;
    p.sim.max_episode_sec = 1;  // also long after the episode is over
    studio::PreviewSession session;
    session.Start(p, 1);
    REQUIRE(session.Sim());
    session.Sim()->SetCommand(0, 100);
    CHECK(PutBack(session, 20));
    CHECK(session.Sim()->Engine(0).command == 0);
    CHECK(Length(session.Sim()->PartPose(0).pos - Vec3{0, 0, 3}) < 0.01f);
}

TEST_CASE("In Preview a robot on the terrain can be driven for as long as the user likes") {
    ProjectData p = Map({45, 0, 1});
    p.sim.max_episode_sec = 1;
    studio::PreviewSession session;
    session.Start(p, 1);
    REQUIRE(session.Sim());
    CHECK_FALSE(PutBack(session, 10));
    CHECK(session.Score().Over());
}
