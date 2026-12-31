#include "core/graph.h"
#include "core/scoring.h"
#include "core/text.h"
#include "core/torch_code.h"
#include "starter_templates/starter_templates.h"
#include "studio/glb_model.h"
#include "studio/package.h"
#include "studio/view/mounts.h"
#include "tests/agent_helpers.h"
#include "tests/training_helpers.h"

#include <doctest/doctest.h>

#include <cmath>
#include <optional>
#include <random>
#include <set>

using namespace boron;
using namespace boron::core;
using doctest::Approx;
using tests::TempFolder;

namespace {

ProjectData Starter(const TempFolder& dir, ProjectTemplateKind kind) {
    ProjectData p;
    std::string err;
    const auto folder = dir.path / ("starter_" + std::to_string(static_cast<int>(kind)));
    REQUIRE_MESSAGE(studio::CreateNewProjectOnDisk(folder, "Starter", kind, 8, p, err), err);
    return p;
}

std::unique_ptr<Simulation> Run(const ProjectData& p, Driver driver) {
    std::string err;
    auto sim = Simulation::Create(p, driver, err);
    REQUIRE_MESSAGE(sim, err);
    return sim;
}

size_t EngineAt(const ProjectData& p, std::string_view id) {
    for (size_t i = 0; i < p.engines.size(); ++i) if (p.engines[i].id == id) return i;
    FAIL("no such engine");
    return 0;
}

}  // namespace

TEST_CASE("A starter can be trained as it comes") {
    const TempFolder dir;
    for (const auto& [kind, engines] : {std::pair{ProjectTemplateKind::StarterRcPlane, size_t{4}}, {ProjectTemplateKind::GroundRoverMaze, 2}, {ProjectTemplateKind::RocketLanding, 7},
                                        {ProjectTemplateKind::WalkingDuck, 10}, {ProjectTemplateKind::RobotArm, 7}}) {
        const ProjectData p = Starter(dir, kind);
        CAPTURE(p.robot_name);
        for (const auto& issue : CheckGraph(p).issues) FAIL_CHECK(issue.text);
        for (const auto& problem : CheckPhysics(p)) FAIL_CHECK(problem.text);
        CHECK(NetworkEngines(p).size() == engines);
        if (kind != ProjectTemplateKind::RobotArm) for (const auto key : {SignalKind::GoalDirection, SignalKind::GoalDistance}) CHECK(FindSignalPin(p, kRobotId, key) != 0);
        tests::PlainProject alone;
        alone.p = p;
        const std::string stands = alone.Read("world.check");
        CHECK_MESSAGE(stands.find("Nothing floats") == 0, stands);
        for (const auto& s : p.sensors) CHECK(FindSignalPin(p, s.id, SignalKind::Reading) != 0);
        // Built at one end of its way, a servo would not react to half of what the network says.
        for (const auto* e : NetworkEngines(p)) if (GoesToPosition(*e)) CHECK_MESSAGE((e->range_min < 0 && e->range_max > 0), e->name);
        std::string err;
        CHECK_MESSAGE(WriteTorchCode(p, err), err);
        CHECK(CrashWithoutDriving(p) == "");
        // Saved and opened again, it is the same.
        ProjectData again;
        REQUIRE_MESSAGE(studio::LoadProjectFromDisk(p.project_dir, again, err), err);
        CHECK(ChangesSince(p, again).empty());
        CHECK(CheckGraph(again).issues.empty());
        // No start is inside of something, or at the goal already.
        const auto sim = Run(p, Driver::Network);
        for (uint32_t seed = 1; seed <= 300; ++seed) {
            sim->Reset(seed);
            const auto event = sim->Event();
            if (event) FAIL_CHECK("start ", seed, ": ", EventText(*event));
        }
    }
}

