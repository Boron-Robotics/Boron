#include "core/components/sensor_kinds.h"
#include "core/math3d.h"
#include "core/scene_json.h"
#include "core/scene_ops.h"
#include "core/simulation.h"
#include "tests/robot_helpers.h"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <functional>

using namespace boron;
using namespace boron::core;
using doctest::Approx;

// What the sensors get wrong is what the data sheets of real ones say.

namespace {

// A box that hangs still in the air and looks along +X at a wide wall.
struct Lab {
    ProjectData p;
    std::string body;
    explicit Lab(SensorKind kind, float wall_at = 5) {
        p.terrain_heights.assign(static_cast<size_t>(p.terrain_width) * p.terrain_height, 0.0f);
        AddTrigger(p, TriggerKind::SpawnPoint, {0, 0, 40});
        p.triggers[0].half_extents = {0, 0, 0};
        p.triggers[0].pos = {0, 0, 40};
        body = tests::AddPart(p);
        p.parts[0].half_extents = {0.02f, 0.02f, 0.02f};
        p.parts[0].mass = 2;
        p.parts[0].air_drag = 0;
        p.sim.gravity = {0, 0, 0};
        AddObstacle(p, ProxyShape::Box, {0, 0, 0});
        p.obstacles[0].half_extents = {0.5f, 30, 30};
        p.obstacles[0].mass = 0;
        PutWall(wall_at);
        AddSensor(p, kind, body);
        S().pos = {0, 0, 0};
        S().rot_deg = {0, 0, 0};
    }
    SensorMount& S() { return p.sensors[0]; }
    void PutWall(float at) { p.obstacles[0].transform.pos = {at + 0.5f, 0, 40}; }
    std::unique_ptr<Simulation> Sim(uint32_t seed = 0) const {
        std::string err;
        auto sim = Simulation::Create(p, Driver::Network, err);
        REQUIRE_MESSAGE(sim, err);
        if (seed) sim->Reset(seed);
        return sim;
    }
    SensorReading Now() const { return Sim()->Sensor(0); }
    // Without errors, but as far as it was.
    void Perfect() { ApplyPreset(S(), kPerfect); }
};

bool SeesAnything(const SensorReading& now) {
    return std::any_of(now.rays.begin(), now.rays.end(), [](const auto& ray) { return ray.hit; });
}

void Go(Simulation& sim, double seconds) {
    const double end = sim.Time() + seconds;
    while (sim.Time() < end - 1e-9) REQUIRE(sim.Step());
}

}  // namespace

TEST_CASE("Distances are as far off as the data sheets of real sensors say") {
    struct Sheet {
        SensorKind kind;
        const char* preset;
        float at;      // m
        float within;  // m
    };
    for (const Sheet& sheet : {Sheet{SensorKind::RayFan, "sensor_preset.small_lidar", 5, 0.04f}, Sheet{SensorKind::RayFan, "sensor_preset.long_lidar", 20, 0.04f},
                               Sheet{SensorKind::Altimeter, "sensor_preset.small_laser", 3, 0.06f}, Sheet{SensorKind::Altimeter, "sensor_preset.small_laser", 11, 0.11f},
                               Sheet{SensorKind::Altimeter, "sensor_preset.long_laser", 3, 0.05f}, Sheet{SensorKind::Altimeter, "sensor_preset.long_laser", 30, 0.3f},
                               Sheet{SensorKind::DepthGrid, "sensor_preset.depth_chip", 2, 0.1f}, Sheet{SensorKind::DepthGrid, "sensor_preset.depth_camera", 2, 0.06f}}) {
        CAPTURE(sheet.preset);
        CAPTURE(sheet.at);
        Lab lab(sheet.kind, sheet.at);
        ApplyPreset(lab.S(), sheet.preset);
        lab.S().num_rays = lab.S().rows = 1;
        const auto sim = lab.Sim();
        int good = 0, seen = 0;
        float most = 0;
        for (uint32_t seed = 1; seed <= 300; ++seed) {
            sim->Reset(seed);
            const auto& ray = sim->Sensor(0).rays[0];
            if (!ray.hit) continue;
            ++seen;
            const float off = std::abs(ray.distance - sheet.at);
            good += off <= sheet.within;
            most = std::max(most, off);
        }
        CHECK(seen > 280);
        CHECK(good >= seen * 95 / 100);     // almost always as good as it promises
        CHECK(most > sheet.within * 0.3f);  // and not much better
    }
}

