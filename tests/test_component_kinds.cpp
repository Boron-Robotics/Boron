#include "core/brain_export.h"
#include "core/components/engine_kinds.h"
#include "core/components/sensor_kinds.h"
#include "core/components/shapes.h"
#include "core/components/trigger_kinds.h"
#include "core/graph.h"
#include "core/scene_json.h"
#include "core/scene_ops.h"
#include "core/simulation.h"
#include "core/text.h"
#include "studio/components/assets.h"
#include "studio/components/engine_looks.h"
#include "studio/components/sensor_looks.h"
#include "studio/components/shape_looks.h"
#include "studio/components/trigger_looks.h"
#include "tests/robot_helpers.h"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <vector>

using namespace boron;
using namespace boron::core;

namespace {

// Every description is there, in the order of its enum, and says what every one has to say.
template <typename Kind, typename Spec, typename Look>
void CheckComplete(std::span<const Spec* const> specs, Kind Spec::*spec_kind, std::span<const Look* const> looks, Kind Look::*look_kind) {
    REQUIRE(specs.size() == looks.size());
    std::set<std::string> saved;
    for (size_t i = 0; i < specs.size(); ++i) {
        CAPTURE(i);
        REQUIRE(specs[i]);
        REQUIRE(looks[i]);
        const Spec& spec = *specs[i];
        CHECK(static_cast<size_t>(spec.*spec_kind) == i);
        CHECK(static_cast<size_t>(looks[i]->*look_kind) == i);
        REQUIRE(spec.saved);
        CHECK(saved.insert(spec.saved).second);
        REQUIRE(spec.new_name);
        REQUIRE(spec.name);
        CHECK(AllTexts().contains(spec.name));
    }
}

void CheckText(const char* key, bool needed = true) {
    if (!key) CHECK_FALSE(needed);
    else CHECK_MESSAGE(AllTexts().contains(key), key);
}

// A project from this program is read by it again, and by the ones before it: they know a kind by this name.
void CheckSaved(const char* list, const char* key, const ProjectData& p, const std::vector<std::string>& names) {
    const nlohmann::json doc = ProjectToJson(p);
    std::vector<std::string> got;
    const std::function<void(const nlohmann::json&)> look = [&](const nlohmann::json& at) {
        if (at.is_object() && at.contains(list)) for (const auto& e : at[list]) got.push_back(e[key].get<std::string>());
        if (at.is_structured()) for (const auto& child : at) look(child);
    };
    look(doc);
    CHECK(got == names);
}

}  // namespace

TEST_CASE("Every kind of component is described completely") {
    CheckComplete(AllSensorSpecs(), &SensorSpec::kind, studio::AllSensorLooks(), &studio::SensorLook::kind);
    CheckComplete(AllEngineSpecs(), &EngineSpec::kind, studio::AllEngineLooks(), &studio::EngineLook::kind);
    CheckComplete(AllTriggerSpecs(), &TriggerSpec::kind, studio::AllTriggerLooks(), &studio::TriggerLook::kind);
    CheckComplete(AllShapeSpecs(), &ShapeSpec::shape, studio::AllShapeLooks(), &studio::ShapeLook::shape);
    for (const auto* s : AllSensorSpecs()) {
        CAPTURE(s->saved);
        CheckText(s->a);
        CHECK(s->rays);
        CHECK(s->shape);
        CHECK(s->write);
        CHECK(s->meaning);
        const auto& look = studio::LookOf(s->kind);
        CHECK(look.asset);
        for (const char* text : {look.menu, look.choice, look.nearest, look.history}) CheckText(text);
    }
    for (const auto* e : AllEngineSpecs()) {
        CAPTURE(e->saved);
        CheckText(e->a);
        CHECK(e->exported);
        CHECK((e->moves || !e->turns));
        CHECK((!e->moves || (e->farthest > 0 && e->gives_all_at > 0)));
        const auto& look = studio::LookOf(e->kind);
        CHECK(look.asset);
        CHECK(look.draw);
        CHECK(look.guide);
        for (const char* text : {look.part, e->max_force, look.force, look.force_history, e->hold}) CheckText(text);
        for (const char* text : {e->sets, look.sets_hint, e->lowest, e->highest}) CheckText(text, e->moves);
        CHECK((!e->moves || (e->longest_range > 0 && look.try_to > 0)));
    }
    for (const auto* s : AllShapeSpecs()) {
        CHECK(s->half_box);
        CHECK(s->distance);
    }
}