TEST_CASE("Every starter has its own terrain, and what stands on it touches it") {
    const TempFolder dir;
    std::set<LandscapeKind> terrains;
    for (const auto* starter : starter_templates::AllStarters()) {
        const ProjectData p = Starter(dir, starter->kind);
        CAPTURE(p.robot_name);
        terrains.insert(p.landscape);
        for (const auto& o : p.obstacles) {
            const auto box = BoundsOf(p, o.id);
            if (!box || !(o.name.starts_with("Wall") || o.name.starts_with("Pole") || o.name.starts_with("Table_Leg") || o.name == "Landing_Pad")) continue;
            CAPTURE(o.name);
            const float ground = TerrainHeightAt(p, 0.5f * (box->lo[0] + box->hi[0]), 0.5f * (box->lo[1] + box->hi[1]));
            CHECK(box->lo[2] <= ground + 0.02f);
            CHECK(box->lo[2] >= ground - 0.2f);
        }
        const Vec3 start = SpawnPose(p).pos;
        CHECK(p.robot_pose.pos == start);
        CHECK(std::abs(TerrainHeightAt(p, start[0], start[1])) < 0.01f);
    }
    CHECK(terrains.size() == starter_templates::AllStarters().size());
}

TEST_CASE("Every starter describes itself") {
    const TempFolder dir;
    std::set<std::string_view> names;
    for (const auto* starter : starter_templates::AllStarters()) {
        const std::string_view saved = NameOf(starter->kind);
        CAPTURE(saved);
        CHECK(!saved.empty());
        CHECK(names.insert(saved).second);
        CHECK(starter_templates::Find(starter->kind) == starter);
        CHECK(starter_templates::Find(ProjectOrigin::FromSaved(std::string(saved))) == starter);
        for (const char* key : {starter->title, starter->about, starter->chips[0], starter->chips[1]}) CHECK(!std::string_view(Word(key)).empty());
        const ProjectData p = Starter(dir, starter->kind);
        CHECK(p.made_from.Is(starter->kind));
        CHECK(starter_templates::ShownFirst(p).size() == (starter->shown_first ? 1 : 0));
    }
    CHECK(starter_templates::Find(ProjectTemplateKind::EmptyArena) == nullptr);
    CHECK(starter_templates::Find(ProjectOrigin::FromSaved("empty_arena")) == nullptr);
}

TEST_CASE("What a starter shows first is in it") {
    const TempFolder dir;
    ProjectData p = Starter(dir, ProjectTemplateKind::StarterRcPlane);
    REQUIRE(starter_templates::ShownFirst(p).size() == 1);
    CHECK(ChildrenOf(p, starter_templates::ShownFirst(p).front()).size() == 18);
    // Without the poles, as in projects made before there were any, it is the robot.
    p.containers.clear();
    CHECK(starter_templates::ShownFirst(p).empty());
}