TEST_CASE("A project from before sensors had errors keeps perfect ones, and presets say what a sensor is like") {
    Lab lab(SensorKind::RayFan);
    CHECK(PresetOf(lab.S()) == &SpecOf(SensorKind::RayFan).presets.front());
    nlohmann::json doc = ProjectToJson(lab.p);
    ProjectData again;
    std::string err;
    REQUIRE(ProjectFromJson(doc, again, err));
    CHECK(again.sensors[0].errors == lab.S().errors);
    const std::function<void(nlohmann::json&)> forget = [&](nlohmann::json& at) {
        if (at.is_object()) at.erase("errors");
        if (at.is_structured()) for (auto& child : at) forget(child);
    };
    forget(doc);
    REQUIRE(ProjectFromJson(doc, again, err));
    CHECK(again.sensors[0].errors == SensorErrors{});

    auto& s = lab.S();
    lab.Perfect();
    CHECK(PresetOf(s) == &kPerfect);
    s.max_range = 33;
    s.update_hz = 40;
    s.num_rays = 7;
    MakeRealistic(s);
    CHECK_FALSE(IsPerfect(s));
    CHECK(s.max_range == 33);
    CHECK(s.update_hz == 40);
    CHECK(s.num_rays == 7);
    CHECK(PresetOf(s) == nullptr);  // its own mix
    for (const auto* spec : AllSensorSpecs()) {
        CAPTURE(spec->saved);
        REQUIRE_FALSE(spec->presets.empty());
        for (const auto& preset : spec->presets) {
            s.kind = spec->kind;
            ApplyPreset(s, preset);
            CHECK(PresetOf(s) == &preset);
            CHECK(s.num_rays == 7);
        }
    }
}

TEST_CASE("A wide ray also sees what is beside its middle, and values come in steps") {
    Lab lab(SensorKind::RayFan, 8);
    AddObstacle(lab.p, ProxyShape::Box, {0, 0, 0});
    lab.p.obstacles[1].half_extents = {0.1f, 0.3f, 5};
    lab.p.obstacles[1].transform.pos = {4.1f, 0.42f, 40};  // begins 0.12 m beside the middle, 4 m away
    lab.p.obstacles[1].mass = 0;
    lab.Perfect();
    lab.S().num_rays = 1;
    lab.S().max_range = 12;
    CHECK(lab.Now().rays[0].distance == Approx(8));
    lab.S().errors.beam_deg = 10;  // 0.35 m to each side there
    CHECK(lab.Now().rays[0].distance == Approx(4).epsilon(0.02));
    lab.S().errors.beam_deg = 0;
    lab.S().errors.step = 0.3f;
    CHECK(lab.Now().rays[0].distance == Approx(8.1));
}

TEST_CASE("A late reading is the one from before, and an episode keeps its error") {
    Lab lab(SensorKind::Altimeter, 20);
    lab.Perfect();
    auto& s = lab.S();
    s.max_range = 40;
    s.update_hz = 100;
    s.errors.delay_ms = 100;
    lab.p.triggers[0].initial_speed = 5;
    const auto sim = lab.Sim();
    Go(*sim, 0.05);
    CHECK(sim->Sensor(0).nearest == Approx(20));  // nothing has arrived since the start
    Go(*sim, 0.95);
    CHECK(sim->Sensor(0).nearest == Approx(15.5).epsilon(0.006));  // where it was 0.1 s ago
    // A copy goes on in the same way, with what is still on its way.
    lab.p.triggers[0].initial_speed = 0;
    s.errors.delay_ms = 0;
    s.errors.fixed_error = 0.5f;
    CHECK(lab.Now().nearest == Approx(20));  // the first start is without
    const auto off = lab.Sim(3);
    const float first = off->Sensor(0).nearest;
    CHECK(first != Approx(20).epsilon(0.0005));
    CHECK(std::abs(first - 20) <= 0.5f);
    Go(*off, 0.5);
    CHECK(off->Sensor(0).nearest == Approx(first));
    off->Reset(4);
    CHECK(off->Sensor(0).nearest != Approx(first).epsilon(0.0001));
}

