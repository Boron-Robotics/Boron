#include "agent/tools/areas.h"
#include "agent/tools/things.h"
#include "core/components/engine_kinds.h"
#include "core/components/sensor_kinds.h"
#include "core/components/shapes.h"
#include "core/components/trigger_kinds.h"
#include "core/numbers.h"
#include "core/placing.h"
#include "core/settings/names.h"
#include "core/settings/setting.h"
#include "core/terrain/ground.h"
#include "core/text.h"

#include <array>

// Building the robot and its world, like in the Hierarchy and the 3D view.
namespace boron::agent {

namespace {

using core::EntityKind;
using core::Say;
using core::Vec3;
using core::Word;

// ---- What can be added ----

struct NewKind {
    std::string name;
    EntityKind kind;
    int sub;
};
const std::vector<NewKind>& NewKinds() {
    static const auto all = [] {
        std::vector<NewKind> out;
        const auto add = [&](EntityKind kind, const auto& specs) { for (size_t i = 0; i < specs.size(); ++i) out.push_back({Word(specs[i]->name), kind, static_cast<int>(i)}); };
        add(EntityKind::Obstacle, core::AllShapeSpecs());
        out.push_back({Word("entity.container"), EntityKind::Container, 0});
        out.push_back({Word("entity.robot"), EntityKind::Robot, 0});
        add(EntityKind::Trigger, core::AllTriggerSpecs());
        add(EntityKind::Engine, core::AllEngineSpecs());
        add(EntityKind::Sensor, core::AllSensorSpecs());
        return out;
    }();
    return all;
}
std::vector<std::string> KindNames() {
    std::vector<std::string> out;
    for (const auto& k : NewKinds()) out.push_back(k.name);
    return out;
}

std::string Create(const Workplace& at, const NewKind& kind, const std::string& parent) {
    auto& p = at.project;
    const auto frame = parent.empty() ? std::nullopt : core::EntityFrame(p, parent);
    const Vec3 where = frame ? frame->pos : Vec3{0, 0, core::TerrainHeightAt(p, 0, 0)};
    std::string id;
    switch (kind.kind) {
        case EntityKind::Robot: return core::AddRobot(p, where);
        case EntityKind::Container:
            id = core::AddContainer(p, "");
            core::SetEntityFrame(p, id, {core::Rigid{}.rot, where});
            break;
        case EntityKind::Obstacle: id = core::AddObstacle(p, static_cast<core::ProxyShape>(kind.sub), where); break;
        case EntityKind::Trigger: id = core::AddTrigger(p, static_cast<core::TriggerKind>(kind.sub), core::operator+(where, Vec3{0, 0, 1})); break;
        case EntityKind::Engine: return core::AddEngine(p, static_cast<core::EngineKind>(kind.sub), parent);
        case EntityKind::Sensor:
            id = core::AddSensor(p, static_cast<core::SensorKind>(kind.sub), parent);
            at.around.PutOnSurface(p, id);
            return id;
        case EntityKind::Part: return {};
    }
    if (!parent.empty()) core::PlaceInside(p, id, parent);
    return id;
}

// ---- Where things are ----

core::Transform* TransformOf(core::ProjectData& p, std::string_view id) {
    const auto ref = core::FindEntity(p, id);
    switch (ref->kind) {
        case EntityKind::Container: return &p.containers[ref->index].transform;
        case EntityKind::Obstacle: return &p.obstacles[ref->index].transform;
        case EntityKind::Robot: return &p.robot_pose;
        case EntityKind::Part: return &p.parts[ref->index].transform;
        default: return nullptr;
    }
}

Vec3& PositionOf(core::ProjectData& p, std::string_view id) {
    if (auto* t = TransformOf(p, id)) return t->pos;
    const auto ref = core::FindEntity(p, id);
    if (ref->kind == EntityKind::Trigger) return p.triggers[ref->index].pos;
    return ref->kind == EntityKind::Engine ? p.engines[ref->index].pos : p.sensors[ref->index].pos;
}

// Nothing for engines and sensors, which are pointed along a direction.
Vec3* RotationOf(core::ProjectData& p, std::string_view id) {
    if (auto* t = TransformOf(p, id)) return &t->rot_deg;
    const auto ref = core::FindEntity(p, id);
    return ref->kind == EntityKind::Trigger ? &p.triggers[ref->index].rot_deg : nullptr;
}

bool IsMount(const core::ProjectData& p, std::string_view id) { return core::FindEntity(p, id)->kind >= EntityKind::Engine; }

const std::array<const char*, 6>& Directions() {
    static const std::array<const char*, 6> all = {Word("mount.forward"), Word("mount.left"), Word("mount.up"), Word("mount.back"), Word("mount.right"), Word("mount.down")};
    return all;
}
std::vector<std::string> DirectionNames() { return {Directions().begin(), Directions().end()}; }

std::string PlaceText(core::ProjectData& p, std::string_view id) {
    std::string out = "- " + std::string(Word("field.position")) + ": " + core::PointText(PositionOf(p, id)) + " m";
    if (const auto* turned = RotationOf(p, id)) out += "\n- " + std::string(Word("field.rotation")) + ": " + core::PointText(*turned) + " deg";
    if (IsMount(p, id)) {
        const auto angles = core::AnglesOf(p, id);
        const auto along = core::DirectionOf(p, id);
        out += "\n- " + std::string(Word("field.point_along")) + ": ";
        out += along ? Directions()[static_cast<size_t>(*along)] : Say("ai_tool.scene.angles", {{"turn", core::FormatNumber(angles.turn)}, {"tilt", core::FormatNumber(angles.tilt)}});
    }
    return out;
}

// ---- The tools ----

void ListInside(const Workplace& at, const std::string& parent, int depth, std::string& out) {
    const auto& p = at.project;
    for (const auto& id : core::ChildrenOf(p, parent)) {
        const std::string name = NameOf(p, id);
        out += "\n" + std::string(static_cast<size_t>(depth) * 2, ' ') + "- **" + name + "** " + KindOf(p, id);
        if (core::HidesItself(p, id)) out += std::string(", ") + Word("ai_tool.scene.hidden");
        if (at.around.Locked().contains(id)) out += std::string(", ") + Word("ai_tool.scene.is_locked");
        if (FindThing(p, name).id != id) out += ", id `" + id + "`";  // its name is not enough
        ListInside(at, id, depth + 1, out);
    }
}

ToolResult List(const Workplace& at, const Inputs&) {
    std::string out = "# " + std::string(Word("entity.environment"));
    ListInside(at, "", 0, out);
    if (!at.project.has_robot) return Answer(out + "\n\n" + Word("ai_tool.scene.no_robot"));
    // The robot can be in the list above, or beside it.
    if (const auto top = core::ChildrenOf(at.project, ""); std::find(top.begin(), top.end(), core::kRobotId) == top.end()) {
        out += "\n\n# " + at.project.robot_name;
        ListInside(at, core::kRobotId, 0, out);
    }
    return Answer(out);
}

ToolResult Selected(const Workplace& at, const Inputs&) {
    std::string out;
    for (const auto& id : at.around.Selected()) {
        if (core::FindEntity(at.project, id)) out += "\n- **" + NameOf(at.project, id) + "** " + KindOf(at.project, id) + ", id `" + id + "`";
    }
    return Answer(out.empty() ? Word("ai_tool.scene.nothing_selected") : Word("ai_tool.scene.selected") + out);
}

ToolResult Read(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    const Found item = FindThing(p, in.Text("item"));
    if (!item) return Failed(item.why);
    std::string out = "# " + NameOf(p, item.id) + "\n" + KindOf(p, item.id) + ", id `" + item.id + "`\n";
    if (item.id != core::kRobotId) out += "- " + std::string(Word("field.inside")) + ": " + NameOf(p, core::ParentOf(p, item.id)) + "\n";
    out += PlaceText(p, item.id);
    if (const auto box = core::BoundsOf(p, item.id)) {
        const Vec3 size = core::operator-(box->hi, box->lo);
        out += "\n- " + std::string(Word("ai_tool.scene.size")) + ": " + core::PointText(size) + " m";
    }
    if (const auto inside = core::ChildrenOf(p, item.id); !inside.empty()) {
        std::vector<std::string> names;
        for (const auto& id : inside) names.push_back(NameOf(p, id));
        out += "\n- " + std::string(Word("field.items")) + ": " + Join(names);
    }
    if (const std::string partner = core::PartnerOf(p, item.id); !partner.empty()) out += "\n- " + Say("ai_tool.scene.pair", {{"name", NameOf(p, partner)}});
    if (core::IsHidden(p, item.id)) out += "\n- " + std::string(Word("ai_tool.scene.hidden_about"));
    return Answer(out + "\n\n" + Say("ai_tool.scene.more", {{"name", NameOf(p, item.id)}}));
}

ToolResult Add(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    const auto kind = *std::find_if(NewKinds().begin(), NewKinds().end(), [&](const auto& k) { return k.name == in.Text("kind"); });
    const bool mount = kind.kind >= EntityKind::Engine;
    if (kind.kind == EntityKind::Robot && p.has_robot) return Failed(Word("content.blocked.robot"));
    std::string parent;
    if (in.Has("on") && !core::SameName(in.Text("on"), "environment")) {
        const Found on = FindThing(p, in.Text("on"));
        if (!on) return Failed(on.why);
        parent = on.id;
        if (std::string why = LockedNote(at, parent); !why.empty()) return Failed(std::move(why));
    } else if (mount) {
        return Failed(Say("ai_tool.scene.needs_part", {{"kind", kind.name}}));
    }
    if (!core::CanHold(p, kind.kind, parent)) {
        return Failed(mount ? Say("ai_tool.scene.needs_part", {{"kind", kind.name}}) : Say("ai_tool.scene.cannot_hold", {{"kind", kind.name}, {"parent", NameOf(p, parent)}}));
    }
    const std::string id = Create(at, kind, parent);
    if (id.empty()) return Failed(Say("ai_tool.scene.cannot_hold", {{"kind", kind.name}, {"parent", NameOf(p, parent)}}));
    if (const auto position = in.Point("position")) PositionOf(p, id) = *position;
    if (in.Has("name")) core::RenameEntity(p, id, in.Text("name"));
    const std::string name = NameOf(p, id);
    return Changed(parent.empty() ? Say("ai_tool.scene.added", {{"name", name}}) : Say("ai_tool.scene.added_to", {{"name", name}, {"parent", NameOf(p, parent)}}));
}

ToolResult Remove(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    const Found item = FindThing(p, in.Text("item"));
    if (!item) return Failed(item.why);
    if (std::string why = LockedInsideNote(at, item.id); !why.empty()) return Failed(std::move(why));
    const std::string name = NameOf(p, item.id);
    const auto count = [&] { return p.containers.size() + p.triggers.size() + p.obstacles.size() + p.parts.size() + p.engines.size() + p.sensors.size() + p.has_robot; };
    const size_t before = count();
    core::RemoveEntity(p, item.id);
    const size_t inside = before - count() - 1;
    return Changed(inside ? Say("ai_tool.scene.removed_with", {{"name", name}, {"count", inside}}) : Say("ai_tool.scene.removed", {{"name", name}}));
}

ToolResult Move(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    const Found item = FindThing(p, in.Text("item"));
    if (!item) return Failed(item.why);
    Found to;
    if (!core::SameName(in.Text("to"), "environment")) to = FindThing(p, in.Text("to"));
    if (!to) return Failed(to.why);
    for (const auto& why : {LockedInsideNote(at, item.id), LockedNote(at, to.id)}) if (!why.empty()) return Failed(why);
    const std::string name = NameOf(p, item.id), parent = NameOf(p, to.id);
    if (core::ParentOf(p, item.id) == to.id && item.id != core::kRobotId) return Answer(Say("ai_tool.scene.already_there", {{"name", name}, {"parent", parent}}));
    if (!core::CanMove(p, item.id, to.id)) return Failed(Say("ai_tool.scene.cannot_move", {{"name", name}, {"parent", parent}}));
    // Outside the robot there are no engines and sensors.
    if (const auto mounts = core::MountsWithin(p, item.id); !mounts.empty() && !core::InRobot(p, to.id)) {
        std::vector<std::string> names;
        for (const auto& id : mounts) names.push_back(NameOf(p, id));
        return Failed(Say("ai_tool.scene.would_lose", {{"name", name}, {"mounts", Join(names)}}));
    }
    core::MoveEntity(p, item.id, to.id);
    KeepPair(at, item.id);
    return Changed(Say("ai_tool.scene.moved", {{"name", name}, {"parent", parent}}));
}

ToolResult Place(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    const Found item = FindThing(p, in.Text("item"));
    if (!item) return Failed(item.why);
    if (std::string why = LockedNote(at, item.id); !why.empty()) return Failed(std::move(why));
    const std::string name = NameOf(p, item.id);
    const bool angles = in.Has("turn") || in.Has("tilt");
    if (!in.Has("position") && !in.Has("rotation") && !in.Has("along") && !angles) return Failed(Word("ai_tool.scene.place_what"));
    if ((in.Has("along") || angles) && !IsMount(p, item.id)) return Failed(Say("ai_tool.scene.use_rotation", {{"name", name}}));
    if (in.Has("along") && angles) return Failed(Word("ai_tool.scene.along_or_angles"));
    Vec3* rotation = RotationOf(p, item.id);
    if (in.Has("rotation") && !rotation) return Failed(Say("ai_tool.scene.use_along", {{"name", name}}));
    if (const auto to = in.Point("position")) PositionOf(p, item.id) = *to;
    if (const auto to = in.Point("rotation")) *rotation = *to;
    if (in.Has("along")) {
        const auto names = DirectionNames();
        core::PointAlong(p, item.id, core::VectorOf(static_cast<core::Direction>(std::find(names.begin(), names.end(), in.Text("along")) - names.begin())));
    }
    if (angles) {
        const auto now = core::AnglesOf(p, item.id);
        const core::TurnTilt next{in.Number("turn").value_or(now.turn), in.Number("tilt").value_or(now.tilt)};
        if (std::abs(next.turn) > 180 || std::abs(next.tilt) > 90) return Failed(Word("ai_tool.scene.angle_limits"));
        core::SetAngles(p, item.id, next);
    }
    KeepPair(at, item.id);
    return Changed(Say("ai_tool.scene.placed", {{"name", name}}), PlaceText(p, item.id));
}

ToolResult Mirror(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    const Found item = FindThing(p, in.Text("item"));
    if (!item) return Failed(item.why);
    const std::string name = NameOf(p, item.id);
    if (std::string why = LockedNote(at, core::ParentOf(p, item.id)); !why.empty()) return Failed(std::move(why));
    if (const std::string partner = core::PartnerOf(p, item.id); !partner.empty()) return Failed(Say("ai_tool.scene.has_pair", {{"name", name}, {"partner", NameOf(p, partner)}}));
    const int axis = in.Has("across") ? in.Text("across")[0] - 'X' : core::kLeftRight;
    const std::string twin = core::MirrorEntity(p, item.id, axis);
    if (twin.empty()) return Failed(Say("ai_tool.scene.cannot_mirror", {{"name", name}}));
    return Changed(Say("ai_tool.scene.mirrored", {{"name", name}, {"twin", NameOf(p, twin)}}));
}

ToolResult Rename(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    const Found item = FindThing(p, in.Text("item"));
    if (!item) return Failed(item.why);
    if (std::string why = LockedNote(at, item.id); !why.empty()) return Failed(std::move(why));
    const std::string before = NameOf(p, item.id), name = core::TrimName(in.Text("name"));
    if (name.empty()) return Failed(Word("ai_tool.scene.empty_name"));
    if (name != before && FindThing(p, name).id != item.id && FindThing(p, name)) return Failed(Say("ai_tool.scene.name_taken", {{"name", name}}));
    if (!core::RenameEntity(p, item.id, name)) return Answer(Say("ai_tool.scene.has_name", {{"name", name}}));
    return Changed(Say("ai_tool.scene.renamed", {{"before", before}, {"name", name}}));
}

ToolResult Duplicate(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    const Found item = FindThing(p, in.Text("item"));
    if (!item) return Failed(item.why);
    if (std::string why = LockedNote(at, core::ParentOf(p, item.id)); !why.empty()) return Failed(std::move(why));
    const std::string name = NameOf(p, item.id);
    const auto copies = core::DuplicateEntities(p, std::array{item.id});
    if (copies.empty()) return Failed(Say("ai_tool.scene.cannot_copy", {{"name", name}}));
    return Changed(Say("ai_tool.scene.duplicated", {{"name", name}, {"copy", NameOf(p, copies.front())}}));
}

// ---- The list ----

constexpr ToolInput kItem{"item", "ai_tool.input.item"};

constexpr ToolInput kOne[] = {kItem};
constexpr ToolInput kAdd[] = {{"kind", "ai_tool.input.kind", InputKind::Text, true, KindNames}, {"on", "ai_tool.input.on", InputKind::Text, false},
                              {"name", "ai_tool.input.new_name", InputKind::Text, false}, {"position", "ai_tool.input.position", InputKind::Point, false}};
constexpr ToolInput kMove[] = {kItem, {"to", "ai_tool.input.to"}};
constexpr ToolInput kPlace[] = {kItem, {"position", "ai_tool.input.position", InputKind::Point, false}, {"rotation", "ai_tool.input.rotation", InputKind::Point, false},
                                {"along", "ai_tool.input.along", InputKind::Text, false, DirectionNames}, {"turn", "ai_tool.input.turn", InputKind::Number, false},
                                {"tilt", "ai_tool.input.tilt", InputKind::Number, false}};
constexpr ToolInput kMirror[] = {kItem, {"across", "ai_tool.input.across", InputKind::Text, false, [] { return std::vector<std::string>{"X", "Y", "Z"}; }}};
constexpr ToolInput kRename[] = {kItem, {"name", "ai_tool.input.new_name"}};

constexpr Tool kTools[] = {
    {ToolArea::Scene, "list", "ai_tool.about.scene_list", {}, false, List},
    {ToolArea::Scene, "selected", "ai_tool.about.scene_selected", {}, false, Selected},
    {ToolArea::Scene, "read", "ai_tool.about.scene_read", kOne, false, Read},
    {ToolArea::Scene, "add", "ai_tool.about.scene_add", kAdd, true, Add},
    {ToolArea::Scene, "remove", "ai_tool.about.scene_remove", kOne, true, Remove},
    {ToolArea::Scene, "move", "ai_tool.about.scene_move", kMove, true, Move},
    {ToolArea::Scene, "place", "ai_tool.about.scene_place", kPlace, true, Place},
    {ToolArea::Scene, "mirror", "ai_tool.about.scene_mirror", kMirror, true, Mirror},
    {ToolArea::Scene, "rename", "ai_tool.about.scene_rename", kRename, true, Rename},
    {ToolArea::Scene, "duplicate", "ai_tool.about.scene_duplicate", kOne, true, Duplicate},
};

}  // namespace

std::span<const Tool> SceneTools() { return kTools; }

}  // namespace boron::agent