TEST_CASE("A 3D model fits the parts of its starter") {
    const TempFolder dir;
    for (const auto* starter : starter_templates::AllStarters()) {
        const ProjectData p = Starter(dir, starter->kind);
        CAPTURE(p.robot_name);
        const std::string file = starter->model ? starter->model : "";
        if (file.empty()) {
            for (const auto& part : p.parts) CHECK(part.glb_relpath.empty());
            continue;
        }
        studio::GlbModel model;
        std::string err;
        REQUIRE_MESSAGE(studio::LoadGlb(std::filesystem::path(p.project_dir) / "assets" / file, model, err), err);
        CHECK(model.triangles < 100'000);
        CHECK(model.file_bytes < 5'000'000);
        CHECK(studio::MissingModels(p).empty());
        REQUIRE(model.nodes.size() == p.parts.size());
        for (const auto& part : p.parts) {
            CAPTURE(part.name);
            CHECK(part.glb_relpath == "assets/" + file);
            const studio::GlbNode* node = model.FindNode(part.glb_node);
            REQUIRE(node);
            CHECK(node->name == part.name);
            const Rigid at = PartInRoot(p, part);
            CHECK(Length(node->pose.pos - at.pos) < 0.002f);
            const Mat3 turned = Transposed(node->pose.rot) * at.rot;
            CHECK(turned[0][0] + turned[1][1] + turned[2][2] > 2.9999f);
            // What it hits things with is about where it is drawn.
            const Vec3 middle = studio::FromGlm((node->lo + node->hi) * 0.5f);
            CHECK(Length(middle - part.proxy_center) < 0.5f * glm::length(node->hi - node->lo));
        }
    }
}

TEST_CASE("The hand holds a ball by chance often enough to learn it") {
    const TempFolder dir;
    const ProjectData p = Starter(dir, ProjectTemplateKind::RobotArm);
    const auto sim = Run(p, Driver::Network);
    size_t l = 0, r = 0, ball = 0;
    for (size_t i = 0; i < p.parts.size(); ++i) {
        if (p.parts[i].id == "part_finger_l") l = i;
        if (p.parts[i].id == "part_finger_r") r = i;
    }
    while (p.obstacles[ball].id != "obs_ball_1") ++ball;
    std::mt19937 random(3);
    std::normal_distribution<float> tries(0, 0.6f);  // as a new network does
    int held = 0, looks = 0;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        sim->Reset(seed);
        const Vec3 at = sim->ObstaclePose(ball).pos;
        double next = 0;
        while (sim->Time() < 5) {
            constexpr float kUpper = 0.42f, kFore = 0.4f, kRadToDeg = 57.29578f;
            const float out = std::hypot(at[0], at[1]), up = (sim->Time() < 1.5 ? 0.45f : 0.335f) + 0.276f - 0.36f, away = std::hypot(out, up);
            const float upper = std::atan2(up, out) + std::acos((kUpper * kUpper + away * away - kFore * kFore) / (2 * kUpper * away));
            const float down = -std::atan2(up - kUpper * std::sin(upper), out - kUpper * std::cos(upper));
            sim->SetCommand(EngineAt(p, "eng_joint_1"), std::atan2(at[1], at[0]) * kRadToDeg);
            sim->SetCommand(EngineAt(p, "eng_joint_2"), 83 - upper * kRadToDeg);
            sim->SetCommand(EngineAt(p, "eng_joint_4"), (down + upper) * kRadToDeg - 80);
            sim->SetCommand(EngineAt(p, "eng_joint_6"), -3 - down * kRadToDeg);
            if (sim->Time() >= next) {
                next += 0.04;
                sim->SetAction(EngineAt(p, "eng_grip"), tries(random));
                if (sim->Time() > 2.5) ++looks, held += sim->Part(l).touching && sim->Part(r).touching;
            }
            REQUIRE(sim->Step());
        }
    }
    MESSAGE("held ", 100 * held / looks, " % of the time");
    CHECK(held > looks / 20);
}

TEST_CASE("The markers on a small part do not hide it") {
    const TempFolder dir;
    const ProjectData p = Starter(dir, ProjectTemplateKind::RobotArm);
    std::vector<Rigid> parts;
    for (const auto& part : p.parts) parts.push_back(PartInRoot(p, part));
    const auto mounts = studio::MountsOf(p, parts);
    REQUIRE(mounts.size() == p.engines.size() + p.sensors.size());
    const float usual = studio::MountSize(p, parts);
    CHECK(mounts[EngineAt(p, "eng_grip")].size < 0.5f * usual);
    // The trackers sit between the finger tips. A large marker there looks as if it pushed the balls.
    for (const auto& m : mounts) if (m.kind == EntityKind::Sensor) CHECK(m.size < 0.03f);
}

TEST_CASE("The plane is steered by its three rudders") {
    const TempFolder dir;
    ProjectData p = Starter(dir, ProjectTemplateKind::StarterRcPlane);
    p.sim.base_wind = {0, 0, 0};
    p.sim.wind_gust_amplitude = 0;
    const size_t left = EngineAt(p, "eng_aileron_l"), right = EngineAt(p, "eng_aileron_r"), elevator = EngineAt(p, "eng_elevator"), rudder = EngineAt(p, "eng_rudder");
    // How far it has turned around its own axes a moment after a small push at one of them.
    const auto turned = [&](size_t engine, float command) {
        const auto sim = Run(p, Driver::Network);
        const Rigid before = sim->PartPose(0);
        sim->SetAction(engine, command);
        while (sim->Time() < 0.3) REQUIRE(sim->Step());
        const Mat3 now = Transposed(before.rot) * sim->PartPose(0).rot;
        return Vec3{now[2][1], -now[2][0], now[1][0]};  // roll, pitch, yaw while small
    };
    const Vec3 still = turned(elevator, 0);
    for (const auto& [engine, axis] : {std::pair{left, size_t{0}}, {elevator, size_t{1}}, {rudder, size_t{2}}}) {
        CAPTURE(axis);
        const float one = turned(engine, 0.3f)[axis] - still[axis], other = turned(engine, -0.3f)[axis] - still[axis];
        CHECK(std::abs(one) > 0.02f);
        CHECK(one * other < 0);
    }
    // One aileron goes up while the other one goes down.
    const auto sim = Run(p, Driver::Hand);
    sim->SetCommand(left, 20);
    while (sim->Time() < 0.2) REQUIRE(sim->Step());
    CHECK(sim->Engine(left).position == Approx(20).epsilon(0.1));
    CHECK(sim->Engine(right).position == Approx(-20).epsilon(0.1));
}