TEST_CASE("A spinning sensor measures one ray after another") {
    Lab lab(SensorKind::RayFan, 20);
    lab.Perfect();
    auto& s = lab.S();
    s.max_range = 40;
    s.update_hz = 10;
    s.num_rays = 2;
    s.fov_deg = 180;
    s.rot_deg = {0, 0, 0};
    lab.p.triggers[0].initial_speed = 10;
    // Both rays look ahead, so only the time between them tells them apart.
    s.fov_deg = 1;
    const auto together = lab.Sim();
    Go(*together, 1.05);
    const auto a = together->Sensor(0);
    CHECK(a.rays[0].distance == Approx(a.rays[1].distance).epsilon(0.001));
    s.fov_deg = 350;
    s.num_rays = 36;
    s.errors.spins = true;
    const auto sim = lab.Sim();
    const size_t ahead = 18;
    Go(*sim, 1.0);
    const float before = sim->Sensor(0).rays[ahead].distance;
    // Half a turn after it began, so it is half a turn old when the turn is over.
    CHECK(before == Approx(20 - 10 * 0.95).epsilon(0.02));
    Go(*sim, 0.05);
    CHECK(sim->Sensor(0).rays[ahead].distance == Approx(before));  // a turn arrives as a whole
}

TEST_CASE("What something is made of, and sunlight, change how far a sensor sees it") {
    Lab lab(SensorKind::Altimeter, 8);
    lab.Perfect();
    auto& s = lab.S();
    s.max_range = 12;
    auto& wall = lab.p.obstacles[0];
    CHECK(lab.Now().rays[0].hit);
    wall.finish = Finish::Dark;
    CHECK_FALSE(lab.Now().rays[0].hit);  // 6 m at most
    lab.PutWall(5);
    CHECK(lab.Now().rays[0].hit);
    // A mirror sends the light elsewhere unless it stands straight in front.
    wall.finish = Finish::Shiny;
    CHECK(lab.Now().rays[0].hit);
    wall.transform.rot_deg = {0, 0, 40};
    CHECK_FALSE(lab.Now().rays[0].hit);
    // It looks through glass, at what is behind.
    wall.finish = Finish::Glass;
    AddObstacle(lab.p, ProxyShape::Box, {0, 0, 0});
    lab.p.obstacles[1].half_extents = {0.5f, 9, 9};
    lab.p.obstacles[1].transform.pos = {10.5f, 0, 40};
    lab.p.obstacles[1].mass = 0;
    CHECK(lab.Now().rays[0].distance == Approx(10));
    s.kind = SensorKind::DopplerRadar;  // not for radio
    s.num_rays = 1;
    CHECK(lab.Now().rays[0].distance < 6);

    Lab sun(SensorKind::DepthGrid, 2);
    ApplyPreset(sun.S(), "sensor_preset.depth_chip");
    sun.S().noise_std = sun.S().dropout = 0;
    sun.S().num_rays = sun.S().rows = 1;
    CHECK(sun.Now().rays[0].hit);
    sun.p.sim.sunlight = 5;  // 1.1 m, says its data sheet
    CHECK_FALSE(sun.Now().rays[0].hit);
    sun.PutWall(1);
    CHECK(sun.Now().rays[0].hit);
}

TEST_CASE("A sonar misses what is slanted, small or soft") {
    Lab lab(SensorKind::ConeSonar, 3);
    lab.S().noise_std = lab.S().dropout = 0;
    lab.S().errors.step = 0;
    lab.S().errors.noise_growth = 0;
    auto& wall = lab.p.obstacles[0];
    CHECK(lab.Now().nearest == Approx(3).epsilon(0.01));
    wall.transform.rot_deg = {0, 0, 45};
    CHECK_FALSE(SeesAnything(lab.Now()));
    lab.S().errors.needs_echo = false;
    CHECK(SeesAnything(lab.Now()));
    wall.finish = Finish::Soft;  // that does not matter to it either
    CHECK(SeesAnything(lab.Now()));
    wall.finish = Finish::Normal;
    lab.S().errors.needs_echo = true;
    wall.transform.rot_deg = {0, 0, 0};
    wall.finish = Finish::Soft;
    CHECK_FALSE(SeesAnything(lab.Now()));
    wall.finish = Finish::Normal;
    // A thin pole in front of the wall is not loud enough, a wide board is.
    AddObstacle(lab.p, ProxyShape::Box, {0, 0, 0});
    auto& pole = lab.p.obstacles[1];
    pole.mass = 0;
    pole.half_extents = {0.02f, 0.02f, 0.02f};
    pole.transform.pos = {2, 0, 40};
    CHECK(lab.Now().nearest == Approx(3).epsilon(0.01));
    pole.half_extents = {0.02f, 1, 1};
    CHECK(lab.Now().nearest == Approx(1.98).epsilon(0.01));
}

