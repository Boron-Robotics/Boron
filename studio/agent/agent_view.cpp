#include "studio/agent/agent_view.h"

#include "core/text.h"
#include "studio/panels/blueprint_panel.h"
#include "studio/panels/training_look.h"

namespace boron::studio {

using core::Say;
using core::Word;

AgentScreen ScreenOf(const Editor& ed) {
    if (ed.mode == ui::StudioMode::Preview) return AgentScreen::Preview;
    if (ed.mode == ui::StudioMode::Train) return AgentScreen::Train;
    return ed.view == WorkspaceView::Blueprint ? AgentScreen::Blueprint : AgentScreen::Scene;
}

AgentView LookAtScreen(const Editor& ed, const std::optional<core::Training>& training) {
    AgentView out{.screen = ScreenOf(ed), .sees = {}};
    const auto selected = [&]() -> std::string {
        if (ed.selected == kSelectTerrain) return Word("entity.terrain");
        const size_t count = ed.Selection().size();
        if (count > 1) return Say("ai.selected", {{"count", count}});
        const auto ref = core::FindEntity(ed.project, ed.selected);
        return ref ? core::EntityName(ed.project, *ref) : Word("entity.environment");
    };
    switch (out.screen) {
        case AgentScreen::Scene: out.sees = {Word("view.scene"), selected()}; break;
        case AgentScreen::Blueprint:
            out.sees = {Word("view.blueprint")};
            if (const std::string name = GraphSelectionName(ed); !name.empty()) out.sees.push_back(name);
            break;
        case AgentScreen::Preview: out.sees = {Word("menu.preview_mode"), selected()}; break;
        case AgentScreen::Train:
            out.sees = {Word("menu.train_mode")};
            if (training) {
                out.sees.push_back(TrainingLabel(training->status.state));
                if (training->status.episodes > 0) out.sees.push_back(Say("ai.score", {{"score", ScoreText(training->status.recent_score)}}));
            }
            break;
    }
    return out;
}

}  // namespace boron::studio