TEST_CASE("The plane stays in the air by itself with a little power") {
    const TempFolder dir;
    ProjectData p = Starter(dir, ProjectTemplateKind::StarterRcPlane);
    p.sim.base_wind = {0, 0, 0};
    p.sim.wind_gust_amplitude = 0;
    p.triggers[0].yaw_jitter_deg = 0;
    p.obstacles.clear();
    const auto sim = Run(p, Driver::Hand);
    sim->SetCommand(EngineAt(p, "eng_nose_thruster"), 20);
    const float start = sim->PartPose(0).pos[2];
    float lowest = start, upright = 1;
    while (sim->Time() < 5) {
        REQUIRE(sim->Step());
        lowest = std::min(lowest, sim->PartPose(0).pos[2]);
        upright = std::min(upright, sim->PartPose(0).rot[2][2]);
    }
    MESSAGE("start ", start, " m, lowest ", lowest, " m, end ", sim->PartPose(0).pos[2], " m, ", sim->PartPose(0).pos[0] + 40, " m ahead, upright ", upright);
    CHECK(lowest > start - 5);
    CHECK(upright > 0.5f);
}

TEST_CASE("The plane can fly through the poles to the goal") {
    const TempFolder dir;
    const ProjectData p = Starter(dir, ProjectTemplateKind::StarterRcPlane);
    const auto sim = Run(p, Driver::Hand);
    const size_t power = EngineAt(p, "eng_nose_thruster"), aileron = EngineAt(p, "eng_aileron_l"), elevator = EngineAt(p, "eng_elevator");
    // The middle of the gaps, row by row, in the wind of the starter and from its own starts.
    const Vec3 way[] = {{-25, 0, 5}, {-12.5f, 3, 5}, {0, 0, 5}, {11.5f, 3, 5}, {23, 0, 5}, {60, 0, 5}};
    int through = 0;
    for (uint32_t seed = 1; seed <= 24; ++seed) {
        sim->Reset(seed);
        Rigid last = sim->PartPose(0);
        std::optional<RobotEvent> event;
        while (sim->Time() < 12 && !(event = sim->Event())) {
            const Rigid at = sim->PartPose(0);
            const auto dt = static_cast<float>(sim->TimeStep());
            const Vec3 moved = at.pos - last.pos;
            const Mat3 turned = Transposed(last.rot) * at.rot;
            const float roll_speed = turned[2][1] / dt, pitch_speed = -turned[2][0] / dt;
            last = at;
            // A point 11 m ahead on the way.
            const float ahead = at.pos[0] + 11;
            float side = way[0][1];
            for (size_t i = 1; i < std::size(way); ++i) {
                if (ahead < way[i - 1][0]) break;
                side = std::lerp(way[i - 1][1], way[i][1], std::clamp((ahead - way[i - 1][0]) / (way[i][0] - way[i - 1][0]), 0.0f, 1.0f));
            }
            const float turn = std::atan2(side - at.pos[1], 11.0f) - std::atan2(moved[1], std::max(moved[0], 1e-6f));
            const float roll = std::atan2(at.rot[2][1], at.rot[2][2]), climb = std::atan2(moved[2], std::max(moved[0], 1e-6f));
            const float bank = std::clamp(-1.9f * turn, -0.95f, 0.95f);  // to the left is below 0
            const float up = std::clamp(0.15f * (5 - at.pos[2]), -0.3f, 0.3f) - climb;
            sim->SetCommand(power, 19);
            sim->SetCommand(aileron, std::clamp(2 * roll_speed - 45 * (bank - roll), -25.0f, 25.0f));
            sim->SetCommand(elevator, std::clamp(50 * up + 13 * std::abs(roll) + pitch_speed, -25.0f, 25.0f));
            REQUIRE(sim->Step());
        }
        if (event && event->end == EpisodeEnd::Goal) ++through;
        else MESSAGE("start ", seed, ": ", event ? EventText(*event) : std::string("still flying"), " at ", sim->PartPose(0).pos[0], " ", sim->PartPose(0).pos[1], " ", sim->PartPose(0).pos[2]);
    }
    MESSAGE("reached the goal from ", through, " of 24 starts");
    CHECK(through >= 22);
}

