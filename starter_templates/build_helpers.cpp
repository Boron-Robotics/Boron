#include "starter_templates/build_helpers.h"

#include "core/graph.h"
#include "core/math3d.h"
#include "core/scene_ops.h"

#include <algorithm>
#include <array>
#include <map>

namespace boron::starter_templates {

core::TriggerVolume MakeTrigger(
    const char* id, const char* name, core::TriggerKind kind, core::Vec3 pos, core::Vec3 half) {
    core::TriggerVolume t;
    t.id = id;
    t.name = name;
    t.kind = kind;
    t.pos = pos;
    t.half_extents = half;
    return t;
}

core::RobotPart MakePart(
    const char* id, const char* name, const char* parent, core::Vec3 pos, core::Vec3 half, float mass) {
    core::RobotPart p;
    p.id = id;
    p.name = name;
    p.parent_id = parent;
    p.transform.pos = pos;
    p.half_extents = half;
    p.mass = mass;
    return p;
}

core::EngineMount MakeEngine(
    const char* id, const char* name, core::EngineKind kind, const char* part,
    core::Vec3 pos, core::Vec3 axis, float max_force, float lag, float range) {
    core::EngineMount e;
    e.id = id;
    e.name = name;
    e.kind = kind;
    e.part_id = part;
    e.pos = pos;
    e.axis = axis;
    e.max_force = max_force;
    if (kind != core::EngineKind::Thruster) e.friction = core::UsualFriction(max_force);
    core::SetUsualPowerLimits(e);
    e.lag_alpha = lag;
    e.range_min = -range;
    e.range_max = range;
    return e;
}

core::RobotPart& AddPartAt(core::ProjectData& p, const char* id, const char* name, const char* parent, core::ProxyShape shape,
                           core::Vec3 at, core::Vec3 half, float mass, core::Vec3 rot_deg) {
    p.has_robot = true;
    p.parts.push_back(MakePart(id, name, parent, {0, 0, 0}, half, mass));
    p.parts.back().shape = shape;
    core::SetEntityFrame(p, id, {core::MatFromEulerDeg(rot_deg), at});
    return p.parts.back();
}

core::EngineMount& AddEngineAt(core::ProjectData& p, const char* id, const char* name, core::EngineKind kind, const char* part,
                               core::Vec3 at, core::Vec3 axis, float max_force, float lag) {
    const core::Rigid to_part = core::Inverse(core::EntityFrame(p, part).value_or(core::Rigid{}));
    p.engines.push_back(MakeEngine(id, name, kind, part, to_part.Apply(at), core::operator*(to_part.rot, axis), max_force, lag, 0));
    return p.engines.back();
}

core::EngineMount& AddServoAt(core::ProjectData& p, const char* id, const char* name, core::EngineKind kind, const char* part,
                              core::Vec3 at, core::Vec3 axis, float max_force, float lag, float lowest, float highest) {
    auto& e = AddEngineAt(p, id, name, kind, part, at, axis, max_force, lag);
    e.to_position = true;
    e.range_min = lowest;
    e.range_max = highest;
    return e;
}

core::SensorMount& AddSensorAt(core::ProjectData& p, const char* id, const char* name, core::SensorKind kind, const char* part, core::Vec3 at, core::Vec3 rot_deg) {
    core::SensorMount s;
    s.id = id;
    s.name = name;
    s.kind = kind;
    s.part_id = part;
    core::SetUsualSensor(p, s);
    p.sensors.push_back(std::move(s));
    core::SetEntityFrame(p, id, {core::MatFromEulerDeg(rot_deg), at});
    return p.sensors.back();
}

core::Obstacle& AddBlock(core::ProjectData& p, const std::string& group, const char* id, const char* name, core::Vec3 at, core::Vec3 half) {
    core::Obstacle o;
    o.id = id;
    o.name = name;
    o.parent_id = group;
    o.shape = core::ProxyShape::Box;
    o.transform.pos = at;
    o.half_extents = half;
    p.obstacles.push_back(std::move(o));
    return p.obstacles.back();
}

std::string AddGroup(core::ProjectData& p, const char* id, const char* name) {
    core::Container c;
    c.id = id;
    c.name = name;
    p.containers.push_back(std::move(c));
    return id;
}

void SetAero(core::RobotPart& p, float area, core::Vec3 normal) {
    p.aero.enabled = true;
    p.aero.area = area;
    p.aero.normal_dir = normal;
}

void SetQuickTrainer(core::ProjectData& p) {
    p.trainer.batch_size = 4096;
    p.trainer.mini_batch = 256;
    p.trainer.epochs = 5;
    p.trainer.learning_rate = 1e-3f;
}

void WireBrain(core::ProjectData& p, const Signals& signals) {
    p.has_robot = true;
    core::SetUpRobotNodes(p);
    for (const auto& [source, kind] : signals) core::AddSignal(p, source, kind);
    auto& g = p.blueprint;
    const auto pin_of = [&](int node, core::PinKind kind) {
        for (const auto& pin : g.pins) if (pin.node_id == node && pin.kind == kind) return pin.id;
        return 0;
    };
    int from = core::AllSignalsPin(g);
    const auto add = [&](core::NodeType type, float size = 0) {
        const int id = core::AddNode(g, type, {0, 0});
        if (size > 0) core::FindNode(g, id)->params[core::node_value::kOutputs] = size;
        core::Connect(g, from, pin_of(id, core::PinKind::Input));
        from = pin_of(id, core::PinKind::Output);
    };
    add(core::NodeType::RunningNorm);
    for (int layer = 0; layer < 2; ++layer) {
        add(core::NodeType::Linear, 64);
        add(core::NodeType::Activation);
    }
    add(core::NodeType::Linear, static_cast<float>(core::NetworkEngines(p).size()));
    std::map<int, std::array<float, 2>> sizes;
    for (const auto& node : g.nodes) {
        if (node.type == core::NodeType::EngineOutput) core::Connect(g, from, pin_of(node.id, core::PinKind::Input));
        const auto rows = std::count_if(g.pins.begin(), g.pins.end(), [&](const auto& pin) { return pin.node_id == node.id; });
        sizes[node.id] = {node.type == core::NodeType::RobotInput ? 260.0f : 150.0f, 40 + 19 * static_cast<float>(rows)};
    }
    core::ArrangeNodes(g, sizes);
}

}  // namespace boron::starter_templates
