#include "core/settings/lists.h"

#include "core/air.h"
#include "core/components/engine_kinds.h"
#include "core/components/sensor_kinds.h"
#include "core/components/shapes.h"
#include "core/components/trigger_kinds.h"
#include "core/engine_control.h"
#include "core/scene_ops.h"
#include "core/settings/setting_names.h"
#include "core/text.h"
#include "core/units.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace boron::core {

namespace {

constexpr double kNoEnd = std::numeric_limits<double>::infinity();
constexpr Limits kAnywhere{.min = -kNoEnd, .max = kNoEnd};
constexpr Limits kSize{.min = 0.001, .max = kNoEnd};

// The kinds of something. `name` is where a description has the key of its text. The value of an enum is its place.
template <typename E, typename T>
Choice KindChoice(E& kind, std::span<const T* const> all) {
    Choice out;
    for (const T* one : all) out.names.emplace_back(Word(one->name));
    out.now = static_cast<int>(kind);
    out.set = [&kind](int i) { kind = static_cast<E>(i); };
    return out;
}

template <typename E>
Choice EnumChoice(E& value, std::vector<std::string> names) {
    return {std::move(names), static_cast<int>(value), [&value](int i) { value = static_cast<E>(i); }};
}

bool Scaled(const Transform& t) { return t.scale != Vec3{1, 1, 1}; }

void AddShape(std::vector<Setting>& out, ProxyShape& shape, Vec3& half, Vec3& center, const Transform& t) {
    out.push_back({.name = setting::kShape, .value = KindChoice(shape, AllShapeSpecs())});
    out.push_back({.name = Scaled(t) ? setting::kHalfExtentsScaled : setting::kHalfExtentsM, .value = &half, .limits = kSize});
    out.push_back({.name = Scaled(t) ? setting::kShapeCenterScaled : setting::kShapeCenterM, .value = &center, .limits = kAnywhere});
}

Setting ScaleSetting(Transform& t) {
    return {.name = setting::kScale, .value = &t.scale, .limits = kAnywhere, .then = [&t] {
        for (float& s : t.scale) s = std::copysign(std::max(std::abs(s), 0.001f), s);  // negative = mirrored
    }};
}

// A material to start from, and the exact number.
void AddGrip(std::vector<Setting>& out, float& grip) {
    static constexpr std::array<float, 5> kGrips = {kRubberGrip, 0.5f, 0.4f, 0.3f, kIceGrip};
    Choice surface{{Word("surface.rubber"), Word("surface.wood"), Word("surface.metal"), Word("surface.plastic"), Word("surface.ice")}, 0, {}};
    const auto at = std::find(kGrips.begin(), kGrips.end(), grip);
    // "Custom" is only listed while the number is not one of the materials.
    if (at == kGrips.end()) surface.names.emplace_back(Word("surface.custom"));
    surface.now = static_cast<int>(at - kGrips.begin());
    surface.set = [&grip](int i) { if (i < static_cast<int>(kGrips.size())) grip = kGrips[static_cast<size_t>(i)]; };
    out.push_back({.name = setting::kSurface, .value = std::move(surface)});
    out.push_back({.name = setting::kGrip, .value = &grip, .limits = {.max = kMaxGrip, .slider_max = 1.5}});
}

Choice TouchChoice(TouchRule& rule) {
    return EnumChoice(rule, {Word("touch_rule.automatic"), Word("touch_rule.allowed"), Word("touch_rule.lose_points"), Word("touch_rule.crash")});
}

// Lets an engine copy the command of another one, like the two fingers of a gripper.
void AddFollowing(std::vector<Setting>& out, const ProjectData& p, EngineMount& e) {
    // One that others follow cannot follow itself.
    if (std::any_of(p.engines.begin(), p.engines.end(), [&](const auto& o) { return o.follows_id == e.id && o.id != e.id; })) return;
    Choice leader{.names = {Word("field.none")}, .ids = {""}};
    for (const auto& o : p.engines) if (o.id != e.id && o.follows_id.empty()) leader.Add(o.name, o.id);
    if (leader.ids.size() == 1 && e.follows_id.empty()) return;
    leader.now = leader.IndexOf(e.follows_id);
    leader.set = [&e, ids = leader.ids](int i) { e.follows_id = ids[static_cast<size_t>(i)]; };
    out.push_back({.name = setting::kFollows, .value = std::move(leader)});
    if (!e.follows_id.empty()) {
        out.push_back({.name = setting::kFollowShare, .value = &e.follow_share, .limits = {.min = -100, .max = 100, .slider_min = -100, .slider_max = 100, .unit = unit::kPercent}});
    }
}

Setting SeesSetting(std::string_view name, SensorMount& s, int group) {
    const uint32_t bit = 1u << group;
    return {.name = name, .value = Choice{{Word("common.off_title"), Word("common.on_title")}, (s.geomgroup_mask & bit) != 0,
                                          [&s, bit](int on) { s.geomgroup_mask = on ? s.geomgroup_mask | bit : s.geomgroup_mask & ~bit; }}};
}

// The real sensors it can be like, a perfect one, and its own mix.
Setting PresetSetting(SensorMount& s) {
    const auto presets = SpecOf(s.kind).presets;
    const SensorPreset* now = PresetOf(s);
    Choice out;
    for (const auto& preset : presets) out.names.emplace_back(Word(preset.name));
    out.names.emplace_back(Word(kPerfect.name));
    if (!now) out.names.emplace_back(Word("sensor_preset.custom"));
    out.now = static_cast<int>(!now ? presets.size() + 1 : now == &kPerfect ? presets.size() : static_cast<size_t>(now - presets.data()));
    out.set = [&s, presets](int i) {
        const auto at = static_cast<size_t>(i);
        if (at < presets.size()) ApplyPreset(s, presets[at]);
        else if (at == presets.size()) ApplyPreset(s, kPerfect);
    };
    return {.name = setting::kWorksLike, .value = std::move(out)};
}

// What every kind can get wrong.
void AddErrors(std::vector<Setting>& out, SensorMount& s) {
    const SensorSpec& spec = SpecOf(s.kind);
    SensorErrors& e = s.errors;
    const char* unit = spec.feels ? unit::kAcceleration : unit::kMetres;
    out.push_back({.name = setting::kNoiseStd, .value = &s.noise_std, .limits = {.max = 10, .slider_max = 0.5, .unit = unit}});
    if (!spec.feels) out.push_back({.name = setting::kNoiseGrowth, .value = &e.noise_growth, .limits = {.max = 50, .slider_max = 5, .unit = unit::kPercent}});
    out.push_back({.name = setting::kFixedError, .value = &e.fixed_error, .limits = {.max = 10, .slider_max = 0.5, .unit = unit}});
    out.push_back({.name = setting::kStep, .value = &e.step, .limits = {.max = 10, .slider_max = 0.2, .unit = unit}});
    out.push_back({.name = setting::kDropout, .value = &s.dropout, .limits = {.slider_max = 1}});
    out.push_back({.name = setting::kDelay, .value = &e.delay_ms, .limits = {.max = 2000, .slider_max = 200, .unit = unit::kMilliseconds}});
    if (spec.has_beam) out.push_back({.name = setting::kBeam, .value = &e.beam_deg, .limits = {.max = 90, .slider_max = 20, .unit = unit::kDegrees}});
    if (spec.wave == Wave::Light) out.push_back({.name = setting::kSunLimit, .value = &e.sun_limit, .limits = {.max = 200, .slider_max = 120, .unit = unit::kKilolux}});
}

}  // namespace