TEST_CASE("A radar mixes up high speeds and sometimes sees what is not there") {
    Lab lab(SensorKind::DopplerRadar, 11);
    lab.Perfect();
    auto& s = lab.S();
    s.num_rays = 1;
    lab.p.triggers[0].initial_speed = 6;
    CHECK(lab.Now().rays[0].closing == Approx(6));
    s.errors.speed_limit = 4.8f;
    CHECK(lab.Now().rays[0].closing == Approx(6 - 9.6));
    lab.p.triggers[0].initial_speed = 3;
    CHECK(lab.Now().rays[0].closing == Approx(3));
    s.errors.ghosts = 0.3f;
    const auto sim = lab.Sim();
    int ghosts = 0;
    for (uint32_t seed = 1; seed <= 300; ++seed) {
        sim->Reset(seed);
        ghosts += sim->Sensor(0).rays[0].distance < 10.9f;
    }
    CHECK(ghosts > 50);
    CHECK(ghosts < 120);
}

TEST_CASE("A depth camera loses some cells at an edge, and none in the middle of a wall") {
    Lab lab(SensorKind::DepthGrid, 6);
    lab.Perfect();
    auto& s = lab.S();
    s.num_rays = s.rows = 1;
    s.errors.beam_deg = 5;
    s.errors.lost_edges = 1;
    CHECK(lab.Now().rays[0].hit);
    AddObstacle(lab.p, ProxyShape::Box, {0, 0, 0});
    lab.p.obstacles[1].half_extents = {0.1f, 1, 1};
    lab.p.obstacles[1].transform.pos = {3, 1, 40};  // its side goes through the middle of the cell
    lab.p.obstacles[1].mass = 0;
    CHECK_FALSE(lab.Now().rays[0].hit);
    s.errors.lost_edges = 0;
    CHECK(lab.Now().rays[0].hit);
}

TEST_CASE("A depth camera measures straight ahead, so a flat wall is as far in every cell") {
    Lab lab(SensorKind::DepthGrid, 5);
    CHECK(lab.S().straight_ahead);
    lab.Perfect();
    auto& s = lab.S();
    CHECK(s.straight_ahead);  // that is no error
    CHECK(PresetOf(s) == &kPerfect);
    const auto flat = lab.Now();
    REQUIRE(flat.rays.size() == 64);
    for (const auto& ray : flat.rays) {
        CHECK(ray.hit);
        CHECK(ray.distance == Approx(5).epsilon(0.001));
        CHECK((flat.origin + ray.dir * (ray.distance * ray.stretch))[0] == Approx(5).epsilon(0.001));  // where it is drawn
    }
    // Its range and its blind zone count straight ahead too.
    s.max_range = 5.1f;
    for (const auto& ray : lab.Now().rays) CHECK(ray.hit);
    s.min_range = 5.05f;
    CHECK_FALSE(SeesAnything(lab.Now()));
    s.min_range = 0;
    // It turns with the sensor.
    s.max_range = 10;
    s.rot_deg = {0, 0, 20};
    const auto turned = lab.Now();
    CHECK(turned.rays[24].distance < turned.rays[31].distance);
    s.rot_deg = {0, 0, 0};
    // What looks to the side never gets ahead.
    s.fov_deg = 180;
    s.fov_up_deg = 1;
    CHECK_FALSE(lab.Now().rays[0].hit);
    CHECK(lab.Now().rays[3].hit);
    s.fov_deg = 87;
    s.fov_up_deg = 58;

    s.straight_ahead = false;
    const auto along = lab.Now();
    CHECK(along.rays[0].distance == Approx(5 / along.rays[0].dir[0]).epsilon(0.001));
    CHECK(along.rays[0].distance > 7.8f);
    CHECK(along.rays[0].stretch == 1);
    // Other kinds have no such choice.
    s.kind = SensorKind::RayFan;
    s.num_rays = 3;
    const float before = lab.Now().rays[0].distance;
    s.straight_ahead = true;
    CHECK(lab.Now().rays[0].distance == before);
}

