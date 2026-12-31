#include "agent/tools/areas.h"
#include "agent/tools/things.h"
#include "core/engine_control.h"
#include "core/graph.h"
#include "core/numbers.h"
#include "core/settings/names.h"
#include "core/settings/setting.h"
#include "core/settings/setting_names.h"
#include "core/text.h"

#include <algorithm>
#include <cmath>

// The network of the NN Blueprint.
namespace boron::agent {

namespace {

using core::GraphNode;
using core::GraphPin;
using core::NodeOp;
using core::NodeType;
using core::PinKind;
using core::Say;
using core::Word;

// ---- What can be added ----

struct NewNode {
    std::string name;
    NodeType type;
    NodeOp op;  // of one that is called after what it does, such as Tanh
};
const std::vector<NewNode>& NewNodes() {
    static const auto all = [] {
        std::vector<NewNode> out;
        for (int i = 0; i <= static_cast<int>(NodeType::EngineOutput); ++i) {
            const auto type = static_cast<NodeType>(i);
            const auto& spec = core::SpecOf(type);
            if (core::IsRobotNode(type) || type == NodeType::CustomCode) continue;
            if (type != NodeType::Activation && type != NodeType::MathOp) out.push_back({spec.name, type, NodeOp::None});
            else for (const auto op : spec.ops) out.push_back({core::NameOf(op), type, op});
        }
        return out;
    }();
    return all;
}
std::vector<std::string> NodeNames() {
    std::vector<std::string> out;
    for (const auto& n : NewNodes()) out.push_back(n.name);
    return out;
}

// ---- Finding nodes and pins ----

std::string Label(const GraphNode& node) { return core::NodeTitle(node) + " #" + std::to_string(node.id); }

struct FoundNode {
    int id = 0;
    std::string why;
};
FoundNode FindNodeCalled(const core::ProjectData& p, std::string text) {
    const auto& g = p.blueprint;
    if (const size_t mark = text.rfind('#'); mark != std::string::npos) text = text.substr(mark + 1);
    if (const auto number = core::ParseNumber(text); number && *number > 0 && *number < 2e9) {
        if (core::FindNode(g, static_cast<int>(*number))) return {static_cast<int>(*number), {}};
    }
    std::vector<int> found;
    std::vector<std::string> labels;
    for (const auto& n : g.nodes) {
        const bool robot = (n.type == NodeType::RobotInput && core::SameName(text, "inputs")) || (n.type == NodeType::EngineOutput && core::SameName(text, "outputs"));
        if (robot || core::SameName(core::NodeTitle(n), text)) found.push_back(n.id), labels.push_back(Label(n));
    }
    if (found.size() == 1) return {found.front(), {}};
    if (found.empty()) return {0, Say("ai_tool.network.no_node", {{"name", text}})};
    return {0, Say("ai_tool.network.several_nodes", {{"count", found.size()}, {"name", text}, {"nodes", Join(labels)}})};
}

// What a person calls a signal: "Body Velocity", or only the name of a sensor.
std::string SignalName(const core::ProjectData& p, const core::Signal& s) {
    return core::PinLabel(p, {.source_id = s.source_id, .feature = core::SpecOf(s.kind).saved});
}
std::vector<std::string> SignalNames(const core::ProjectData& p, const std::vector<core::Signal>& signals) {
    std::vector<std::string> out;
    for (const auto& s : signals) out.push_back(SignalName(p, s));
    return out;
}
std::optional<core::Signal> FindSignalCalled(const core::ProjectData& p, std::string_view name) {
    for (auto& s : core::RobotSignals(p)) if (core::SameName(SignalName(p, s), name)) return std::move(s);
    return std::nullopt;
}

// The pins of a node on one side.
std::vector<const GraphPin*> PinsOf(const core::BlueprintGraph& g, int node, PinKind kind) {
    std::vector<const GraphPin*> out;
    for (const auto& pin : g.pins) if (pin.node_id == node && pin.kind == kind) out.push_back(&pin);
    return out;
}

// ---- The tools ----

std::string SettingsText(const GraphNode& node) {
    const auto& spec = core::SpecOf(node.type);
    std::string out;
    const auto add = [&](const std::string& name, const std::string& value) { out += (out.empty() ? " (" : ", ") + name + " " + value; };
    if (!spec.ops.empty()) add(Word(spec.op_label), core::NameOf(node.op));
    for (const auto& param : spec.params) {
        const float value = core::ParamOf(node, param.key);
        add(Word(param.label), param.toggle ? Word(value != 0 ? "common.on_title" : "common.off_title") : core::FormatNumber(value));
    }
    return out.empty() ? out : out + ")";
}

ToolResult Read(const Workplace& at, const Inputs&) {
    const auto& p = at.project;
    const auto& g = p.blueprint;
    if (!p.has_robot) return Answer(Word("ai_tool.scene.no_robot"));
    const auto report = core::CheckGraph(p);
    std::string out = "# " + std::string(Word("ai_tool.network.nodes"));
    for (const auto& node : g.nodes) {
        out += "\n- **" + core::NodeTitle(node) + "** #" + std::to_string(node.id) + SettingsText(node);
        const auto outputs = PinsOf(g, node.id, PinKind::Output);
        std::vector<std::string> to;
        for (const auto* pin : outputs) {
            for (const auto& link : g.links) {
                if (link.start_pin_id != pin->id) continue;
                const auto* end = core::FindPin(g, link.end_pin_id);
                std::string line = end ? "#" + std::to_string(end->node_id) : "";
                // Which output it is only matters when there are several.
                if (outputs.size() > 1) line += " (" + (pin->id == core::AllSignalsPin(g) ? std::string(Word("ai_tool.network.all_signals")) : core::PinLabel(p, *pin)) + ")";
                if (const int size = report.SizeOf(pin->id)) line += " " + Say("ai_tool.network.values", {{"count", size}});
                to.push_back(std::move(line));
            }
        }
        if (!to.empty()) out += " " + Say("ai_tool.network.goes_to", {{"nodes", Join(to)}});
    }
    const auto chosen = core::ChosenSignals(p);
    std::vector<core::Signal> rest;
    for (auto& s : core::RobotSignals(p)) if (!core::FindSignalPin(p, s.source_id, s.kind)) rest.push_back(std::move(s));
    std::vector<std::string> controlled, others;
    for (const auto& e : p.engines) (core::InNetwork(p, e) ? controlled : others).push_back(e.name);
    const auto list = [&](const char* title, const std::vector<std::string>& names) { if (!names.empty()) out += "\n- **" + std::string(title) + "** " + Join(names); };
    out += "\n\n# " + std::string(Word("entity.robot"));
    list(Word("ai_tool.network.reads"), SignalNames(p, chosen));
    list(Word("ai_tool.network.could_read"), SignalNames(p, rest));
    list(Word("ai_tool.network.controls"), controlled);
    list(Word("ai_tool.network.does_not_control"), others);
    return Answer(out);
}

ToolResult Check(const Workplace& at, const Inputs&) {
    if (!at.project.has_robot) return Answer(Word("ai_tool.scene.no_robot"));
    const auto report = core::CheckGraph(at.project);
    if (report.issues.empty()) return Answer(Word("ai_tool.network.fine"));
    std::string out = Word("ai_tool.network.not_fine");
    for (const auto& issue : report.issues) {
        const auto* node = core::FindNode(at.project.blueprint, issue.node_id);
        out += "\n- " + (node ? "**" + Label(*node) + "**: " : std::string()) + issue.text;
    }
    return Answer(out);
}

// A free place right of `after`, or below everything.
std::array<float, 2> FreePlace(const core::BlueprintGraph& g, const GraphNode* after) {
    constexpr float kRight = 256, kDown = 160;
    std::array<float, 2> at = {0, 0};
    if (after) {
        at = {after->editor_pos[0] + kRight, after->editor_pos[1]};
    } else if (!g.nodes.empty()) {
        at = g.nodes.front().editor_pos;
        for (const auto& n : g.nodes) at = {std::min(at[0], n.editor_pos[0]), std::max(at[1], n.editor_pos[1])};
        at = {at[0] + kRight, at[1] + kDown};
    }
    for (float& v : at) v = std::floor(v / core::kNodeSnap) * core::kNodeSnap;
    const auto taken = [&] {
        return std::any_of(g.nodes.begin(), g.nodes.end(), [&](const auto& n) { return std::abs(n.editor_pos[0] - at[0]) < kRight - 32 && std::abs(n.editor_pos[1] - at[1]) < kDown - 16; });
    };
    while (taken()) at[1] += core::kNodeSnap * 2;
    return at;
}

ToolResult AddNode(const Workplace& at, const Inputs& in) {
    auto& g = at.project.blueprint;
    if (!at.project.has_robot) return Failed(Word("ai_tool.scene.no_robot"));
    FoundNode after;
    if (in.Has("after")) {
        after = FindNodeCalled(at.project, in.Text("after"));
        if (!after.id) return Failed(after.why);
    }
    const auto& kind = *std::find_if(NewNodes().begin(), NewNodes().end(), [&](const auto& n) { return n.name == in.Text("kind"); });
    const int id = core::AddNode(g, kind.type, FreePlace(g, core::FindNode(g, after.id)));
    if (kind.op != NodeOp::None) core::FindNode(g, id)->op = kind.op;
    std::string change = Say("ai_tool.network.added", {{"node", Label(*core::FindNode(g, id))}});
    if (after.id) {
        const auto from = PinsOf(g, after.id, PinKind::Output);
        std::string why;
        if (from.empty() || !core::CanConnect(g, from.front()->id, PinsOf(g, id, PinKind::Input).front()->id, &why)) {
            return Failed(why.empty() ? Say("ai_tool.network.no_output", {{"node", Label(*core::FindNode(g, after.id))}}) : why);
        }
        core::Connect(g, from.front()->id, PinsOf(g, id, PinKind::Input).front()->id);
        change = Say("ai_tool.network.added_after", {{"node", Label(*core::FindNode(g, id))}, {"after", Label(*core::FindNode(g, after.id))}});
    }
    return Changed(std::move(change));
}

ToolResult RemoveNode(const Workplace& at, const Inputs& in) {
    const auto node = FindNodeCalled(at.project, in.Text("node"));
    if (!node.id) return Failed(node.why);
    const std::string label = Label(*core::FindNode(at.project.blueprint, node.id));
    if (!core::RemoveNode(at.project.blueprint, node.id)) return Failed(Say("ai_tool.network.robots_node", {{"node", label}}));
    return Changed(Say("ai_tool.network.removed", {{"node", label}}));
}

// Which signals the network reads.
ToolResult SetSignal(core::ProjectData& p, const std::string& name, const nlohmann::json& value) {
    const auto signal = FindSignalCalled(p, name);
    if (!signal) return Failed(Say("ai_tool.network.no_signal", {{"name", name}, {"signals", Join(SignalNames(p, core::RobotSignals(p)))}}));
    bool on = core::FindSignalPin(p, signal->source_id, signal->kind) != 0;
    const bool was = on;
    core::Setting s{.name = "ai_tool.network.signal", .value = &on};
    if (std::string why = core::SetValue(s, value); !why.empty()) return Failed(std::move(why));
    const std::string label = SignalName(p, *signal);
    if (on == was) return Answer(on ? Say("ai_tool.network.reads_already", {{"signal", label}}) : Say("ai_tool.network.never_read", {{"signal", label}}));
    if (on) core::AddSignal(p, signal->source_id, signal->kind);
    else core::RemoveSignal(p, signal->source_id, signal->kind);
    return Changed(on ? Say("ai_tool.network.signal_on", {{"signal", label}}) : Say("ai_tool.network.signal_off", {{"signal", label}}));
}

// Which engines it controls. That is a setting of the engine.
ToolResult SetEngine(const Workplace& at, const std::string& name, const nlohmann::json& value) {
    auto& p = at.project;
    const Found item = FindThing(p, name);
    if (!item) return Failed(item.why);
    if (std::string why = LockedNote(at, item.id); !why.empty()) return Failed(std::move(why));
    auto settings = core::SettingsOf(p, item.id);
    core::Setting* s = core::FindSetting(settings, core::setting::kInNetwork);
    if (!s) return Failed(Say("ai_tool.network.not_an_engine", {{"name", NameOf(p, item.id)}}));
    const std::string before = core::ValueText(*s);
    if (std::string why = core::SetValue(*s, value); !why.empty()) return Failed(std::move(why));
    const std::string after = core::ValueText(*s);
    if (after == before) return Answer(Say("ai_tool.settings.same", {{"setting", Word(s->name)}, {"name", NameOf(p, item.id)}, {"value", after}}));
    KeepPair(at, item.id);
    return Changed(Say("ai_tool.settings.changed_of", {{"setting", Word(s->name)}, {"name", NameOf(p, item.id)}, {"from", before}, {"to", after}}));
}

ToolResult SetNode(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    const auto found = FindNodeCalled(p, in.Text("node"));
    if (!found.id) return Failed(found.why);
    GraphNode& node = *core::FindNode(p.blueprint, found.id);
    const std::string wanted = in.Text("name");
    const nlohmann::json& value = in.Value("value");
    if (node.type == NodeType::RobotInput) return SetSignal(p, wanted, value);
    if (node.type == NodeType::EngineOutput) return SetEngine(at, wanted, value);

    const auto& spec = core::SpecOf(node.type);
    const std::string label = Label(node);
    std::vector<std::string> names = {Word("field.name")};
    if (core::SameName(names.front(), wanted)) {
        if (!value.is_string()) return Failed(Say("ai_tool.wrong.text", {{"input", "value"}}));
        node.title = core::TrimName(value.get<std::string>());
        return Changed(Say("ai_tool.scene.renamed", {{"before", label}, {"name", Label(node)}}));
    }
    // Its other values, as settings, so that they are read and checked in the same way.
    float number = 0;
    uint32_t whole = 0;
    bool on = false;
    std::optional<core::Setting> setting;
    const core::NodeParam* param = nullptr;
    if (!spec.ops.empty()) {
        names.emplace_back(Word(spec.op_label));
        const auto now = std::find(spec.ops.begin(), spec.ops.end(), node.op);
        const auto choices = core::OpNames(spec);
        if (core::SameName(names.back(), wanted)) {
            setting = core::Setting{.name = spec.op_label, .value = core::Choice{{choices.begin(), choices.end()}, static_cast<int>(now == spec.ops.end() ? 0 : now - spec.ops.begin()),
                                                                                [&](int i) { node.op = spec.ops[static_cast<size_t>(i)]; }}};
        }
    }
    for (const auto& one : spec.params) {
        names.emplace_back(Word(one.label));
        if (!core::SameName(names.back(), wanted)) continue;
        param = &one;
        number = core::ParamOf(node, one.key);
        whole = static_cast<uint32_t>(std::max(0.0f, number));
        on = number != 0;
        const int inputs = PinsOf(p.blueprint, node.id, PinKind::Input).empty() ? 0 : core::CheckGraph(p).SizeOf(PinsOf(p.blueprint, node.id, PinKind::Input).front()->id);
        setting = core::Setting{.name = one.label, .value = &number, .limits = {.min = one.min, .max = core::MostOf(node, one, inputs)}};
        if (one.toggle) setting->value = &on;
        else if (!one.fraction) setting->value = &whole;
    }
    if (!setting) return Failed(Say("ai_tool.settings.unknown", {{"name", label}, {"setting", wanted}, {"settings", Join(names)}}));
    const std::string before = core::ValueText(*setting);
    if (std::string why = core::SetValue(*setting, value); !why.empty()) return Failed(std::move(why));
    const std::string after = core::ValueText(*setting), name = Word(setting->name);
    if (after == before) return Answer(Say("ai_tool.settings.same", {{"setting", name}, {"name", label}, {"value", after}}));
    if (param) node.params[param->key] = param->toggle ? static_cast<float>(on) : param->fraction ? number : static_cast<float>(whole);
    return Changed(Say("ai_tool.settings.changed_of", {{"setting", name}, {"name", label}, {"from", before}, {"to", after}}));
}

// The output of `node` that a wire starts from. `name` is empty for the usual one: everything it has.
struct FoundPin {
    int id = 0;
    std::string why;
};
FoundPin FindOutput(core::ProjectData& p, int node_id, const std::string& name, bool may_add) {
    auto& g = p.blueprint;
    const auto pins = PinsOf(g, node_id, PinKind::Output);
    const std::string label = Label(*core::FindNode(g, node_id));
    if (pins.empty()) return {0, Say("ai_tool.network.no_output", {{"node", label}})};
    if (core::FindNode(g, node_id)->type == NodeType::RobotInput) {
        if (name.empty() || core::SameName(name, core::pin_name::kAll)) return {core::AllSignalsPin(g), {}};
        const auto signal = FindSignalCalled(p, name);
        if (!signal) return {0, Say("ai_tool.network.no_signal", {{"name", name}, {"signals", Join(SignalNames(p, core::RobotSignals(p)))}})};
        const int pin = core::FindSignalPin(p, signal->source_id, signal->kind);
        if (!pin && !may_add) return {0, Say("ai_tool.network.never_read", {{"signal", name}})};
        return {pin ? pin : core::AddSignal(p, signal->source_id, signal->kind), {}};
    }
    if (name.empty()) return {pins.front()->id, {}};
    std::vector<std::string> names;
    for (const auto* pin : pins) {
        if (core::SameName(pin->name, name)) return {pin->id, {}};
        names.push_back(pin->name);
    }
    return {0, Say("ai_tool.network.which_output", {{"node", label}, {"outputs", Join(names)}})};
}

ToolResult Connect(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    auto& g = p.blueprint;
    const auto from = FindNodeCalled(p, in.Text("from")), to = FindNodeCalled(p, in.Text("to"));
    for (const auto& node : {from, to}) if (!node.id) return Failed(node.why);
    const auto output = FindOutput(p, from.id, in.Text("output"), true);
    if (!output.id) return Failed(output.why);
    const auto inputs = PinsOf(g, to.id, PinKind::Input);
    const std::string from_label = Label(*core::FindNode(g, from.id)), to_label = Label(*core::FindNode(g, to.id));
    if (inputs.empty()) return Failed(Say("ai_tool.network.no_input", {{"node", to_label}}));
    std::string why;
    if (!core::CanConnect(g, output.id, inputs.front()->id, &why)) return Failed(why);
    const size_t before = g.links.size();
    core::Connect(g, output.id, inputs.front()->id);
    return Changed(Say("ai_tool.network.connected", {{"from", from_label}, {"to", to_label}}), g.links.size() <= before ? Word("ai_tool.network.replaced") : "");
}

ToolResult Disconnect(const Workplace& at, const Inputs& in) {
    auto& p = at.project;
    auto& g = p.blueprint;
    const auto from = FindNodeCalled(p, in.Text("from")), to = FindNodeCalled(p, in.Text("to"));
    for (const auto& node : {from, to}) if (!node.id) return Failed(node.why);
    int only = 0;
    if (in.Has("output")) {
        const auto output = FindOutput(p, from.id, in.Text("output"), false);
        if (!output.id) return Failed(output.why);
        only = output.id;
    }
    const size_t gone = std::erase_if(g.links, [&](const auto& link) {
        const auto *a = core::FindPin(g, link.start_pin_id), *b = core::FindPin(g, link.end_pin_id);
        return a && b && a->node_id == from.id && b->node_id == to.id && (!only || a->id == only);
    });
    const std::string from_label = Label(*core::FindNode(g, from.id)), to_label = Label(*core::FindNode(g, to.id));
    if (!gone) return Failed(Say("ai_tool.network.no_wire", {{"from", from_label}, {"to", to_label}}));
    return Changed(Say("ai_tool.network.disconnected", {{"from", from_label}, {"to", to_label}}));
}

// ---- The list ----

constexpr ToolInput kNode{"node", "ai_tool.input.node"}, kOutput{"output", "ai_tool.input.output", InputKind::Text, false};

constexpr ToolInput kAdd[] = {{"kind", "ai_tool.input.kind", InputKind::Text, true, NodeNames}, {"after", "ai_tool.input.after", InputKind::Text, false}};
constexpr ToolInput kOne[] = {kNode};
constexpr ToolInput kSet[] = {kNode, {"name", "ai_tool.input.node_setting"}, {"value", "ai_tool.input.value", InputKind::Value}};
constexpr ToolInput kWire[] = {{"from", "ai_tool.input.node"}, {"to", "ai_tool.input.node"}, kOutput};

constexpr Tool kTools[] = {
    {ToolArea::Network, "read", "ai_tool.about.network_read", {}, false, Read},
    {ToolArea::Network, "add_node", "ai_tool.about.network_add_node", kAdd, true, AddNode},
    {ToolArea::Network, "remove_node", "ai_tool.about.network_remove_node", kOne, true, RemoveNode},
    {ToolArea::Network, "set_node", "ai_tool.about.network_set_node", kSet, true, SetNode},
    {ToolArea::Network, "connect", "ai_tool.about.network_connect", kWire, true, Connect},
    {ToolArea::Network, "disconnect", "ai_tool.about.network_disconnect", kWire, true, Disconnect},
    {ToolArea::Network, "check", "ai_tool.about.network_check", {}, false, Check},
};

}  // namespace

std::span<const Tool> NetworkTools() { return kTools; }

}  // namespace boron::agent