std::vector<Setting> TriggerSettings(TriggerVolume& t) {
    std::vector<Setting> out = {{.name = setting::kKind, .value = KindChoice(t.kind, AllTriggerSpecs())}, {.name = setting::kHalfExtentsM, .value = &t.half_extents, .limits = kSize}};
    if (const auto own = SpecOf(t.kind).settings) for (auto& s : own(t)) out.push_back(std::move(s));
    return out;
}

std::vector<Setting> ObstacleSettings(Obstacle& o) {
    std::vector<Setting> out = {ScaleSetting(o.transform)};
    AddShape(out, o.shape, o.half_extents, o.proxy_center, o.transform);
    out.push_back({.name = setting::kMass, .value = &o.mass, .limits = {.max = 100000, .unit = unit::kKilograms}});
    if (o.mass > 0) out.push_back({.name = setting::kStartJitterM, .value = &o.start_jitter, .limits = kAnywhere});
    AddGrip(out, o.grip);
    out.push_back({.name = setting::kFinish, .value = EnumChoice(o.finish, {Word("finish.normal"), Word("finish.dark"), Word("finish.shiny"), Word("finish.glass"), Word("finish.soft")})});
    return out;
}

std::vector<Setting> PartSettings(RobotPart& part) {
    std::vector<Setting> out = {ScaleSetting(part.transform), {.name = setting::kMass, .value = &part.mass, .limits = {.min = 0.0001, .max = 10000, .unit = unit::kKilograms}}};
    AddGrip(out, part.grip);
    out.push_back({.name = setting::kRolls, .value = EnumChoice(part.roll, {Word("common.no"), Word("roll.x"), Word("roll.y"), Word("roll.z"), Word("roll.free")})});
    if (part.roll != RollKind::None) out.push_back({.name = setting::kBearingFriction, .value = &part.roll_friction, .limits = {.max = 1000, .unit = unit::kNewtonMetres}});
    AddShape(out, part.shape, part.half_extents, part.proxy_center, part.transform);
    out.push_back({.name = setting::kTouchesGround, .value = TouchChoice(part.touch_ground)});
    out.push_back({.name = setting::kTouchesObjects, .value = TouchChoice(part.touch_objects)});
    auto& a = part.aero;
    out.push_back({.name = setting::kLiftOn, .value = &a.enabled, .then = [&part] {
        // Turned on for the first time: the size and directions of its shape are a good start.
        if (part.aero != AeroSurface{.enabled = true}) return;
        part.aero = WingOfShape(part);
        part.aero.enabled = true;
    }});
    if (!a.enabled) {
        out.push_back({.name = setting::kAirDrag, .value = &part.air_drag, .limits = {.max = 3}});
        return out;
    }
    out.push_back({.name = setting::kArea, .value = &a.area, .limits = {.min = 0.0001, .max = 1000, .unit = unit::kSquareMetres}});
    out.push_back({.name = setting::kLiftAt0, .value = &a.cl0, .limits = {.min = -3, .max = 3, .slider_min = -1, .slider_max = 1}});
    out.push_back({.name = setting::kLiftSlope, .value = &a.cl_alpha, .limits = {.max = 20, .slider_max = 7, .unit = unit::kPerRadian}});
    out.push_back({.name = setting::kDragBase, .value = &a.cd0, .limits = {.max = 3, .slider_max = 0.3}});
    out.push_back({.name = setting::kStallAngle, .value = &a.stall_deg, .limits = {.min = 1, .max = 90, .slider_min = 5, .slider_max = 30, .unit = unit::kDegrees}});
    out.push_back({.name = setting::kAeroCenterM, .value = &a.center, .limits = kAnywhere});
    out.push_back({.name = setting::kChordDirection, .value = &a.chord_dir, .limits = kAnywhere});
    out.push_back({.name = setting::kLiftDirection, .value = &a.normal_dir, .limits = kAnywhere});
    return out;
}

