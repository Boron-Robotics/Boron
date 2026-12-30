#include "core/components/trigger_kinds.h"
#include "core/graph.h"
#include "core/robot_pool.h"
#include "core/scene_json.h"
#include "core/scene_ops.h"
#include "core/scoring.h"
#include "core/touch_rules.h"
#include "core/training_changes.h"
#include "studio/serializer.h"
#include "tests/robot_helpers.h"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cmath>
#include <set>

using namespace boron;
using namespace boron::core;

namespace {

ProjectData Template(ProjectTemplateKind kind) {
    ProjectData p;
    std::string err;
    const auto dir = std::filesystem::temp_directory_path() / ("boron_score_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE_MESSAGE(studio::CreateNewProjectOnDisk(dir, "Test", kind, 2, p, err), err);
    std::filesystem::remove_all(dir);
    return p;
}

// Flat ground and a robot of one box, 0.4 m wide, whose middle is `height` above it. Every reward is off.
ProjectData BoxRobot(float height) {
    ProjectData p;
    p.terrain_heights.assign(static_cast<size_t>(p.terrain_width) * p.terrain_height, 0.0f);
    AddTrigger(p, TriggerKind::SpawnPoint, {0, 0, height});
    p.triggers[0].half_extents = {0, 0, 0};
    tests::AddPart(p);
    p.parts[0].half_extents = {0.2f, 0.2f, 0.2f};
    p.parts[0].mass = 1;
    p.rewards = {};
    p.rewards.progress = p.rewards.goal_bonus = p.rewards.crash_penalty = p.rewards.clearance = p.rewards.smoothness_penalty = p.rewards.time_penalty = 0;
    return p;
}

struct Run {
    std::unique_ptr<Simulation> sim;
    Judge judge;
    explicit Run(const ProjectData& p) {
        std::string err;
        sim = Simulation::Create(p, Driver::Network, err);
        REQUIRE_MESSAGE(sim, err);
        judge.Start(*sim);
    }
    Points Decision() {
        for (uint32_t i = 0; i < StepsPerDecision(sim->Scene().project.sim) && !judge.Event(); ++i) {
            REQUIRE(sim->Step());
            judge.Look(*sim);
        }
        return judge.Decide(*sim);
    }
    void ToEnd() { while (!judge.Over()) Decision(); }
};

void Zone(ProjectData& p, TriggerKind kind, const Vec3& pos, const Vec3& half) {
    AddTrigger(p, kind, pos);
    p.triggers.back().half_extents = half;
}

}  // namespace

TEST_CASE("An episode ends at the goal, in a crash, or when the time is up") {
    ProjectData p = BoxRobot(3);
    const auto end = [&] {
        Run r(p);
        r.ToEnd();
        return r.judge.Event()->end;
    };
    CHECK(end() == EpisodeEnd::HitGround);
    for (auto& part : p.parts) part.touch_ground = TouchRule::Allowed;
    p.sim.max_episode_sec = 2;
    {
        Run r(p);
        r.ToEnd();
        CHECK(r.judge.Event()->end == EpisodeEnd::TimeUp);
        CHECK(r.judge.Decisions() == 2 * p.sim.brain_hz);
        CHECK(r.judge.Decide(*r.sim).Total() == 0);  // nothing more after the end
    }
    // A zone counts as soon as any part touches it, also when the robot only rushes through.
    Zone(p, TriggerKind::GoalZone, {0.25f, 0, 1.5f}, {0.1f, 0.1f, 0.001f});
    CHECK(end() == EpisodeEnd::Goal);
    p.triggers.back().pos[0] = 0.35f;  // just beside it
    CHECK(end() == EpisodeEnd::TimeUp);
    p.triggers.back().pos[0] = 0;
    Zone(p, TriggerKind::KillZone, {0, 0, 2}, {1, 1, 0.1f});
    {
        Run r(p);
        r.ToEnd();
        CHECK(EventText(*r.judge.Event()) == p.parts[0].name + " touched " + p.triggers.back().name);
    }
    p.triggers.pop_back();
    p.triggers.pop_back();
    const std::string tree = AddObstacle(p, ProxyShape::Cylinder, {0, 0, 0});
    p.obstacles[0].half_extents = {0.3f, 0.3f, 0.5f};
    p.obstacles[0].transform.pos = {0, 0, 0.5f};
    CHECK(end() == EpisodeEnd::HitObject);
    for (auto& part : p.parts) part.touch_objects = TouchRule::Allowed;
    CHECK(end() == EpisodeEnd::TimeUp);
    // Off the edge of the terrain.
    p.obstacles.clear();
    p.triggers[0].pos = {500, 0, 3};
    p.sim.max_episode_sec = 30;
    CHECK(end() == EpisodeEnd::Fell);
}

TEST_CASE("Wheels, balls and legs may touch the ground, the body may not") {
    ProjectData p = Template(ProjectTemplateKind::GroundRoverMaze);
    p.sim.max_episode_sec = 3;
    CHECK(CrashWithoutDriving(p).empty());
    {
        Run r(p);
        r.ToEnd();
        CHECK(r.judge.Event()->end == EpisodeEnd::TimeUp);
    }
    // Something fixed to a wheel moves with it.
    p.robot_pose.rot_deg = {180, 0, 0};
    CHECK(CrashWithoutDriving(p).find("LiDAR_Tower touched the ground") == 0);
    p.robot_pose.rot_deg = {0, 0, 0};
    p.parts[3].roll = RollKind::None;
    CHECK(CrashWithoutDriving(p).find("Caster touched the ground") == 0);
    for (auto& part : p.parts) part.touch_ground = TouchRule::Allowed;
    CHECK(CrashWithoutDriving(p).empty());
}

TEST_CASE("The user decides for every part what touching does") {
    ProjectData p = Template(ProjectTemplateKind::GroundRoverMaze);
    const auto rules = [&] {
        std::string out;
        for (const auto& r : TouchRulesOf(p)) out += r.ground == TouchRule::Allowed ? 'a' : r.ground == TouchRule::LosePoints ? 'l' : 'c';
        return out;
    };
    // Chassis, two wheels on motors, a rolling caster, and what is fixed to the chassis.
    CHECK(rules() == "caaaccc");
    CHECK(ChosenTouchRules(p) == 0);
    CHECK_FALSE(UsesTouchPenalty(p));
    p.sim.max_episode_sec = 2;

    // A wheel that may not touch the ground, and a fixed skid that may.
    p.parts[1].touch_ground = TouchRule::Crash;
    CHECK(CrashWithoutDriving(p).find(p.parts[1].name + " touched the ground") == 0);
    p.parts[1].touch_ground = TouchRule::Automatic;
    p.parts[3].roll = RollKind::None;
    CHECK(rules() == "caacccc");
    p.parts[3].touch_ground = TouchRule::Allowed;
    CHECK(CrashWithoutDriving(p).empty());

    // It goes on, but costs points for as long as the part touches.
    p.parts[3].touch_ground = TouchRule::LosePoints;
    p.rewards.touch_penalty = 10;
    CHECK(UsesTouchPenalty(p));
    CHECK(ChosenTouchRules(p) == 1);
    const auto touched = [&] {
        Run r(p);
        r.ToEnd();
        CHECK(r.judge.Event()->end == EpisodeEnd::TimeUp);
        return r.judge.Sum().touch;
    };
    const float one = touched();
    CHECK(one < -15);
    CHECK(one >= -20.01f);
    p.parts[1].touch_ground = TouchRule::LosePoints;  // a second part counts as well
    CHECK(touched() < one * 1.7f);
    p.sim.brain_hz *= 2;  // per second, not per decision
    CHECK(touched() == doctest::Approx(2 * one).epsilon(0.2));

    // Where touching objects is allowed, coming close is too.
    ProjectData box = BoxRobot(3);
    box.sim.gravity = {0, 0, 0};
    AddObstacle(box, ProxyShape::Box, {0, 0, 0});
    box.obstacles[0].half_extents = {0.1f, 1, 1};
    box.obstacles[0].transform.pos = {0.4f, 0, 3};
    CHECK(Run(box).sim->Crowding() > 0.5f);
    CHECK(AvoidsObjects(box));
    box.parts[0].touch_objects = TouchRule::Allowed;
    CHECK(Run(box).sim->Crowding() == 0);
    CHECK_FALSE(AvoidsObjects(box));
}

TEST_CASE("Every reward setting gives what it says") {
    // 1 kg under a thruster that pushes sideways.
    ProjectData base = BoxRobot(3);
    for (auto& part : base.parts) {
        part.touch_ground = TouchRule::Allowed;
        part.air_drag = 0;
    }
    base.sim.max_episode_sec = 1;
    base.sim.gravity = {0, 0, 0};
    AddEngine(base, EngineKind::Thruster, base.parts[0].id);
    auto& engine = base.engines[0];
    engine.axis = {1, 0, 0};
    engine.pos = {0, 0, 0};
    engine.max_force = 10;
    engine.power_min = -100;
    engine.lag_alpha = 0;
    Zone(base, TriggerKind::GoalZone, {20, 0, 3}, {1, 1, 1});
    const auto sum = [&](auto change, float power) {
        ProjectData p = base;
        change(p);
        Run r(p);
        r.sim->SetCommand(0, power);
        r.ToEnd();
        return r.judge.Sum();
    };
    CHECK(sum([](auto&) {}, 100).Total() == 0);
    // Half of 10 m/s2 for a second.
    CHECK(sum([](auto& p) { p.rewards.progress = 2; }, 100).progress == doctest::Approx(10).epsilon(0.02));
    CHECK(sum([](auto& p) { p.rewards.progress = 2; }, -100).progress == doctest::Approx(-10).epsilon(0.05));
    CHECK(sum([](auto& p) { p.rewards.alive = 0.5f; }, 0).alive == doctest::Approx(25));
    CHECK(sum([](auto& p) { p.rewards.time_penalty = 0.1f; }, 0).time == doctest::Approx(-5));
    CHECK(sum([](auto& p) { p.rewards.effort_penalty = 1; }, 50).effort == doctest::Approx(-0.25 * 50).epsilon(0.03));
    CHECK(sum([](auto& p) { p.rewards.smoothness_penalty = 1; }, 50).smoothness == doctest::Approx(-0.25));  // one change
    CHECK(sum([](auto& p) { p.rewards.attitude_penalty = 1; }, 100).attitude == doctest::Approx(0));
    CHECK(sum([](auto& p) { p.rewards.attitude_penalty = 1; p.engines[0].pos = {0, 0, 0.1f}; }, 100).attitude < -5);
    // Counted in shares of its force, whatever its limits are.
    CHECK(sum([](auto& p) { p.rewards.smoothness_penalty = 1; p.engines[0].power_min = 0; }, 50).smoothness == doctest::Approx(-0.25));
    // An engine the network does not control costs nothing.
    CHECK(sum([](auto& p) { p.rewards.effort_penalty = 1; p.engines[0].in_network = false; }, 50).effort == 0);

    const auto goal = sum([](auto& p) { p.rewards.goal_bonus = 100; p.rewards.crash_penalty = 7; p.triggers.back().pos[0] = 4; }, 100);
    CHECK(goal.goal == 100);
    CHECK(goal.crash == 0);
    const auto wall = [](auto& p) {
        AddObstacle(p, ProxyShape::Box, {0, 0, 0});
        p.obstacles[0].half_extents = {0.1f, 2, 2};
        p.obstacles[0].transform.pos = {2, 0, 3};
        p.rewards.crash_penalty = 7;
        p.rewards.clearance = 1;
    };
    const auto crash = sum(wall, 100);
    CHECK(crash.crash == -7);
    CHECK(crash.goal == 0);
    CHECK(crash.clearance < -1);
    CHECK(sum(wall, 0).clearance == 0);  // too far away to matter
}

TEST_CASE("Leaning counts from how the robot was built, whatever way it faces") {
    ProjectData p = BoxRobot(3);
    p.robot_pose.rot_deg = {90, 0, 45};
    const Run r(p);
    CHECK(r.sim->Motion().lean == doctest::Approx(0).epsilon(0.001));
    CHECK(r.sim->GoalDistance() == std::nullopt);
}

TEST_CASE("Episodes start all over the spawn point, never in an object, and the same way in every run") {
    ProjectData p = BoxRobot(1);
    p.triggers[0].half_extents = {2, 1, 0.2f};
    p.triggers[0].yaw_jitter_deg = 30;
    p.triggers[0].initial_speed = 3;
    AddObstacle(p, ProxyShape::Box, {0, 0, 0});
    p.obstacles[0].half_extents = {0.8f, 3, 3};
    p.obstacles[0].transform.pos = {-1.2f, 0, 0};
    Run r(p);
    CHECK(r.sim->PartPose(0).pos == Vec3{0, 0, 1});
    std::set<float> xs;
    float widest = 0;
    for (uint32_t seed = 1; seed < 200; ++seed) {
        r.sim->Reset(seed);
        const Rigid at = r.sim->PartPose(0);
        CHECK(std::abs(at.pos[0]) <= 2);
        CHECK(std::abs(at.pos[1]) <= 1);
        CHECK(std::abs(at.pos[2] - 1) <= 0.201f);
        CHECK_FALSE(r.sim->Event());
        const float yaw = EulerDegFromMat(at.rot)[2];
        CHECK(std::abs(yaw) <= 30.01f);
        widest = std::max(widest, std::abs(yaw));
        CHECK(r.sim->Part(0).speed == doctest::Approx(3));
        xs.insert(at.pos[0]);
        r.sim->Reset(seed);
        CHECK(r.sim->PartPose(0).pos == at.pos);
    }
    CHECK(xs.size() > 190);
    CHECK(widest > 25);
}

TEST_CASE("Many robots are scored like one, and the totals add up") {
    ProjectData p = Template(ProjectTemplateKind::GroundRoverMaze);
    p.sim.max_episode_sec = 2;
    p.triggers[1].pos = p.triggers[0].pos;
    p.triggers[1].pos[0] += 4;  // the goal, close by and straight ahead
    p.triggers[0].half_extents = {0, 0, 0};
    p.triggers[0].yaw_jitter_deg = 0;
    std::string err;
    const auto pool = RobotPool::Create(p, 4, 2, err);
    REQUIRE_MESSAGE(pool, err);
    Run single(p);
    single.sim->Reset(RobotPool::Seed(2, 1));
    single.judge.Start(*single.sim);
    single.sim->SetCommand(0, 100);
    single.sim->SetCommand(1, 100);
    const uint32_t ids[] = {2};
    std::vector<float> actions(8, 0.0f);
    actions[2] = actions[3] = 1.0f;
    float reward = 0;
    while (!single.judge.Over()) {
        const float expected = single.Decision().Total();
        pool->Step(actions);
        CHECK(pool->Results()[1].reward == expected);
        reward += expected;
        CHECK(pool->Results()[1].ended == single.judge.Over());
    }
    CHECK(single.judge.Event()->end == EpisodeEnd::Goal);
    CHECK(pool->Results()[1].end == EpisodeEnd::Goal);
    CHECK(reward == doctest::Approx(single.judge.Sum().Total()));
    CHECK(reward > 90);
    CHECK(pool->Sum().goals == 1);
    CHECK(pool->Sum().recent_score == doctest::Approx(reward));
    CHECK(pool->Sum().recent_goals == 1);
    pool->Watch(ids);
    std::vector<Episode> episodes;
    for (int i = 0; i < 300 && episodes.empty(); ++i) {
        pool->Step(actions);
        episodes = pool->TakeRecordings();
    }
    REQUIRE(episodes.size() == 1);
    CHECK(episodes[0].end == EpisodeEnd::Goal);
    CHECK(episodes[0].score > 90);
    const auto sum = pool->Sum();
    CHECK(sum.episodes >= sum.goals + sum.crashes);
    CHECK(sum.recent_goals < 1);  // the others stood still
}

namespace {

ProjectData WithGoal(ProjectData p, Vec3 at) {
    AddTrigger(p, TriggerKind::GoalZone, at);
    p.triggers.back().half_extents = {1, 1, 0.3f};
    return p;
}

// When it is reached, or nothing within `seconds`.
std::optional<double> GoalAfter(const ProjectData& p, double seconds) {
    const Run run(p);
    while (run.sim->Time() < seconds) {
        REQUIRE(run.sim->Step());
        if (const auto event = run.sim->Event(); event && event->end == EpisodeEnd::Goal) return run.sim->Time();
    }
    return std::nullopt;
}

std::string AddBall(ProjectData& p, Vec3 at) {
    const std::string id = AddObstacle(p, ProxyShape::Box, at);
    auto& o = p.obstacles.back();
    o.transform = {};
    o.transform.pos = at;
    o.half_extents = {0.1f, 0.1f, 0.1f};
    o.proxy_center = {0, 0, 0};
    o.mass = 0.5f;
    return id;
}

}  // namespace

TEST_CASE("A goal can ask for being slow, upright and staying") {
    // It falls into the zone from half a metre above it, and comes to rest there.
    ProjectData p = WithGoal(BoxRobot(1), {0, 0, 0.3f});
    p.parts[0].touch_ground = TouchRule::Allowed;
    const auto any = GoalAfter(p, 3);
    REQUIRE(any);
    p.triggers.back().max_speed = 0.2f;
    const auto slow = GoalAfter(p, 3);
    REQUIRE(slow);
    CHECK(*slow > *any + 0.1);
    p.triggers.back().hold_sec = 1;
    const auto stays = GoalAfter(p, 3);
    REQUIRE(stays);
    CHECK(*stays == doctest::Approx(*slow + 1).epsilon(0.1));
    p.triggers.back().max_tilt_deg = 10;
    CHECK(GoalAfter(p, 3));
    // Lying on its side is not how it was built.
    p.triggers.front().tilt_jitter_deg = 0;
    const auto run = Run(p);
    CHECK(run.sim->Motion().lean == doctest::Approx(0));
}

TEST_CASE("Touching too fast is a crash, even where touching is allowed") {
    ProjectData p = BoxRobot(1.2f);  // hits the ground with about 4.4 m/s
    p.parts[0].touch_ground = TouchRule::Allowed;
    const auto ends = [&] {
        Run run(p);
        while (run.sim->Time() < 2 && !run.sim->Event()) REQUIRE(run.sim->Step());
        return run.sim->Event();
    };
    CHECK(!ends());
    p.rewards.hard_landing = 6;
    CHECK(!ends());
    p.rewards.hard_landing = 3;
    REQUIRE(ends());
    CHECK(ends()->end == EpisodeEnd::HardLanding);
    CHECK(IsCrash(ends()->end));
    CHECK(!EventText(*ends()).empty());
}

TEST_CASE("An episode can start falling, leaning and at one of several places") {
    ProjectData p = BoxRobot(5);
    p.triggers[0].fall_speed = 3;
    p.triggers[0].tilt_jitter_deg = 20;
    AddTrigger(p, TriggerKind::SpawnPoint, {10, 0, 5});
    p.triggers.back().half_extents = {0, 0, 0};
    const Run run(p);
    CHECK(run.sim->PartPose(0).pos[0] == doctest::Approx(0));
    CHECK(run.sim->Motion().lean == doctest::Approx(0));
    int first = 0, second = 0;
    float most = 0;
    for (uint32_t seed = 1; seed <= 60; ++seed) {
        run.sim->Reset(seed);
        const Rigid at = run.sim->PartPose(0);
        const bool here = at.pos[0] < 5;
        ++(here ? first : second);
        const float lean = std::acos(std::min(1.0f, at.rot[2][2])) * 57.29578f;
        if (here) most = std::max(most, lean);
        else CHECK(lean < 0.1f);
        CHECK(run.sim->Part(0).speed == doctest::Approx(here ? 3 : 0));
        run.sim->Reset(seed);
        CHECK(run.sim->PartPose(0).pos == at.pos);  // the same seed, the same start
    }
    CHECK(first > 15);
    CHECK(second > 15);
    CHECK(most > 10);
    CHECK(most <= 20.1f);
}

TEST_CASE("A fixed robot stays where it is") {
    ProjectData p = BoxRobot(2);
    p.triggers[0].half_extents = {1, 1, 1};
    p.triggers[0].yaw_jitter_deg = 90;
    p.triggers[0].initial_speed = 5;
    p.robot_fixed = true;
    const Run run(p);
    for (const uint32_t seed : {0u, 1u, 2u}) {
        run.sim->Reset(seed);
        for (int i = 0; i < 200; ++i) REQUIRE(run.sim->Step());
        const Vec3 at = run.sim->PartPose(0).pos;
        CHECK(at[0] == doctest::Approx(0));
        CHECK(at[2] == doctest::Approx(2));
        CHECK(!run.sim->Event());
    }
    ProjectData now = p;
    now.robot_fixed = false;
    CHECK(ChangesSince(p, now).size() == 1);
}

TEST_CASE("Pace pays the most at its speed, and next to nothing for standing") {
    const auto pays = [](float speed) {
        ProjectData p = BoxRobot(50);
        p.triggers[0].initial_speed = speed;
        p.rewards.pace = 1;
        p.rewards.pace_speed = 2;
        return Run(p).Decision().pace;
    };
    CHECK(pays(2) == doctest::Approx(1).epsilon(0.02));
    CHECK(pays(0) < 0.05f);
    CHECK(pays(-2) < 0.01f);
    CHECK(pays(5) < 0.05f);
}

TEST_CASE("Objects can be what has to reach the goal") {
    ProjectData p = WithGoal(BoxRobot(0.2f), {5, 0, 0.3f});
    p.parts[0].touch_ground = TouchRule::Allowed;
    p.triggers.back().for_objects = true;
    const std::string far = AddBall(p, {3, 0, 0.1f}), done = AddBall(p, {5, 0, 0.1f});
    p.rewards.goal_bonus = 100;
    p.rewards.object_bonus = 10;
    p.rewards.progress = 1;
    p.rewards.lift = 1;
    AddSensor(p, SensorKind::ObjectTracker, p.parts[0].id);
    auto& tracker = p.sensors.back();
    tracker.target_id = kNextObject;
    tracker.pos = {0, 0, 0};
    tracker.rot_deg = {0, 0, 0};
    CHECK(FollowsNext(tracker));
    CHECK(HasTarget(p, tracker));
    {
        Run run(p);
        ObjectsState state = run.sim->Objects();
        CHECK(state.total == 2);
        CHECK(state.done == 1);
        CHECK(state.distance == doctest::Approx(2).epsilon(0.05));
        REQUIRE(state.reach);
        CHECK(*state.reach == doctest::Approx(3).epsilon(0.05));  // not the one that is there already
        CHECK(!run.sim->WayToGoal());
        run.Decision();
        CHECK(!run.sim->Event());  // the robot being anywhere does not count
        CHECK(run.judge.Sum().progress == doctest::Approx(0).epsilon(0.01));
    }
    // Both in there: reached.
    ProjectData both = p;
    for (auto& o : both.obstacles) if (o.id == far) o.transform.pos = {5.5f, 0, 0.1f};
    Run run(both);
    run.ToEnd();
    CHECK(run.judge.Event()->end == EpisodeEnd::Goal);
    CHECK(run.judge.Sum().goal == 100);
    // A hidden one does not have to get there.
    ProjectData hidden = p;
    for (auto& o : hidden.obstacles) if (o.id == far) o.hidden = true;
    Run fewer(hidden);
    fewer.ToEnd();
    CHECK(fewer.judge.Event()->end == EpisodeEnd::Goal);
    // One that falls in from above is paid for, and one that falls to the ground is lost.
    ProjectData falls = p;
    for (auto& o : falls.obstacles) if (o.id == far) o.transform.pos = {5, 0, 1};
    Run in(falls);
    in.ToEnd();
    CHECK(in.judge.Event()->end == EpisodeEnd::Goal);
    CHECK(in.judge.Sum().objects == doctest::Approx(10));
    for (auto& o : falls.obstacles) if (o.id == far) o.transform.pos = {3, 0, 1};
    Run lost(falls);
    lost.ToEnd();
    CHECK(lost.judge.Event()->end == EpisodeEnd::ObjectLost);

    // They start somewhere else every time, and only as far away as they may.
    p.obstacles.front().start_jitter = {0.5f, 0, 0};
    const Run jitter(p);
    float least = 100, most = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        jitter.sim->Reset(seed);
        const Vec3 at = jitter.sim->ObstaclePose(0).pos;
        least = std::min(least, at[0]);
        most = std::max(most, at[0]);
        CHECK(at[1] == doctest::Approx(0));
    }
    CHECK(least > 2.49f);
    CHECK(most < 3.51f);
    CHECK(most - least > 0.6f);

