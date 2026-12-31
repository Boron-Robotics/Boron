#include "studio/panels/scene_panels.h"

#include "core/settings/setting_names.h"
#include "core/units.h"
#include "studio/panels/terrain_panel.h"

#include "core/components/shapes.h"
#include "core/graph.h"
#include "core/placing.h"
#include "core/air.h"
#include "core/scene_ops.h"
#include "core/text.h"
#include "studio/components/engine_looks.h"
#include "studio/components/sensor_looks.h"
#include "studio/components/setting_rows.h"
#include "studio/components/trigger_looks.h"
#include "studio/panels/device_panel.h"
#include "studio/panels/hierarchy_panel.h"
#include "studio/panels/settings_help.h"
#include "studio/panels/touch_rules_panel.h"
#include "studio/view/mounts.h"

#include <cstdio>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>

namespace boron::studio {

using namespace ui;
using core::Say;
using core::Word;
using core::EntityKind;
using core::ProxyShape;
using core::TriggerKind;
using core::operator+;

namespace {

std::vector<const char*> SensorKindNames() {
    std::vector<const char*> out;
    for (const auto* look : AllSensorLooks()) out.push_back(Word(look->choice));
    return out;
}

// Lists everything in the robot that `id` can move to. The choice goes to `out_parent`.
void ParentSelect(const char* label, const core::ProjectData& p, const std::string& id, std::string* out_parent) {
    std::vector<const char*> names;
    std::vector<std::string> ids;
    const auto add = [&](const auto& items) {
        for (const auto& e : items) {
            if (core::InRobot(p, e.id) && core::CanMove(p, id, e.id)) {
                names.push_back(e.name.c_str());
                ids.push_back(e.id);
            }
        }
    };
    if (core::CanMove(p, id, core::kRobotId)) {
        names.push_back(p.robot_name.c_str());
        ids.emplace_back(core::kRobotId);
    }
    add(p.parts);
    add(p.containers);
    const auto at = std::find(ids.begin(), ids.end(), core::ParentOf(p, id));
    int idx = static_cast<int>(at - ids.begin());
    if (at == ids.end()) {  // not attached to anything yet
        names.push_back(Word("field.none"));
        ids.emplace_back();
    }
    if (PropertySelect("parent", label, &idx, names, 150)) *out_parent = ids[static_cast<size_t>(idx)];
}

// Says what the position is relative to.
void InsideRow(const core::ProjectData& p, const std::string& id) {
    if (const auto parent = core::FindEntity(p, core::ParentOf(p, id))) PropertyValue(Word("field.inside"), core::EntityName(p, *parent));
}

bool PlaceRows(core::Transform& t) {
    bool c = PropertyVec3("pos", Word("field.position_m"), t.pos.data());
    c |= PropertyVec3("rot", Word("field.rotation_deg"), t.rot_deg.data(), 0.5f, "%.1f");
    return c;
}

// The shape that collides. Its sizes are called differently once it is scaled.
bool ShapeRows(SettingRows& rows) {
    bool c = false;
    for (const char* name : {core::setting::kShape, core::setting::kHalfExtentsM, core::setting::kHalfExtentsScaled, core::setting::kShapeCenterM, core::setting::kShapeCenterScaled}) c |= rows.Row(name);
    return c;
}

bool ContainerDetails(const core::ProjectData& p, core::Container& box) {
    bool c = false;
    CardBox("##container", Word("entity.container"), [&] {
        c |= PropertyString("name", Word("field.name"), &box.name);
        InsideRow(p, box.id);
        c |= PlaceRows(box.transform);
        PropertyValue(Word("field.items"), std::to_string(core::ChildrenOf(p, box.id).size()));
        Text(TextVariant::Label, TextTone::Disabled, Word("inspector.container_moves"));
    });
    return c;
}

bool TriggerDetails(const core::ProjectData& p, core::TriggerVolume& t) {
    SettingRows rows([&] { return core::TriggerSettings(t); });
    bool c = false;
    CardBox("##trig", Word("card.trigger"), [&] {
        c |= PropertyString("name", Word("field.name"), &t.name);
        c |= rows.Row(core::setting::kKind);
        InsideRow(p, t.id);
        c |= PropertyVec3("pos", Word("field.position_m"), t.pos.data(), 0.05f);
        c |= PropertyVec3("rot", Word("field.rotation_deg"), t.rot_deg.data(), 0.5f, "%.1f");
        c |= rows.Row(core::setting::kHalfExtentsM);
        if (const auto own = LookOf(t.kind).rows) c |= own(p, rows, t);
    });
    return c;
}

bool ObstacleDetails(const core::ProjectData& p, core::Obstacle& o) {
    SettingRows rows([&] { return core::ObstacleSettings(o); });
    bool c = false;
    CardBox("##obs", Word("entity.object"), [&] {
        c |= PropertyString("name", Word("field.name"), &o.name);
        InsideRow(p, o.id);
        c |= PlaceRows(o.transform);
        c |= rows.Row(core::setting::kScale);
        if (!o.glb_relpath.empty()) PropertyValue(Word("field.mesh"), std::filesystem::path(o.glb_relpath).filename().string());
    });
    CardBox("##obsphys", Word("card.collision"), [&] {
        c |= ShapeRows(rows);
        for (const char* name : {core::setting::kMass, core::setting::kStartJitterM, core::setting::kSurface, core::setting::kGrip, core::setting::kFinish}) c |= rows.Row(name);
        Text(TextVariant::Label, TextTone::Disabled, Word("inspector.finish"));
        Text(TextVariant::Label, TextTone::Disabled, o.mass > 0 ? Word("inspector.object_moves") : Word("inspector.object_fixed"));
    });
    return c;
}

bool PartDetails(const core::ProjectData& p, core::RobotPart& part, std::string* new_parent) {
    SettingRows rows([&] { return core::PartSettings(part); });
    bool c = false;
    CardBox("##part", Word("entity.part"), [&] {
        c |= PropertyString("name", Word("field.name"), &part.name);
        ParentSelect(Word("field.parent"), p, part.id, new_parent);
        c |= PlaceRows(part.transform);
        c |= rows.Row(core::setting::kScale);
        if (!part.glb_relpath.empty()) PropertyValue(Word("field.mesh"), std::filesystem::path(part.glb_relpath).filename().string());
    });
    CardBox("##partphys", Word("card.mass"), [&] {
        for (const char* name : {core::setting::kMass, core::setting::kSurface, core::setting::kGrip}) c |= rows.Row(name);
        c |= rows.Row(core::setting::kRolls, 150);
        if (part.roll != core::RollKind::None) {
            c |= rows.Row(core::setting::kBearingFriction);
            const bool round = part.shape == ProxyShape::Cylinder || part.shape == ProxyShape::Capsule;
            if (core::TurnedByHinge(p, part)) Text(TextVariant::Label, TextTone::Warning, Word("inspector.hinge_turns"));
            else if (round && part.roll != core::RollKind::Z) Text(TextVariant::Label, TextTone::Warning, Word("inspector.wheel_axis"));
        }
        c |= ShapeRows(rows);
    });
    c |= TouchRulesCard(p, part);
    CardBox("##aero", Word("card.aero"), [&] {
        c |= rows.Row(core::setting::kLiftOn);
        if (!part.aero.enabled) {
            c |= rows.Row(core::setting::kAirDrag);
            Text(TextVariant::Label, TextTone::Disabled, Word("inspector.air_drag"));
            return;
        }
        for (const char* name : {core::setting::kArea, core::setting::kLiftAt0, core::setting::kLiftSlope, core::setting::kDragBase, core::setting::kStallAngle, core::setting::kAeroCenterM, core::setting::kChordDirection, core::setting::kLiftDirection}) c |= rows.Row(name);
        if (!core::HasWingDirections(part.aero)) Text(TextVariant::Label, TextTone::Warning, Word("inspector.wing_directions"));
    });
    return c;
}

// Where an engine or sensor points: buttons for the usual directions, and angles for any other.
// `exact` draws the direction as the project stores it, which is seen from the part.
bool PointingRows(Editor& ed, const std::string& id, const std::function<bool()>& exact) {
    auto& p = ed.project;
    bool c = false;
    Gap(4);
    Text(TextVariant::Control, TextTone::Primary, Word("mount.from_robot"));
    LabelAbove(Word("field.point_along"));
    const std::array kNames = {Word("mount.forward"), Word("mount.left"), Word("mount.up"), Word("mount.back"), Word("mount.right"), Word("mount.down")};
    const auto now = core::DirectionOf(p, id);
    if (const int to = ButtonGrid("along", kNames, 3, now ? static_cast<int>(*now) : -1); to >= 0) {
        core::PointAlong(p, id, core::VectorOf(static_cast<core::Direction>(to)));
        c = true;
    }
    if (Button(Word("mount.turn_around"), {.size = ButtonSize::Sm, .width = -1, .tooltip = Word("mount.turn_around_tip")})) {
        core::TurnAround(p, id);
        c = true;
    }
    core::TurnTilt angles = core::AnglesOf(p, id);
    bool turned = PropertyNumber("turn", Word("field.turn"), &angles.turn, {.min = -180, .max = 180, .slider_min = -180, .slider_max = 180, .unit = core::unit::kDegrees});
    turned |= PropertyNumber("tilt", Word("field.tilt"), &angles.tilt, {.min = -90, .max = 90, .slider_min = -90, .slider_max = 90, .unit = core::unit::kDegrees});
    if (turned) core::SetAngles(p, id, angles);
    c |= turned;
    if (Foldout("exact", Word("mount.from_part"))) c |= exact();
    return c;
}

// Below the place of an engine or sensor. A hinge or piston belongs where its part turns or slides, not on the surface.
bool PlacingNotes(Editor& ed, const std::string& id, bool surface, ModelCache* models) {
    bool c = false;
    if (const auto it = ed.mount_problems.find(id); it != ed.mount_problems.end()) Paragraph(TextVariant::Label, TextTone::Warning, it->second);
    Paragraph(TextVariant::Label, TextTone::Disabled, Word("mount.drag_hint"));
    if (surface && Button(Word("mount.put_on_surface"), {.size = ButtonSize::Sm, .width = -1, .tooltip = Word("mount.put_on_surface_tip")})) c = PutOnSurface(ed.project, id, models);
    return c;
}

bool EngineDetails(Editor& ed, core::EngineMount& e, std::string* new_parent, ModelCache* models) {
    const auto& p = ed.project;
    SettingRows rows([&] { return core::EngineSettings(p, e); });
    bool c = false;
    CardBox("##eng", Word("entity.engine"), [&] {
        c |= PropertyString("name", Word("field.name"), &e.name);
        c |= rows.Row(core::setting::kKind);
        // After the choice of its kind.
        const core::EngineSpec& spec = core::SpecOf(e.kind);
        const EngineLook& look = LookOf(e.kind);
        ParentSelect(Word(look.part), p, e.id, new_parent);
        c |= rows.Row(spec.max_force);
        c |= rows.Row(core::setting::kFollows, 150);
        c |= rows.Row(core::setting::kFollowShare);
        if (!e.follows_id.empty()) Paragraph(TextVariant::Label, TextTone::Disabled, Word("inspector.follows"));
        c |= rows.Row(core::setting::kBrainSets);
        if (core::GoesToPosition(e)) Paragraph(TextVariant::Label, TextTone::Disabled, Word(look.sets_hint));
        const bool power = !core::GoesToPosition(e);
        const auto [low_power, high_power] = core::PowerLimits(e);
        c |= rows.Row(core::setting::kMinPower);
        c |= rows.Row(core::setting::kMaxPower);
        if (power && spec.moves && !core::IsWheel(e) && (low_power >= 0 || high_power <= 0)) {
            Paragraph(TextVariant::Label, TextTone::Warning, Word("inspector.one_way"));
        }
        if (core::IsWheel(e)) {
            c |= rows.Row(core::setting::kMaxSpeed);
            const auto* wheel = core::OwningPart(p, e.id);
            const bool round = wheel && (wheel->shape == core::ProxyShape::Cylinder || wheel->shape == core::ProxyShape::Sphere);
            if (e.max_speed <= 0) Text(TextVariant::Label, TextTone::Disabled, Word("inspector.speed_none"));
            else if (round) {
                char speed[32];
                std::snprintf(speed, sizeof(speed), "%.3g", static_cast<double>(e.max_speed * wheel->half_extents[0] * std::abs(wheel->transform.scale[0])) * 2 * 3.14159265 / 60);
                Text(TextVariant::Label, TextTone::Disabled, Say("inspector.speed_on_ground", {{"speed", speed}}));
            }
        }
        c |= rows.Row(core::setting::kResponseLag);
        if (spec.moves) {
            for (const char* name : {spec.lowest, spec.highest, core::setting::kDamping, core::setting::kFriction}) c |= rows.Row(name);
            if (e.friction >= e.max_force) Text(TextVariant::Label, TextTone::Warning, Word("inspector.friction_wins"));
            if (!core::HasLimits(e)) Text(TextVariant::Label, TextTone::Disabled, Word("inspector.no_limit"));
            const auto* part = core::OwningPart(p, e.id);
            // What it moves takes along everything below, so something must stay behind.
            const bool alone = part && std::none_of(p.parts.begin(), p.parts.end(), [&](const auto& other) {
                for (std::string at = other.id; !at.empty(); at = core::ParentOf(p, at)) if (at == part->id) return false;
                return true;
            });
            if (alone) Text(TextVariant::Label, TextTone::Warning, Word("inspector.engine_alone"));
        }
        if (spec.moves) {
            const bool limited = core::HasLimits(e);
            const double low = limited ? e.range_min : -look.try_to, high = limited ? e.range_max : look.try_to;
            float tried = ed.Tried();
            if (PropertyNumber("try", Word("field.try_it"), &tried, {.min = low, .max = high, .slider_min = low, .slider_max = high, .unit = spec.PlaceUnit()})) ed.Try(tried);
            Paragraph(TextVariant::Label, TextTone::Disabled, Word("mount.try_hint"));
        }
        c |= PropertyVec3("pos", Word("field.mount_position_m"), e.pos.data());
        c |= PlacingNotes(ed, e.id, !spec.moves, models);
        c |= PointingRows(ed, e.id, [&] { return PropertyVec3("axis", Word("field.axis"), e.axis.data()); });
    });
    return c;
}

bool SensorDetails(Editor& ed, core::SensorMount& s, std::string* new_parent, ModelCache* models) {
    const auto& p = ed.project;
    SettingRows rows([&] { return core::SensorSettings(p, s); });
    bool c = false;
    CardBox("##sens", Word("entity.sensor"), [&] {
        c |= PropertyString("name", Word("field.name"), &s.name);
        c |= rows.Row(core::setting::kKind, 130, SensorKindNames());
        const SensorLook& look = LookOf(s.kind);  // after the choice of its kind
        if (look.first_rows) c |= look.first_rows(ed, rows, s);
        ParentSelect(Word("field.mounted_on"), p, s.id, new_parent);
        c |= rows.Row(core::setting::kWorksLike, 170);
        if (core::IsPerfect(s)) {
            Paragraph(TextVariant::Label, TextTone::Warning, Word("inspector.perfect_sensor"));
            if (Button(Word("inspector.make_realistic"), {.size = ButtonSize::Sm, .width = -1, .tooltip = Word("inspector.make_realistic_tip")})) {
                core::MakeRealistic(s);
                c = true;
            }
        }
        for (const char* name : {core::setting::kMaxRange, core::setting::kMeasuresUpTo, core::setting::kBlindZone, core::setting::kUpdateRate}) c |= rows.Row(name);
        if (look.rows) c |= look.rows(ed, rows, s);
        if (Foldout("errors", Word("inspector.sensor_errors"))) {
            for (const char* name : {core::setting::kNoiseStd, core::setting::kNoiseGrowth, core::setting::kFixedError, core::setting::kStep, core::setting::kDropout, core::setting::kDelay, core::setting::kBeam, core::setting::kSunLimit}) c |= rows.Row(name);
        }
        if (!core::SpecOf(s.kind).follows && !core::SpecOf(s.kind).feels) {
            Gap(2);
            LabelAbove(Word("field.group_mask"));
            c |= GeomGroupMaskRow("mask", &s.geomgroup_mask);
            Text(TextVariant::Label, TextTone::Disabled, Word("inspector.group_mask"));
        }
        c |= PropertyVec3("pos", Word("field.mount_position_m"), s.pos.data());
        c |= PlacingNotes(ed, s.id, !core::SpecOf(s.kind).feels, models);
        c |= PointingRows(ed, s.id, [&] { return PropertyVec3("rot", Word("field.rotation_deg"), s.rot_deg.data(), 0.5f, "%.1f"); });
    });
    return c;
}

void EnvironmentCard(Editor& ed) {
    CardBox("##env", Word("card.environment"), [&] {
        SettingRows rows([&] { return core::EnvironmentSettings(ed.project.sim); });
        bool c = false;
        for (const char* name : {core::setting::kGravity, core::setting::kWindMs, core::setting::kGusts, core::setting::kWindChange, core::setting::kCalmNearGround, core::setting::kTemperature, core::setting::kSunlight}) c |= rows.Row(name);
        if (c) ed.Changed();
    });
}

bool RobotDetails(core::ProjectData& p) {
    bool c = false;
    CardBox("##robot", Word("entity.robot"), [&] {
        c |= PropertyString("name", Word("field.name"), &p.robot_name);
        c |= PlaceRows(p.robot_pose);
        if (SettingRows rows([&] { return core::RobotSettings(p); }); rows.Row(core::setting::kFixedInPlace)) c = true;
        const core::RobotTotals totals = core::TotalsOf(p);
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.3f kg", totals.mass);
        PropertyValue(Word("field.total_mass"), buf);
        PropertyValue(Word("entity.parts"), std::to_string(totals.parts));
        PropertyValue(Word("entity.engines"), std::to_string(totals.engines));
        PropertyValue(Word("entity.sensors"), std::to_string(totals.sensors));
        if (p.parts.empty()) Text(TextVariant::Label, TextTone::Warning, Word("inspector.robot_empty"));
        else Text(TextVariant::Label, TextTone::Disabled, Word("inspector.robot_start"));
    });
    return c;
}

}  // namespace

void EntityEdited(Editor& ed) {
    const auto tops = core::TopLevelOf(ed.project, ed.Selection());
    for (const auto& id : tops) {
        // With both sides selected, each was edited itself.
        const std::string partner = core::PartnerOf(ed.project, id);
        if (std::none_of(tops.begin(), tops.end(), [&](const auto& top) { return core::IsWithin(ed.project, partner, top); })) {
            core::SyncPartner(ed.project, id);
        }
    }
    ed.Changed();
}

namespace {

// What several selected things are, and what can be done to all of them.
void SeveralDetails(Editor& ed, const std::vector<std::string>& ids) {
    CardBox("##several", Say("inspector.several", {{"count", ids.size()}}), [&] {
        const std::array<const char*, 7> kNames = {Word("entity.containers"), Word("entity.triggers"), Word("entity.objects"), Word("entity.robot"), Word("inspector.robot_parts"), Word("entity.engines"), Word("entity.sensors")};
        std::array<int, kNames.size()> counts{};
        for (const auto& id : ids) ++counts[static_cast<size_t>(core::FindEntity(ed.project, id)->kind)];
        for (size_t i = 0; i < counts.size(); ++i) if (counts[i]) PropertyValue(kNames[i], std::to_string(counts[i]));
        Paragraph(TextVariant::Label, TextTone::Disabled, Word("inspector.several_hint"));
    });
    const bool copy = CanCopySelected(ed);
    const char* why = copy ? nullptr : Word("inspector.one_robot");
    if (Button(Word("common.duplicate"), {.size = ButtonSize::Sm, .disabled = !copy, .tooltip = why})) DuplicateSelected(ed);
    ImGui::SameLine();
    if (Button(Word("common.group"), {.size = ButtonSize::Sm, .disabled = !copy, .tooltip = why})) GroupSelected(ed);
    ImGui::SameLine();
    if (Button(Word("common.delete"), {.variant = ButtonVariant::Danger, .size = ButtonSize::Sm})) DeleteSelected(ed);
}

}  // namespace

void RenderDetailsPanel(Editor& ed, ModelCache* models) {
    auto& p = ed.project;
    if (const auto ids = ed.Selection(); ids.size() > 1) {
        SeveralDetails(ed, ids);
        return;
    }
    const auto ref = core::FindEntity(p, ed.selected);
    if (!ref) {
        if (ed.selected == kSelectTerrain) RenderTerrainPanel(ed);
        else EnvironmentCard(ed);
        return;
    }

    ImGui::PushID(ed.selected.c_str());
    bool changed = false;
    std::string new_parent;  // applied once the panel is done reading the entity
    switch (ref->kind) {
        case EntityKind::Container: changed = ContainerDetails(p, p.containers[ref->index]); break;
        case EntityKind::Trigger: changed = TriggerDetails(p, p.triggers[ref->index]); break;
        case EntityKind::Obstacle: changed = ObstacleDetails(p, p.obstacles[ref->index]); break;
        case EntityKind::Robot: changed = RobotDetails(p); break;
        case EntityKind::Part: changed = PartDetails(p, p.parts[ref->index], &new_parent); break;
        case EntityKind::Engine: changed = EngineDetails(ed, p.engines[ref->index], &new_parent, models); break;
        case EntityKind::Sensor: changed = SensorDetails(ed, p.sensors[ref->index], &new_parent, models); break;
    }
    if (!new_parent.empty()) changed = core::MoveEntity(p, ed.selected, new_parent) || changed;
    if (changed) EntityEdited(ed);
    if (Button(Word("common.delete"), {.variant = ButtonVariant::Danger, .size = ButtonSize::Sm})) DeleteSelected(ed);
    ImGui::PopID();
}

void RenderSettingsPanel(Editor& ed, DevicePanel& device) {
    auto& p = ed.project;
    bool c = false;
    CardBox("##compute", Word("card.compute"), [&] {
        SettingRows rows([&] { return core::ComputeSettings(p.sim); });
        for (const char* name : {core::setting::kInstances, core::setting::kKeepSmooth, core::setting::kPhysicsRate, core::setting::kBrainRate}) c |= rows.Row(name);
        PropertyValue(Word("setting.steps_per_action"), std::to_string(p.sim.physics_hz / std::max(1u, p.sim.brain_hz)));
        c |= rows.Row(core::setting::kMaxEpisode);
    });
    device.Render(ed);
    CardBox("##ppo", Word("card.trainer"), [&] {
        SettingRows rows([&] { return core::TrainerSettingsList(p.trainer); });
        for (const char* name : {core::setting::kAlgorithm, core::setting::kOptimizer}) c |= rows.Row(name, 90);
        for (const char* name : {core::setting::kBatchSize, core::setting::kMiniBatch, core::setting::kEpochs, core::setting::kLearnRate, core::setting::kGamma, core::setting::kEntropy}) c |= rows.Row(name);
    });
    CardBox("##rew", Word("card.rewards"), [&] {
        SettingRows rows([&] { return core::RewardSettingsList(p, p.rewards); });
        for (const char* name : {core::setting::kProgress, core::setting::kProgressAround, core::setting::kGoalBonus, core::setting::kReach, core::setting::kLift, core::setting::kObjectBonus, core::setting::kPace, core::setting::kPaceSpeed, core::setting::kAlive, core::setting::kCrash,
                                 core::setting::kClearance, core::setting::kAttitude, core::setting::kEffort, core::setting::kSmoothness, core::setting::kTime, core::setting::kTouch, core::setting::kHardLanding}) c |= rows.Row(name);
        PropertyValue(Word("card.touch_rules"), SettingValuesOf(p).at(Word("card.touch_rules")));
        c |= TouchRulesTable(p);
    });
    if (c) ed.Changed();
}

}  // namespace boron::studio