std::vector<Setting> EngineSettings(const ProjectData& p, EngineMount& e) {
    const EngineSpec& spec = SpecOf(e.kind);
    std::vector<Setting> out = {
        {.name = setting::kKind, .value = KindChoice(e.kind, AllEngineSpecs()), .then = [&e] {
            e.hold = 0;  // its unit is different now
            SetUsualPowerLimits(e);
        }},
        {.name = spec.max_force, .value = &e.max_force, .limits = {.min = 0.001, .max = spec.most_force, .unit = spec.ForceUnit()}}};
    AddFollowing(out, p, e);
    if (HasLimits(e)) out.push_back({.name = setting::kBrainSets, .value = Choice{{Word("engine_sets.power"), Word(spec.sets)}, e.to_position, [&e](int place) { e.to_position = place != 0; }}});
    if (!GoesToPosition(e)) {
        // Each of the two limits the other, so typing one never changes the other.
        const auto [low, high] = PowerLimits(e);
        out.push_back({.name = setting::kMinPower, .value = &e.power_min, .limits = {.min = -100, .max = high - 1, .slider_min = -100, .slider_max = 100, .unit = unit::kPercent}});
        out.push_back({.name = setting::kMaxPower, .value = &e.power_max, .limits = {.min = low + 1, .max = 100, .slider_min = -100, .slider_max = 100, .unit = unit::kPercent}});
    }
    if (IsWheel(e)) out.push_back({.name = setting::kMaxSpeed, .value = &e.max_speed, .limits = {.max = 100000, .unit = unit::kTurnsPerMinute}});
    out.push_back({.name = setting::kResponseLag, .value = &e.lag_alpha, .limits = {.min = 0.001, .max = 5, .slider_min = 0.001, .slider_max = 0.5, .unit = unit::kSeconds}});
    if (spec.moves) {
        out.push_back({.name = spec.lowest, .value = &e.range_min, .limits = {.min = -spec.longest_range, .max = 0, .slider_min = -spec.range_slider, .unit = spec.PlaceUnit()}});
        out.push_back({.name = spec.highest, .value = &e.range_max, .limits = {.max = spec.longest_range, .slider_max = spec.range_slider, .unit = spec.PlaceUnit()}});
        out.push_back({.name = setting::kDamping, .value = &e.damping, .limits = {.max = 1000, .slider_max = 2}});
        out.push_back({.name = setting::kFriction, .value = &e.friction, .limits = {.max = spec.most_force, .unit = spec.ForceUnit()}});
    }
    if (!LeaderOf(p, e)) {
        out.push_back({.name = setting::kInNetwork, .value = &e.in_network});
        if (!e.in_network) {
            const auto [low, high] = HoldLimits(e);
            const bool slider = !spec.moves || spec.range_slider > 0;
            out.push_back({.name = spec.hold, .value = &e.hold, .limits = {.min = low, .max = high, .slider_min = slider ? low : 0, .slider_max = slider ? high : 0, .unit = spec.HoldUnit()},
                           .counts_as = HoldValue(e)});
        }
    }
    return out;
}