TEST_CASE("Kinds keep the names they are saved with") {
    ProjectData p;
    const std::string body = tests::AddPart(p);
    for (const auto* s : AllSensorSpecs()) AddSensor(p, s->kind, body);
    for (const auto* e : AllEngineSpecs()) AddEngine(p, e->kind, body);
    for (const auto* t : AllTriggerSpecs()) AddTrigger(p, t->kind, {0, 0, 0});
    for (const auto* s : AllShapeSpecs()) AddObstacle(p, s->shape, {0, 0, 0});
    CheckSaved("sensors", "kind", p, {"RayFan", "ConeSonar", "DopplerRadar", "Altimeter", "DepthGrid", "ObjectTracker", "Accelerometer"});
    CheckSaved("engines", "kind", p, {"Thruster", "Hinge", "Piston"});
    CheckSaved("triggers", "kind", p, {"SpawnPoint", "GoalZone", "KillZone"});
    CheckSaved("obstacles", "shape", p, {"Box", "Sphere", "Capsule", "Cylinder"});
    ProjectData again;
    std::string err;
    REQUIRE_MESSAGE(ProjectFromJson(ProjectToJson(p), again, err), err);
    for (size_t i = 0; i < p.sensors.size(); ++i) CHECK(again.sensors[i].kind == p.sensors[i].kind);
    for (size_t i = 0; i < p.engines.size(); ++i) CHECK(again.engines[i].kind == p.engines[i].kind);
    for (size_t i = 0; i < p.triggers.size(); ++i) CHECK(again.triggers[i].kind == p.triggers[i].kind);
    for (size_t i = 0; i < p.obstacles.size(); ++i) CHECK(again.obstacles[i].shape == p.obstacles[i].shape);
}

// A brain that learned with one of these is useless once they change.
TEST_CASE("What the network reads of every sensor stays the same") {
    SensorMount s;
    s.num_rays = 3;
    s.rows = 2;
    s.max_range = 10;
    SensorReading now;
    now.nearest = 2;
    now.toward = {0.6f, 0.8f, 0};
    now.rays.assign(6, {});
    for (size_t i = 0; i < 6; ++i) {
        now.rays[i].distance = static_cast<float>(i + 2);
        now.rays[i].closing = static_cast<float>(i) - 1;
    }
    const auto check = [&](SensorKind kind, const std::vector<int>& shape, const std::vector<float>& values) {
        s.kind = kind;
        CAPTURE(SpecOf(kind).saved);
        CHECK(SpecOf(kind).shape(s) == shape);
        std::vector<float> out(values.size(), -1.0f);
        SpecOf(kind).write(s, now, out);
        for (size_t i = 0; i < values.size(); ++i) CHECK(out[i] == doctest::Approx(values[i]));
    };
    check(SensorKind::RayFan, {3}, {0.2f, 0.3f, 0.4f});
    check(SensorKind::ConeSonar, {1}, {0.2f});
    check(SensorKind::DopplerRadar, {3, 2}, {0.2f, -1, 0.3f, 0, 0.4f, 1});
    check(SensorKind::Altimeter, {1}, {0.2f});
    check(SensorKind::DepthGrid, {2, 3}, {0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f});
    check(SensorKind::ObjectTracker, {4}, {0.6f, 0.8f, 0, 0.2f});
    now.felt = {1, -2, 9.81f};
    check(SensorKind::Accelerometer, {3}, {1, -2, 9.81f});
}