    // Saved and opened again, all of it is the same.
    p.robot_fixed = true;
    p.rewards.hard_landing = 2;
    p.rewards.reach = 3;
    ProjectData again;
    std::string err;
    REQUIRE_MESSAGE(ProjectFromJson(ProjectToJson(p), again, err), err);
    CHECK(again.robot_fixed);
    CHECK(again.triggers.back().for_objects);
    CHECK(again.sensors.back().target_id == kNextObject);
    CHECK(again.obstacles.front().start_jitter == p.obstacles.front().start_jitter);
    CHECK(ProjectToJson(again) == ProjectToJson(p));
    (void)done;
}

TEST_CASE("A turned zone counts where it is drawn") {
    // 4 m long and thin. The robot stands 1.5 m to the side of its middle.
    ProjectData p = BoxRobot(1);
    Zone(p, TriggerKind::GoalZone, {0, -1.5f, 1}, {2, 0.1f, 0.5f});
    CHECK(!Run(p).sim->Event());
    p.triggers.back().rot_deg = {0, 0, 90};
    REQUIRE(Run(p).sim->Event());
    CHECK(Run(p).sim->Event()->end == EpisodeEnd::Goal);
    p.triggers.back().kind = TriggerKind::KillZone;
    CHECK(Run(p).sim->Event()->end == EpisodeEnd::KillZone);
    // Also when what turns it is the container it is in.
    p.triggers.back().rot_deg = {0, 0, 0};
    CHECK(!Run(p).sim->Event());
    const std::string box = AddContainer(p, "");
    REQUIRE(MoveEntity(p, p.triggers.back().id, box));
    p.containers.back().transform.rot_deg = {0, 0, 90};
    p.triggers.back().pos = {-1.5f, 0, 1};
    CHECK(Run(p).sim->Event());

    // An object counts with its middle.
    ProjectData objects = BoxRobot(1);
    Zone(objects, TriggerKind::GoalZone, {5, 0, 0}, {2, 0.3f, 1});
    objects.triggers.back().for_objects = true;
    AddBall(objects, {5, 1.5f, 0.1f});
    CHECK(Run(objects).sim->Objects().done == 0);
    objects.triggers.back().rot_deg = {0, 0, 90};
    CHECK(Run(objects).sim->Objects().done == 1);
}

