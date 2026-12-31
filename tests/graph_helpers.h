#pragma once

#include "core/graph.h"
#include "core/scene_ops.h"
#include "tests/robot_helpers.h"

#include <doctest/doctest.h>

#include <string_view>

// Small networks for the tests that need one.
namespace boron::tests {

using namespace boron::core;

inline int PinOf(const ProjectData& p, int node, std::string_view name) {
    for (const auto& pin : p.blueprint.pins) if (pin.node_id == node && pin.name == name) return pin.id;
    return 0;
}

inline int Add(ProjectData& p, NodeType type, NodeOp op = NodeOp::None) {
    const int id = AddNode(p.blueprint, type, {0, 0});
    if (op != NodeOp::None) FindNode(p.blueprint, id)->op = op;
    return id;
}

inline void Wire(ProjectData& p, int from_pin, int to_node) { REQUIRE(Connect(p.blueprint, from_pin, PinOf(p, to_node, pin_name::kIn)) != 0); }

inline int Outputs(const ProjectData& p) {
    for (const auto& n : p.blueprint.nodes) if (n.type == NodeType::EngineOutput) return n.id;
    return 0;
}

// One part with a thruster; the network reads its speed (3 values) and altitude (2).
inline ProjectData Robot() {
    ProjectData p;
    p.name = "Test";
    AddPart(p);
    AddEngine(p, EngineKind::Thruster, p.parts[0].id);
    REQUIRE(AddSignal(p, p.parts[0].id, SignalKind::Velocity) != 0);
    REQUIRE(AddSignal(p, p.parts[0].id, SignalKind::Altitude) != 0);
    return p;
}

// Every kind of node, one after the other.
inline ProjectData Everything() {
    ProjectData p = Robot();
    auto& g = p.blueprint;
    int at = AllSignalsPin(g);
    const auto next = [&](NodeType type, NodeOp op = NodeOp::None) {
        const int id = Add(p, type, op);
        Wire(p, at, id);
        at = PinOf(p, id, pin_name::kOut);
        return id;
    };
    next(NodeType::RunningNorm);
    next(NodeType::HistoryStack);
    next(NodeType::Linear, NodeOp::KaimingNormal);
    next(NodeType::LayerNorm);
    for (const auto f : {NodeOp::Tanh, NodeOp::SiLU, NodeOp::ReLU, NodeOp::GELU, NodeOp::Sigmoid}) next(NodeType::Activation, f);
    next(NodeType::Dropout);
    next(NodeType::GRU);
    next(NodeType::LSTM);
    const int split = Add(p, NodeType::Split);
    Wire(p, at, split);
    FindNode(g, split)->params[node_value::kFirstPart] = 32;
    const int sum = Add(p, NodeType::MathOp, NodeOp::Add), product = Add(p, NodeType::MathOp, NodeOp::Multiply), join = Add(p, NodeType::Concat);
    for (const int n : {sum, product}) for (const char* half : {pin_name::kFirst, pin_name::kRest}) Wire(p, PinOf(p, split, half), n);
    for (const int n : {sum, product}) Wire(p, PinOf(p, n, pin_name::kOut), join);
    const int last = Add(p, NodeType::Linear);
    FindNode(g, last)->params[node_value::kOutputs] = 1;
    FindNode(g, last)->params[node_value::kBias] = 0;
    Wire(p, PinOf(p, join, pin_name::kOut), last);
    Wire(p, PinOf(p, last, pin_name::kOut), Outputs(p));
    return p;
}

}  // namespace boron::tests
