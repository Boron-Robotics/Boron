#include "core/components/engine_kinds.h"
#include "core/components/sensor_kinds.h"
#include "core/scene_ops.h"
#include "core/settings/lists.h"
#include "core/settings/names.h"
#include "core/text.h"
#include "tests/robot_helpers.h"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <set>

using namespace boron;
using namespace boron::core;

namespace {

// One of everything.
struct Scene {
    ProjectData p;
    std::string body = tests::AddPart(p), ball = AddObstacle(p, ProxyShape::Sphere, {3, 0, 0}), goal = AddTrigger(p, TriggerKind::GoalZone, {5, 0, 1});
    std::vector<std::string> all = {std::string(kEnvironmentSettings), std::string(kProjectSettings), kRobotId, body, ball, goal, AddTrigger(p, TriggerKind::SpawnPoint, {0, 0, 1})};

    Scene() {
        for (const auto* e : AllEngineSpecs()) all.push_back(AddEngine(p, e->kind, body));
        for (const auto* s : AllSensorSpecs()) all.push_back(AddSensor(p, s->kind, body));
    }
    std::string Set(const std::string& id, std::string_view name, const nlohmann::json& value) {
        auto list = SettingsOf(p, id);
        Setting* s = FindSetting(list, name);
        REQUIRE_MESSAGE(s, name);
        return SetValue(*s, value);
    }
    std::string Get(const std::string& id, std::string_view name) {
        auto list = SettingsOf(p, id);
        Setting* s = FindSetting(list, name);
        REQUIRE_MESSAGE(s, name);
        return ValueText(*s);
    }
    bool Has(const std::string& id, std::string_view name) {
        auto list = SettingsOf(p, id);
        return FindSetting(list, name) != nullptr;
    }
};

}  // namespace

TEST_CASE("Every setting has its own name, says what it can be, and takes the value it shows") {
    Scene scene;
    for (const auto& id : scene.all) {
        CAPTURE(id);
        std::set<std::string> names;
        for (auto& s : SettingsOf(scene.p, id)) {
            CAPTURE(std::string(s.name));
            CHECK(AllTexts().contains(s.name));
            CHECK(names.insert(Word(s.name)).second);
            CHECK_FALSE(LimitsText(s).empty());
            CHECK(s.limits.min < s.limits.max);
            CHECK(s.limits.slider_min <= s.limits.slider_max);
            const std::string shown = ValueText(s);
            CHECK_FALSE(shown.empty());
            CHECK(SetValue(s, shown) == "");
            CHECK(SetValue(s, nlohmann::json::object()) != "");
        }
        // Again from the start: nothing changed.
        CHECK(names.size() == SettingsOf(scene.p, id).size());
    }
    CHECK(SettingsOf(scene.p, "nothing").empty());
}

TEST_CASE("A setting takes numbers with units, and nothing outside its limits") {
    Scene s;
    CHECK(s.Set(s.body, "field.mass", 12.5) == "");
    CHECK(s.Get(s.body, "field.mass") == "12.5 kg");
    CHECK(s.Set(s.body, "field.mass", "3 kg") == "");
    CHECK(s.Get(s.body, "field.mass") == "3 kg");
    CHECK(s.Set(s.body, "field.mass", -1) == "Mass can be set to: 0.0001 to 10000 kg.");
    CHECK(s.Set(s.body, "field.mass", "heavy") != "");
    CHECK(s.Get(s.body, "field.mass") == "3 kg");
    const std::string project(kProjectSettings);
    CHECK(s.Set(project, "setting.epochs", 2.5) != "");
    CHECK(s.Set(project, "setting.algorithm", "sac") == "");
    CHECK(s.p.trainer.algo == Algorithm::Sac);
    CHECK(s.Set(project, "setting.keep_smooth", "off") == "");
    CHECK_FALSE(s.p.sim.ui_friendly_priority);
    CHECK(s.Set(project, "setting.brain_rate", s.p.sim.physics_hz + 1) != "");  // never faster than the physics
    CHECK(s.Set(s.ball, "field.half_extents_m", "1, 2, 3") == "");
    CHECK(s.p.obstacles[0].half_extents == Vec3{1, 2, 3});
    CHECK(s.Set(s.ball, "field.half_extents_m", {1, 0, 3}) != "");
    CHECK(s.Set(s.ball, "field.half_extents_m", {1, 2}) != "");
}