TEST_CASE("Projects from before a depth grid could measure straight ahead read the same as then") {
    Lab lab(SensorKind::DepthGrid);
    auto saved = ProjectToJson(lab.p);
    CHECK(saved.at("robot_rig").at("sensors").at(0).at("straight_ahead") == true);
    saved["robot_rig"]["sensors"][0].erase("straight_ahead");
    ProjectData old;
    std::string err;
    REQUIRE_MESSAGE(ProjectFromJson(saved, old, err), err);
    CHECK_FALSE(old.sensors[0].straight_ahead);
    MakeRealistic(old.sensors[0]);
    CHECK_FALSE(old.sensors[0].straight_ahead);
}

TEST_CASE("A camera loses its target behind something, unless it is glass") {
    Lab lab(SensorKind::ObjectTracker, 2);
    lab.Perfect();
    AddObstacle(lab.p, ProxyShape::Sphere, {0, 0, 0});
    auto& ball = lab.p.obstacles[1];
    ball.half_extents = {0.2f, 0.2f, 0.2f};
    ball.transform.pos = {4, 0, 40};
    ball.mass = 0;
    lab.S().target_id = ball.id;
    CHECK(SeesAnything(lab.Now()));
    lab.S().errors.can_be_blocked = true;
    CHECK_FALSE(SeesAnything(lab.Now()));
    lab.p.obstacles[0].half_extents = {0.05f, 30, 30};
    lab.p.obstacles[0].transform.rot_deg = {0, 0, 20};
    lab.p.obstacles[0].finish = Finish::Glass;
    CHECK(SeesAnything(lab.Now()));
    lab.p.obstacles[0].finish = Finish::Normal;
    ball.transform.pos = {1, 0, 40};  // in front of the wall. It does not hide itself
    CHECK(lab.Now().nearest == Approx(1));
    // A zone is not hidden by what is inside of it.
    const std::string goal = AddTrigger(lab.p, TriggerKind::GoalZone, {0, 0, 0});
    lab.p.triggers.back().pos = {2.5f, 0, 40};
    lab.p.triggers.back().half_extents = {1, 1, 1};
    ball.transform.pos = {2, 8, 40};
    lab.S().target_id = goal;
    CHECK(SeesAnything(lab.Now()));
}

TEST_CASE("An accelerometer feels gravity, pushes and turns, but not where it is") {
    Lab lab(SensorKind::Accelerometer);
    lab.Perfect();
    lab.S().max_range = 16;
    const auto felt = [&](double after) {
        const auto sim = lab.Sim();
        Go(*sim, after);
        return sim->Sensor(0).felt;
    };
    const auto near = [](const Vec3& a, const Vec3& b, float slack) { return Length(a - b) < slack; };
    CHECK(near(felt(0.1), {0, 0, 0}, 0.01f));
    // The same everywhere, also while it moves steadily.
    lab.p.triggers[0].initial_speed = 5;
    CHECK(near(felt(0.1), {0, 0, 0}, 0.01f));
    lab.p.triggers[0].initial_speed = 0;
    lab.p.sim.gravity = {0, 0, -9.81f};
    CHECK(near(felt(0.1), {0, 0, 0}, 0.05f));  // falling

    // Standing on something it feels the push of the ground, along the axes of the sensor.
    for (auto& part : lab.p.parts) part.touch_ground = part.touch_objects = TouchRule::Allowed;
    lab.p.obstacles[0].half_extents = {5, 5, 0.5f};
    lab.p.obstacles[0].transform.pos = {0, 0, 40 - 0.5f - 0.03f};
    CHECK(near(felt(1), {0, 0, 9.81f}, 0.1f));
    lab.S().rot_deg = {0, 90, 0};  // its x points down now
    CHECK(near(felt(1), {-9.81f, 0, 0}, 0.1f));
    lab.S().rot_deg = {0, 0, 0};
    lab.S().max_range = 0.5f;
    CHECK(felt(1)[2] == Approx(4.905));  // it cannot feel more

    // The errors of a real one: about 4 mg of noise, and up to 40 mg off.
    ApplyPreset(lab.S(), "sensor_preset.small_accelerometer");
    float most = 0;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        const auto sim = lab.Sim(seed);
        Go(*sim, 1);
        most = std::max(most, std::abs(sim->Sensor(0).felt[2] - 9.81f));
    }
    CHECK(most > 0.1f);
    CHECK(most < 0.6f);
    CHECK(lab.Sim()->ObservationSize() == 3);
    CHECK(lab.Now().rays.empty());
}
