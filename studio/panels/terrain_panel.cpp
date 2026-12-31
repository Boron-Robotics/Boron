#include "studio/panels/terrain_panel.h"

#include "core/text.h"
#include "core/units.h"
#include "studio/terrain/brush_looks.h"
#include "studio/terrain/landscape_looks.h"
#include "studio/ui/components.h"
#include "studio/view/tools.h"

namespace boron::studio {

namespace {

using namespace ui;
using core::Say;
using core::Word;

void BrushCard(Editor& ed) {
    CardBox("##brush", Word("terrain.brush"), [&] {
        auto& b = ed.brush;
        core::SetUsualSizes(ed.project, b);
        std::vector<const char*> names;
        for (const auto* look : AllBrushLooks()) names.push_back(Word(look->name));
        const bool on = ed.tool == EditTool::Terrain;
        if (const int clicked = ButtonGrid("brushes", names, 3, on ? static_cast<int>(b.kind) : -1); clicked >= 0) {
            const auto kind = static_cast<core::BrushKind>(clicked);
            PickTool(ed, on && kind == b.kind ? EditTool::Move : EditTool::Terrain);  // a second click puts it away
            b.kind = kind;
        }
        Gap(tokens::SpaceSm);
        const BrushLook& look = LookOf(b.kind);
        const core::GroundSize map = core::SizeOfGround(ed.project);
        const double cell = static_cast<double>(map.cell);
        PropertyNumber("size", Word("terrain.size"), &b.size, {.min = 2 * cell, .max = 2000, .slider_min = 2 * cell, .slider_max = std::max(40 * cell, 0.25 * static_cast<double>(std::max(map.x, map.y))), .unit = core::unit::kMetres});
        if (look.strength) PropertyNumber("strength", Word("terrain.strength"), &b.strength, {.min = 1, .max = 100, .slider_min = 1, .slider_max = 100, .unit = core::unit::kPercent});
        if (look.edge) PropertyNumber("edge", Word("terrain.edge"), &b.edge, {.min = 0, .max = 100, .slider_min = 0, .slider_max = 100, .unit = core::unit::kPercent});
        if (look.rows) look.rows(b);
        Paragraph(TextVariant::Label, TextTone::Disabled, on ? Word(look.hint) : Word("terrain.pick"));
    });
}

void LandscapeCard(Editor& ed) {
    CardBox("##landscape", Word("landscape.card"), [&] {
        std::vector<const char*> names;
        for (const auto* look : AllLandscapeLooks()) names.push_back(Word(look->name));
        if (const int clicked = ButtonGrid("landscapes", names, 3, -1); clicked >= 0) UseLandscape(ed, static_cast<core::LandscapeKind>(clicked));
        Gap(tokens::SpaceSm);
        Paragraph(TextVariant::Label, TextTone::Disabled, Word("landscape.card_hint"));
    });
}

void MapCard(Editor& ed) {
    CardBox("##map", Word("terrain.map"), [&] {
        const core::GroundSize now = core::SizeOfGround(ed.project);
        auto& draft = ed.map_draft;
        if (draft.of != now) draft = {now, now};  // also after Undo
        auto& next = draft.next;
        PropertyNumber("mx", Word("terrain.length"), &next.x, {.min = 1, .max = 10000, .unit = core::unit::kMetres});
        PropertyNumber("my", Word("terrain.width"), &next.y, {.min = 1, .max = 10000, .unit = core::unit::kMetres});
        PropertyNumber("cell", Word("terrain.detail"), &next.cell, {.min = static_cast<double>(core::kFinestGround), .max = 10, .unit = core::unit::kMetres});
        const core::GroundSize possible = core::PossibleSize(next);
        const int most = std::max(possible.PointsX(), possible.PointsY());
        PropertyValue(Word("terrain.points"), std::to_string(possible.PointsX()) + " x " + std::to_string(possible.PointsY()));
        if (possible.cell > next.cell * 1.001f) {
            Paragraph(TextVariant::Label, TextTone::Warning, Say("terrain.too_many", {{"most", core::kMostGroundPoints}, {"detail", FormatNumber(std::round(static_cast<double>(possible.cell) * 1000) / 1000)}}));
        } else if (most > core::kManyGroundPoints) {
            Paragraph(TextVariant::Label, TextTone::Warning, Word("terrain.many"));
        }
        if (const auto cell = core::CellForRobot(ed.project); cell && *cell < next.cell * 0.99f) {
            Paragraph(TextVariant::Label, TextTone::Disabled, Say("terrain.for_robot", {{"detail", FormatNumber(std::round(static_cast<double>(*cell) * 100) / 100)}}));
        } else {
            Paragraph(TextVariant::Label, TextTone::Disabled, Word("terrain.detail_hint"));
        }
        const bool changed = possible != now;
        if (Button(Word("terrain.apply"), {.variant = changed ? ButtonVariant::Primary : ButtonVariant::Secondary, .size = ButtonSize::Sm, .disabled = !changed})) {
            core::ResizeGround(ed.project, possible);
            ed.Changed();
        }
    });
}

}  // namespace

void RenderTerrainPanel(Editor& ed) {
    BrushCard(ed);
    LandscapeCard(ed);
    MapCard(ed);
}

}  // namespace boron::studio