TEST_CASE("A turned spawn point turns the robot, its speed and where it starts") {
    ProjectData p = BoxRobot(5);
    p.triggers[0].initial_speed = 3;
    p.triggers[0].rot_deg = {0, 0, 90};
    p.triggers[0].half_extents = {4, 0, 0};
    const Run run(p);
    const Vec3 ahead = run.sim->PartPose(0).rot * Vec3{1, 0, 0};
    CHECK(ahead[1] == doctest::Approx(1));
    float farthest = 0;
    for (uint32_t seed = 0; seed < 30; ++seed) {
        run.sim->Reset(seed);
        const Vec3 at = run.sim->PartPose(0).pos;
        CHECK(std::abs(at[0]) < 0.01f);  // the box is long along Y now
        farthest = std::max(farthest, std::abs(at[1]));
        for (int i = 0; i < 5; ++i) REQUIRE(run.sim->Step());
        const Vec3 moved = run.sim->PartPose(0).pos - at;
        CHECK(moved[1] > 0);
        CHECK(std::abs(moved[0]) < 0.001f);
    }
    CHECK(farthest > 2);
    CHECK(farthest <= 4.01f);
    // One that starts leaning is not upright, however it was built.
    p.robot_pose.rot_deg = {0, 0, 30};
    p.triggers[0].rot_deg = {90, 0, 0};
    CHECK(Run(p).sim->Motion().lean == doctest::Approx(0.5).epsilon(0.01));
}