namespace {

// Lets it go on for that long, with what the brain says staying the same. True when nothing ended the episode.
bool Hold(Simulation& sim, float seconds) {
    for (float t = 0; t < seconds; t += static_cast<float>(sim.TimeStep())) {
        if (!sim.Step()) return false;
        if (const auto event = sim.Event()) {
            MESSAGE("ended after ", t, " s: ", EventText(*event));
            return false;
        }
    }
    return true;
}

}  // namespace

TEST_CASE("The rocket is held up by its engine and turned by all of its motors") {
    const TempFolder dir;
    ProjectData p = Starter(dir, ProjectTemplateKind::RocketLanding);
    p.sim.base_wind = {0, 0, 0};
    p.sim.wind_gust_amplitude = 0;
    p.triggers[0].fall_speed = p.triggers[0].initial_speed = 0;
    const size_t main = EngineAt(p, "eng_main");
    const float hover = TotalsOf(p).mass * 9.81f / p.engines[main].max_force;
    CHECK(hover > 0.3f);
    CHECK(hover < 0.6f);
    // Where its top goes, and how high it is, after a second.
    const auto after = [&](std::string_view engine) {
        const auto sim = Run(p, Driver::Network);
        const float before = sim->PartPose(0).pos[2];
        sim->SetAction(main, hover);
        if (!engine.empty()) sim->SetAction(EngineAt(p, engine), 0.3f);
        CHECK(Hold(*sim, 1));
        const Rigid now = sim->PartPose(0);
        return Vec3{now.rot[0][2], now.rot[1][2], now.pos[2] - before};
    };
    CHECK(std::abs(after("")[2]) < 1);  // the engine needs a moment to get going
    CHECK(after("eng_side_f")[0] < -0.05f);
    CHECK(after("eng_side_b")[0] > 0.05f);
    CHECK(after("eng_side_l")[1] < -0.05f);
    CHECK(after("eng_side_r")[1] > 0.05f);
    CHECK(std::abs(after("eng_tilt_side")[1]) > 0.05f);
    CHECK(std::abs(after("eng_tilt_ahead")[0]) > 0.05f);
}

TEST_CASE("The rocket can land from its starts, and a hard landing is a crash") {
    const TempFolder dir;
    const ProjectData p = Starter(dir, ProjectTemplateKind::RocketLanding);
    const size_t main = EngineAt(p, "eng_main"), side = EngineAt(p, "eng_tilt_side"), ahead = EngineAt(p, "eng_tilt_ahead");
    const float mass = TotalsOf(p).mass, most = p.engines[main].max_force;
    const auto sim = Run(p, Driver::Network);
    // A pilot written by hand, to know that it can be done.
    int landed = 0;
    constexpr uint32_t kTries = 12;
    for (uint32_t seed = 1; seed <= kTries; ++seed) {
        sim->Reset(seed);
        Rigid before = sim->PartPose(0);
        std::optional<RobotEvent> event;
        const auto dt = static_cast<float>(sim->TimeStep());
        sim->Step();
        while (sim->Time() < static_cast<double>(p.sim.max_episode_sec) && !(event = sim->Event())) {
            const Rigid now = sim->PartPose(0);
            const Vec3 speed = (now.pos - before.pos) * (1 / dt);
            const Mat3 turned = Transposed(before.rot) * now.rot;
            const Vec3 spin = Vec3{turned[2][1], turned[0][2], turned[1][0]} * (1 / dt);
            before = now;
            const float height = now.pos[2] - 2.26f;
            Vec3 want = {0, 0, 9.81f};
            for (size_t k = 0; k < 2; ++k) want[k] = std::clamp(-0.4f * now.pos[k] - 1.2f * speed[k], -2.0f, 2.0f);
            const Vec3 lean = Transposed(now.rot) * Normalized(want);  // where up should be, as the rocket sees it
            sim->SetAction(side, 8 * lean[1] + 5 * spin[0]);
            sim->SetAction(ahead, -8 * lean[0] + 5 * spin[1]);
            const float fall = -std::min(7.0f, std::sqrt(2 * 3 * std::max(height - 0.5f, 0.0f)) + 0.4f);
            sim->SetAction(main, height < 0.02f ? 0 : mass * (9.81f + 4 * (fall - speed[2])) / most);
            REQUIRE(sim->Step());
        }
        if (event && event->end == EpisodeEnd::Goal) ++landed;
        else MESSAGE("start ", seed, ": ", event ? EventText(*event) : std::string("time is up"), " at ", sim->Time(), " s, ", before.pos[0], " ", before.pos[1], " ", before.pos[2]);
    }
    CHECK(landed == kTries);

    sim->Reset(1);
    while (!sim->Event() && sim->Time() < 20) REQUIRE(sim->Step());
    REQUIRE(sim->Event());
    CHECK(IsCrash(sim->Event()->end));
}