std::vector<Setting> SensorSettings(const ProjectData& p, SensorMount& s) {
    const SensorSpec& spec = SpecOf(s.kind);
    std::vector<Setting> out = {
        {.name = setting::kKind, .value = KindChoice(s.kind, AllSensorSpecs()), .then = [&p, &s] { SetUsualSensor(p, s); }},
        PresetSetting(s)};
    if (spec.feels) {
        out.push_back({.name = setting::kMeasuresUpTo, .value = &s.max_range, .limits = {.min = 0.1, .max = 1000, .slider_min = 2, .slider_max = 16, .unit = unit::kG}});
    } else {
        out.push_back({.name = setting::kMaxRange, .value = &s.max_range, .limits = {.min = std::max(0.01, static_cast<double>(s.min_range)), .max = 2000, .unit = unit::kMetres}});
        out.push_back({.name = setting::kBlindZone, .value = &s.min_range, .limits = {.max = s.max_range, .unit = unit::kMetres}});
    }
    out.push_back({.name = setting::kUpdateRate, .value = &s.update_hz, .limits = {.min = 1, .max = 1000, .unit = unit::kHertz}});
    AddErrors(out, s);
    if (spec.settings) for (auto& own : spec.settings(p, s)) out.push_back(std::move(own));
    if (!spec.follows && !spec.feels) {
        out.push_back(SeesSetting(setting::kSeesTerrain, s, kGeomGroupTerrain));
        out.push_back(SeesSetting(setting::kSeesObjects, s, kGeomGroupObstacle));
        out.push_back(SeesSetting(setting::kSeesRobot, s, kGeomGroupRobot));
    }
    return out;
}

std::vector<Setting> RobotSettings(ProjectData& p) { return {{.name = setting::kFixedInPlace, .value = &p.robot_fixed}}; }

std::vector<Setting> SettingsOf(ProjectData& p, std::string_view id) {
    if (id == kEnvironmentSettings) return EnvironmentSettings(p.sim);
    if (id == kProjectSettings) {
        auto out = ComputeSettings(p.sim);
        for (auto& list : {TrainerSettingsList(p.trainer), RewardSettingsList(p, p.rewards)}) out.insert(out.end(), list.begin(), list.end());
        return out;
    }
    const auto ref = FindEntity(p, id);
    if (!ref) return {};
    switch (ref->kind) {
        case EntityKind::Container: break;
        case EntityKind::Trigger: return TriggerSettings(p.triggers[ref->index]);
        case EntityKind::Obstacle: return ObstacleSettings(p.obstacles[ref->index]);
        case EntityKind::Robot: return RobotSettings(p);
        case EntityKind::Part: return PartSettings(p.parts[ref->index]);
        case EntityKind::Engine: return EngineSettings(p, p.engines[ref->index]);
        case EntityKind::Sensor: return SensorSettings(p, p.sensors[ref->index]);
    }
    return {};
}

}  // namespace boron::core