TEST_CASE("Zones of older projects stay as they were, also in a turned container") {
    ProjectData p = BoxRobot(1);
    Zone(p, TriggerKind::GoalZone, {3, 0, 1}, {2, 0.1f, 0.5f});
    const std::string box = AddContainer(p, "");
    REQUIRE(MoveEntity(p, p.triggers.back().id, box));
    p.containers.back().transform.rot_deg = {10, 20, 90};
    p.triggers.back().rot_deg = {0, 0, 45};
    auto doc = ProjectToJson(p);
    ProjectData back;
    std::string err;
    REQUIRE_MESSAGE(ProjectFromJson(doc, back, err), err);
    CHECK(back.triggers.back().rot_deg == Vec3{0, 0, 45});
    const Vec3 at = EntityFrame(p, p.triggers.back().id)->pos;

    for (auto& t : doc["environment"]["triggers"]) t.erase("rot_deg");
    REQUIRE_MESSAGE(ProjectFromJson(doc, back, err), err);
    CHECK(back.triggers.front().rot_deg == Vec3{0, 0, 0});
    const Rigid zone = *EntityFrame(back, back.triggers.back().id);
    for (size_t i = 0; i < 3; ++i) {
        CHECK(zone.pos[i] == doctest::Approx(at[i]).epsilon(0.001));
        for (size_t k = 0; k < 3; ++k) CHECK(zone.rot[i][k] == doctest::Approx(i == k ? 1 : 0).epsilon(0.001));
    }
}

TEST_CASE("A project knows which zones it has") {
    ProjectData p = BoxRobot(1);
    CHECK(HasTrigger(p, TriggerKind::SpawnPoint));
    CHECK(!HasTrigger(p, TriggerKind::GoalZone));
    CHECK(!HasObjectGoal(p));
    p = WithGoal(p, {5, 0, 0.3f});
    CHECK(HasVisibleTrigger(p, TriggerKind::GoalZone));
    CHECK(!HasObjectGoal(p));  // the robot has to reach it
    p.triggers.back().for_objects = true;
    CHECK(HasObjectGoal(p));
    p.triggers.back().hidden = true;
    CHECK(HasTrigger(p, TriggerKind::GoalZone));
    CHECK(!HasVisibleTrigger(p, TriggerKind::GoalZone));
}