TEST_CASE("The duck stands, on all four grounds, and can crouch") {
    const TempFolder dir;
    const ProjectData p = Starter(dir, ProjectTemplateKind::WalkingDuck);
    const auto sim = Run(p, Driver::Network);
    std::set<int> lanes;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        sim->Reset(seed);
        lanes.insert(static_cast<int>(std::floor(sim->PartPose(0).pos[1] / 7)));
        CHECK(Hold(*sim, 2));
        CHECK(sim->Motion().lean < 0.01f);
    }
    CHECK(lanes.size() == 4);
    // Half a crouch: the hips and ankles go half as far as the knees.
    const float standing = sim->PartPose(0).pos[2];
    for (int i = 1; i <= 50; ++i) {
        const float bend = 18 * static_cast<float>(i) / 50;
        for (const char* side : {"l", "r"}) {
            sim->SetCommand(EngineAt(p, std::string("eng_hip_") + side), bend);
            sim->SetCommand(EngineAt(p, std::string("eng_knee_") + side), -2 * bend);
            sim->SetCommand(EngineAt(p, std::string("eng_ankle_") + side), bend);
        }
        CHECK(Hold(*sim, 0.02f));
    }
    CHECK(Hold(*sim, 2));
    CHECK(sim->PartPose(0).pos[2] < standing - 0.01f);
    // Falls over once it cannot hold itself: that ends the episode.
    for (const char* id : {"eng_ankle_l", "eng_ankle_r"}) sim->SetAction(EngineAt(p, id), -1);
    while (!sim->Event() && sim->Time() < 20) REQUIRE(sim->Step());
    REQUIRE(sim->Event());
    CHECK(IsCrash(sim->Event()->end));
}