TEST_CASE("A new component starts with the usual values of its kind") {
    ProjectData p;
    const std::string body = tests::AddPart(p);
    const auto sensor = [&](SensorKind kind) {
        AddSensor(p, kind, body);
        return p.sensors.back();
    };
    CHECK(sensor(SensorKind::RayFan).num_rays == 16);
    CHECK(sensor(SensorKind::ConeSonar).max_range == 4);
    CHECK(sensor(SensorKind::DopplerRadar).min_range == doctest::Approx(0.3));
    CHECK(sensor(SensorKind::Altimeter).rot_deg == Vec3{0, 90, 0});
    CHECK(GridOf(sensor(SensorKind::DepthGrid)) == std::array<uint32_t, 2>{8, 8});
    CHECK(sensor(SensorKind::ObjectTracker).fov_deg == 80);
    CHECK(sensor(SensorKind::Accelerometer).max_range == 16);
    // Every one of them is like a real one.
    for (const auto& s : p.sensors) CHECK(PresetOf(s) == &SpecOf(s.kind).presets.front());
    const auto engine = [&](EngineKind kind) {
        AddEngine(p, kind, body);
        return p.engines.back();
    };
    const auto thruster = engine(EngineKind::Thruster), hinge = engine(EngineKind::Hinge), piston = engine(EngineKind::Piston);
    CHECK(thruster.axis == Vec3{0, 0, 1});
    CHECK(thruster.power_min == 0);
    CHECK(thruster.friction == 0);
    CHECK(hinge.axis == Vec3{0, 1, 0});
    CHECK(hinge.range_max == 30);
    CHECK(hinge.friction > 0);
    CHECK(piston.range_max == doctest::Approx(0.1));
    CHECK(HoldLimits(thruster) == std::array<float, 2>{0, 100});
    auto wheel = hinge, slider = piston;
    wheel.range_min = wheel.range_max = slider.range_min = slider.range_max = 0;
    CHECK(IsWheel(wheel));
    CHECK_FALSE(IsWheel(slider));
    CHECK_FALSE(IsWheel(thruster));
    CHECK(HoldLimits(wheel) == std::array<float, 2>{-180, 180});
    CHECK(HoldLimits(slider) == std::array<float, 2>{-10, 10});
    // An object stands on the ground, whatever its shape.
    for (const auto* shape : AllShapeSpecs()) {
        const std::string id = AddObstacle(p, shape->shape, {3, 0, 2});
        CHECK(BoundsOf(p, id)->lo[2] == doctest::Approx(2));
        const Vec3 half = p.obstacles.back().half_extents;
        CHECK(shape->distance(half, {0, 0, 0}) == 0);
        CHECK(shape->distance(half, {0, 0, HalfBoxOf(shape->shape, half)[2] + 0.5f}) == doctest::Approx(0.5));
    }
}

TEST_CASE("Every kind can be added from the Content Browser, with an icon of its own") {
    const auto& assets = studio::BuiltinAssets();
    const auto count = [&](EntityKind entity, size_t sub) {
        return std::count_if(assets.begin(), assets.end(), [&](const auto& a) { return a.entity == entity && a.sub == static_cast<int>(sub); });
    };
    for (size_t i = 0; i < AllSensorSpecs().size(); ++i) CHECK(count(EntityKind::Sensor, i) == 1);
    for (size_t i = 0; i < AllEngineSpecs().size(); ++i) CHECK(count(EntityKind::Engine, i) == 1);
    for (size_t i = 0; i < AllTriggerSpecs().size(); ++i) CHECK(count(EntityKind::Trigger, i) == 1);
    CHECK(assets.size() == 18);
    std::set<std::string> names;
    std::set<studio::ui::AssetIcon> icons;
    for (const auto& a : assets) {
        CAPTURE(a.name);
        CHECK(names.insert(a.name).second);
        CHECK(icons.insert(a.icon).second);
        CHECK(a.icon == studio::EntityIcon(a.entity, a.sub));
        CheckText(a.type);
        CheckText(a.menu_name);
    }
}
