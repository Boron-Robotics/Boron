#include "studio/view/tools.h"

#include "studio/terrain/terrain_tool.h"

#include <algorithm>

namespace boron::studio {

namespace {

// Adds something where the user clicks on the ground.
template <std::string (*Add)(core::ProjectData&, const core::Vec3&)>
class AddOnGround : public ViewTool {
public:
    void Frame(Editor& ed, const ToolInput& in) override {
        if (!in.ray || !in.clicked) return;
        const float t = RaycastTerrain(ed.project, *in.ray);
        if (t < 0) return;
        const std::string parent = core::ParentForNew(ed.project, core::EntityKind::Trigger, ed.selected);  // never on an object
        ed.selected = Add(ed.project, FromGlm(in.ray->origin + in.ray->dir * t));
        core::MoveEntity(ed.project, ed.selected, parent);
        ed.Changed();
    }
    static std::unique_ptr<ViewTool> Make() { return std::make_unique<AddOnGround>(); }
};

std::string AddTree(core::ProjectData& p, const core::Vec3& at) { return core::AddObstacle(p, core::ProxyShape::Cylinder, at); }
std::string AddGoal(core::ProjectData& p, const core::Vec3& at) { return core::AddTrigger(p, core::TriggerKind::GoalZone, {at[0], at[1], at[2] + 2}); }

constexpr ToolSpec kMove = {.tool = EditTool::Move, .icon = "M", .name = "tool.move", .key = ImGuiKey_W};
constexpr ToolSpec kRotate = {.tool = EditTool::Rotate, .icon = "R", .name = "tool.rotate", .key = ImGuiKey_E};
constexpr ToolSpec kScale = {.tool = EditTool::Scale, .icon = "S", .name = "field.scale", .key = ImGuiKey_R};
constexpr ToolSpec kTerrain = {.tool = EditTool::Terrain, .icon = "mountain", .name = "tool.terrain", .key = ImGuiKey_B, .mouse = "tool.terrain_mouse",
                               .picked = [](Editor& ed) { ed.Select(kSelectTerrain); }, .make = MakeTerrainTool};
constexpr ToolSpec kPlaceTree = {.tool = EditTool::PlaceTree, .icon = "T", .name = "tool.place_tree", .make = AddOnGround<AddTree>::Make};
constexpr ToolSpec kTrigger = {.tool = EditTool::Trigger, .icon = "V", .name = "card.trigger", .make = AddOnGround<AddGoal>::Make};
constexpr const ToolSpec* kAll[] = {&kMove, &kRotate, &kScale, &kTerrain, &kPlaceTree, &kTrigger};

}  // namespace

const ToolSpec& SpecOf(EditTool tool) { return *kAll[static_cast<size_t>(tool)]; }
std::span<const ToolSpec* const> AllTools() { return kAll; }

void PickTool(Editor& ed, EditTool tool) {
    ed.tool = tool;
    if (const auto picked = SpecOf(tool).picked) picked(ed);
}

}  // namespace boron::studio