TEST_CASE("Settings that depend on others come, go and follow them") {
    Scene s;
    CHECK_FALSE(s.Has(s.ball, "field.start_jitter_m"));
    CHECK(s.Set(s.ball, "field.mass", 1) == "");
    CHECK(s.Has(s.ball, "field.start_jitter_m"));
    CHECK(s.Set(s.body, "field.surface", "ice") == "");
    CHECK(s.p.parts[0].grip == kIceGrip);
    CHECK(s.Set(s.body, "field.grip", 0.77) == "");
    CHECK(s.Get(s.body, "field.surface") == "Custom");
    CHECK(s.Has(s.body, "field.air_drag"));
    CHECK(s.Set(s.body, "field.lift_on", true) == "");
    CHECK_FALSE(s.Has(s.body, "field.air_drag"));
    CHECK(s.p.parts[0].aero.area != AeroSurface{}.area);  // that of its shape
    CHECK(s.Set(s.goal, "field.goal_for", "Objects") == "");
    CHECK(s.Has(std::string(kProjectSettings), "setting.reach"));

    const std::string thruster = s.p.engines[0].id, hinge = s.p.engines[1].id;
    CHECK(s.Set(hinge, "field.follows", s.p.engines[0].name) == "");
    CHECK(s.p.engines[1].follows_id == thruster);
    CHECK(s.Has(hinge, "field.follow_share"));
    CHECK_FALSE(s.Has(hinge, "field.in_network"));
    CHECK(s.Set(hinge, "field.follows", "none") == "");
    CHECK(s.Set(thruster, "field.in_network", "off") == "");
    CHECK(s.Set(thruster, "blueprint.fixed_power", 30) == "");
    CHECK(s.Set(thruster, "field.kind", "hinge") == "");
    CHECK(s.p.engines[0].hold == 0);  // its unit is different now
    CHECK(s.Has(thruster, "field.max_torque"));

    const std::string sensor = s.p.sensors[0].id;
    CHECK(s.Set(sensor, "field.sees_objects", "off") == "");
    CHECK(s.p.sensors[0].geomgroup_mask == 1u << kGeomGroupTerrain);
    CHECK(s.Set(sensor, "field.kind", "depth grid") == "");
    CHECK(s.Get(sensor, "field.columns") == "8");
}

TEST_CASE("Things with the same name are told apart by their id") {
    Scene s;
    s.p.obstacles.push_back(s.p.obstacles[0]);
    s.p.obstacles.back().id = "other";
    const auto tracks = std::find_if(s.p.sensors.begin(), s.p.sensors.end(), [](const auto& sensor) { return sensor.kind == SensorKind::ObjectTracker; });
    const std::string tracker = tracks->id;
    CHECK(s.Set(tracker, "field.follows", s.p.obstacles[0].name) == "There are 2 things called " + s.p.obstacles[0].name + ". Use the id instead.");
    CHECK(s.Set(tracker, "field.follows", "other") == "");
    CHECK(tracks->target_id == "other");
}

TEST_CASE("Names are compared the way people read them") {
    CHECK(SameName("Max Force", "max_force"));
    CHECK(SameName("Position (m)", "position"));
    CHECK(SameName("(none)", "None"));
    CHECK(SameName("Mini-Batch", "minibatch"));
    CHECK_FALSE(SameName("Mass", "Max"));
}

TEST_CASE("Every name in setting_names.h belongs to a setting") {
    Scene scene;
    auto& p = scene.p;
    std::set<std::string> made;
    const auto collect = [&] { for (const auto& id : scene.all) for (const auto& s : SettingsOf(p, id)) made.emplace(s.name); };
    collect();
    // Now with everything on that brings more settings along.
    p.rewards.pace = 1;
    p.obstacles[0].mass = 1;
    p.obstacles[0].transform.scale = {2, 2, 2};
    p.triggers[0].for_objects = true;
    p.parts[0].aero.enabled = true;
    p.parts[0].roll = RollKind::Y;
    for (auto& e : p.engines) e.in_network = false;
    collect();
    for (auto& e : p.engines) e.range_min = e.range_max = 0;  // turns without end, like a wheel
    collect();
    const std::string follower = AddEngine(p, p.engines[0].kind, scene.body);
    p.engines.back().follows_id = p.engines[0].id;
    p.engines[0].in_network = true;
    scene.all.push_back(follower);
    collect();

    std::ifstream in(std::filesystem::path(BORON_SOURCE) / "core" / "settings" / "setting_names.h", std::ios::binary);
    const std::string header{std::istreambuf_iterator<char>(in), {}};
    const std::regex name("= \"([a-z0-9_.]+)\";");
    size_t names = 0;
    for (std::sregex_iterator it(header.begin(), header.end(), name), end; it != end; ++it, ++names) CHECK_MESSAGE(made.contains((*it)[1]), (*it)[1].str());
    CHECK(names == made.size());
}