TEST_CASE("The arm can put all four balls into the basket, and a ball on the floor ends it") {
    const TempFolder dir;
    const ProjectData p = Starter(dir, ProjectTemplateKind::RobotArm);
    const auto sim = Run(p, Driver::Network);
    const auto to = [&](const char* id, float value) { sim->SetCommand(EngineAt(p, id), value); };
    constexpr float kRadToDeg = 57.29578f;
    // Puts the place between the finger tips there, with the hand pointing down.
    const auto reach = [&](Vec3 at) {
        constexpr float kUpper = 0.42f, kFore = 0.4f, kLean = 7, kBend = 80;  // the last two: how it starts
        const float out = std::hypot(at[0], at[1]), up = at[2] + 0.276f - 0.36f, away = std::hypot(out, up);
        const float upper = std::atan2(up, out) + std::acos((kUpper * kUpper + away * away - kFore * kFore) / (2 * kUpper * away));
        const float down = -std::atan2(up - kUpper * std::sin(upper), out - kUpper * std::cos(upper));
        to("eng_joint_1", std::atan2(at[1], at[0]) * kRadToDeg);
        to("eng_joint_2", 90 - upper * kRadToDeg - kLean);
        to("eng_joint_4", (down + upper) * kRadToDeg - kBend);
        to("eng_joint_6", kLean + kBend - 90 - down * kRadToDeg);
    };
    for (uint32_t seed = 1; seed <= 4; ++seed) {
        sim->Reset(seed);
        CAPTURE(seed);
        Judge judge;
        judge.Start(*sim);
        const auto wait = [&](float seconds) {
            const double until = sim->Time() + static_cast<double>(seconds);
            while (sim->Time() < until && !judge.Over()) {
                for (uint32_t i = 0; i < StepsPerDecision(p.sim) && !judge.Event(); ++i) {
                    REQUIRE(sim->Step());
                    judge.Look(*sim);
                }
                judge.Decide(*sim);
            }
        };
        for (size_t i = 0; i < p.obstacles.size(); ++i) {
            if (!(p.obstacles[i].mass > 0) || judge.Over()) continue;
            const Vec3 ball = sim->ObstaclePose(i).pos;
            to("eng_grip", -15);
            reach({ball[0], ball[1], 0.45f});
            wait(1.5f);
            reach({ball[0], ball[1], 0.335f});
            wait(1);
            to("eng_grip", 6);
            wait(0.5f);
            reach({ball[0], ball[1], 0.47f});
            wait(1);
            CHECK_MESSAGE(sim->ObstaclePose(i).pos[2] > 0.4f, "lifts ", p.obstacles[i].name);
            reach({0.5f, 0.24f, 0.47f});
            wait(1.5f);
            reach({0.5f, 0.24f, 0.41f});
            wait(0.7f);
            to("eng_grip", -15);
            wait(0.5f);
        }
        wait(1);
        REQUIRE(judge.Event());
        CHECK_MESSAGE(judge.Event()->end == EpisodeEnd::Goal, EventText(*judge.Event()));
        const Points& sum = judge.Sum();
        MESSAGE("after ", sim->Time(), " s: progress ", sum.progress, " reach ", sum.reach, " lift ", sum.lift, " objects ", sum.objects, " goal ", sum.goal, " total ", sum.Total());
    }

    // One that lies on the floor.
    ProjectData dropped = p;
    for (auto& o : dropped.obstacles) if (o.id == "obs_ball_1") o.transform.pos = {1.2f, 0, 0.5f};
    const auto lost = Run(dropped, Driver::Network);
    while (!lost->Event() && lost->Time() < 3) REQUIRE(lost->Step());
    REQUIRE(lost->Event());
    CHECK(lost->Event()->end == EpisodeEnd::ObjectLost);
}

TEST_CASE("The duck can walk") {
    const TempFolder dir;
    const ProjectData p = Starter(dir, ProjectTemplateKind::WalkingDuck);
    const auto sim = Run(p, Driver::Network);
    // Blind as it is, it trips now and then. It has to get ahead from most starts, and on every kind of ground.
    int walked = 0;
    std::set<int> lanes;
    for (uint32_t seed = 1; seed <= 24; ++seed) {
        sim->Reset(seed);
        const Vec3 from = sim->PartPose(0).pos;
        // The same quick step over and over, one leg half a step after the other, without looking at anything.
        while (sim->Time() < 6 && !sim->Event()) {
            const auto t = static_cast<float>(sim->Time());
            const float beat = 6.2832f * 3.5f * t, grow = std::min(1.0f, t);
            // It leans from one leg to the other. The two motors are mirrored.
            sim->SetCommand(EngineAt(p, "eng_hip_side_l"), 8 * grow * std::sin(beat));
            sim->SetCommand(EngineAt(p, "eng_hip_side_r"), -8 * grow * std::sin(beat));
            for (const auto& [side, late] : {std::pair{"l", 0.0f}, {"r", 3.14159f}}) {
                const float phase = beat + late;
                const float swing = -17 * grow * std::sin(phase), lift = 30 * grow * std::max(0.0f, std::cos(phase));
                sim->SetCommand(EngineAt(p, std::string("eng_hip_") + side), swing + 0.5f * lift);
                sim->SetCommand(EngineAt(p, std::string("eng_knee_") + side), -lift);
                sim->SetCommand(EngineAt(p, std::string("eng_ankle_") + side), -swing + 0.5f * lift);
            }
            REQUIRE(sim->Step());
        }
        if (sim->Event() || sim->PartPose(0).pos[0] - from[0] < 0.8f) continue;
        ++walked;
        lanes.insert(static_cast<int>(std::floor(from[1] / 7)));
    }
    MESSAGE("walked from ", walked, " of 24 starts, on ", lanes.size(), " kinds of ground");
    CHECK(walked >= 16);
    CHECK(lanes.size() == 4);
}
