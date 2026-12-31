#include "studio/terrain/terrain_tool.h"

#include "core/text.h"
#include "core/units.h"
#include "studio/amount.h"
#include "studio/terrain/brush_looks.h"
#include "studio/ui/components.h"

#include <algorithm>

namespace boron::studio {

namespace {

class TerrainTool : public ViewTool {
public:
    void Frame(Editor& ed, const ToolInput& in) override {
        // Selecting anything else ends it, so that the Inspector and the mouse always belong together.
        if (ed.selected != kSelectTerrain) {
            ed.tool = EditTool::Move;
            return;
        }
        auto& p = ed.project;
        core::SetUsualSizes(p, ed.brush);
        const ImGuiIO& io = ImGui::GetIO();
        if (in.ray && !io.WantTextInput) {
            const float step = std::max(p.terrain_cell_size, 0.1f * ed.brush.size);
            if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) ed.brush.size = std::max(2 * p.terrain_cell_size, ed.brush.size - step);
            if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) ed.brush.size = std::min(2000.0f, ed.brush.size + step);
        }
        if (stroke_ && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) stroke_.reset();
        const auto at = Under(in.ray, stroke_ ? stroke_->Before(p) : core::GroundView(p));
        if (at && in.clicked) stroke_.emplace(p, ed.brush, *at);
        if (at && stroke_ && stroke_->Move(p, *at, std::min(io.DeltaTime, 0.05f), io.KeyShift)) ed.Changed();
        if (!at) return;

        const core::GroundView ground(p);
        const BrushLook& look = LookOf(ed.brush.kind);
        const BrushCursor cursor = {ed.brush, ground, *at, core::RadiusOf(ground, ed.brush), stroke_ ? &*stroke_ : nullptr};
        (look.draw ? look.draw : DrawBrushRing)(in.pen, cursor);
        std::string says = look.says ? look.says(cursor) : "";
        if (says.empty()) says = core::Say("terrain.here", {{"height", Amount(ground.HeightAt(*at), core::unit::kMetres)}, {"slope", Amount(ground.SlopeAt(*at), core::unit::kDegrees, 0)}});
        ui::Tooltip(says.c_str());
    }

private:
    static std::optional<core::Vec2> Under(const std::optional<Ray>& ray, const core::GroundView& ground) {
        const float t = ray ? RaycastTerrain(ground, *ray) : -1;
        if (t < 0) return std::nullopt;
        const glm::vec3 at = ray->origin + ray->dir * t;
        return core::Vec2{at.x, at.y};
    }

    std::optional<core::BrushStroke> stroke_;
};

}  // namespace

std::unique_ptr<ViewTool> MakeTerrainTool() { return std::make_unique<TerrainTool>(); }

}  // namespace boron::studio
