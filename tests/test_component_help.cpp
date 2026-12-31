#include "core/components/engine_kinds.h"
#include "core/components/sensor_kinds.h"
#include "core/scene_ops.h"
#include "studio/panels/component_help.h"
#include "studio/panels/scene_panels.h"
#include "studio/serializer.h"
#include "studio/ui/components.h"
#include "studio/workspace.h"
#include "tests/robot_helpers.h"
#include "tests/ui_test_harness.h"

#include <set>

using namespace boron;

namespace {

// Two parts and one of every kind of engine and sensor.
core::ProjectData Everything() {
    core::ProjectData p;
    p.project_dir = (std::filesystem::temp_directory_path() / "boron_component_help").string();
    const std::string body = tests::AddPart(p), arm = tests::AddPart(p, body);
    for (const auto* e : core::AllEngineSpecs()) core::AddEngine(p, e->kind, arm);
    for (const auto* s : core::AllSensorSpecs()) core::AddSensor(p, s->kind, body);
    return p;
}

// The labels that the Inspector draws for one thing.
std::set<std::string> LabelsOf(const core::ProjectData& p, const std::string& id) {
    tests::HeadlessUiHarness ui(ImVec2(400, 3000));
    studio::Editor ed(p);
    ed.Select(id);
    std::set<std::string> out;
    const auto draw = [&] {
        studio::ui::WithRowHelp({[&](std::string_view label) { return out.emplace(label), false; }}, [&] { studio::RenderDetailsPanel(ed, nullptr); });
    };
    ui.RunFrame(draw);
    // Opens the foldouts, so that what is inside is drawn too.
    for (ImGuiWindow* w : ImGui::GetCurrentContext()->Windows) w->StateStorage.SetAllInt(1);
    ui.RunFrame(draw);
    return out;
}

}  // namespace

TEST_CASE("Every kind of sensor and engine is explained, with all of its options") {
    CHECK(core::ComponentPages().size() == core::AllEngineSpecs().size() + core::AllSensorSpecs().size());
    core::ProjectData p = Everything();
    const auto check = [&](const std::string& id, const std::function<void()>& more) {
        const auto* page = core::PageOf(p, id);
        REQUIRE(page);
        CAPTURE(page->name);
        REQUIRE(page->sections.size() >= 3);
        CHECK(page->sections[0].items.size() == (page->engine ? 6 : 5));
        std::set<std::string> drawn = LabelsOf(p, id);
        more();
        drawn.merge(LabelsOf(p, id));
        drawn.erase("Name");
        CHECK(drawn.size() > 8);
        for (const auto& label : drawn) {
            CAPTURE(label);
            CHECK(core::FindHelp(page->sections, label));
        }
        std::set<std::string> titles;
        for (const auto& s : page->sections) {
            CHECK(!s.items.empty());
            for (const auto& i : s.items) {
                CAPTURE(i.title);
                CHECK(titles.insert(i.title).second);
                CHECK(!i.text.empty());
                CHECK(i.higher.empty() == i.lower.empty());
                if (&s != &page->sections[0] && s.title != "In the NN Blueprint") CHECK(drawn.contains(i.title));
            }
        }
        // It never says a setting is called something else than in the Inspector.
        for (const auto& [label, value] : studio::NewComponentValues(*page)) CHECK(!value.empty());
    };
    for (size_t i = 0; i < p.engines.size(); ++i) {
        auto& e = p.engines[i];
        check(e.id, [&] {
            // A wheel that follows another engine.
            e.range_min = e.range_max = 0;
            e.follows_id = p.engines[(i + 1) % p.engines.size()].id;
        });
        e.follows_id.clear();
    }
    for (auto& s : p.sensors) check(s.id, [&] {});
}

TEST_CASE("The question marks of a sensor open its page, with its own values") {
    tests::HeadlessUiHarness ui(ImVec2(1440, 880));
    core::ProjectData p = Everything();
    const std::string grid = p.sensors[static_cast<size_t>(core::SensorKind::DepthGrid)].id, thruster = p.engines[0].id;
    p.sensors[static_cast<size_t>(core::SensorKind::DepthGrid)].max_range = 7;
    const auto* page = core::PageOf(p, grid);
    REQUIRE(page);
    CHECK(std::string(page->name) == "kind.depth_grid.name");
    CHECK(studio::ComponentValuesOf(p, grid).at("Max Range") == "7 m");
    CHECK(studio::NewComponentValues(*page).at("Max Range") == "10 m");
    CHECK(studio::NewComponentValues(*page).at("Measure Straight Ahead") == "On");
    CHECK(!core::PageOf(p, p.parts[0].id));

    studio::ComponentHelp help;
    const auto click = [&](const std::string& id, const char* label) {
        float w = 0;
        ImVec2 at;
        float value = 1;
        const auto draw = [&] {
            w = studio::ui::MeasureText(studio::ui::TextVariant::Label, label).x;
            help.Marks(p, id, [&] {
                at = ImGui::GetCursorScreenPos();
                studio::ui::PropertyNumber("n", label, &value, {});
            });
        };
        ui.RunFrame(draw);
        ui.ClickAt(ImVec2(at.x + w + 13, at.y + 6), draw);
    };
    click(p.parts[0].id, "Max Range");  // not about a part
    CHECK(!help.IsOpen());
    click(grid, "Max Range");
    CHECK(help.IsOpen());
    CHECK(help.Shown() == "Max Range");
    CHECK(&help.Page() == page);
    click(thruster, "Kind");
    CHECK(help.Shown().empty());
    CHECK(&help.Page() == core::PageOf(p, thruster));
    for (int f = 0; f < 3; ++f) ui.RunRootFrame([&] { help.Render(p, grid); });
    CHECK(help.IsOpen());
    // Without a selection it stays at the last page.
    help.Open(p, "", true);
    CHECK(&help.Page() == core::PageOf(p, thruster));
    // Sensors and engines are apart: each has its own last page, and what is selected only counts for its own.
    help.Open(p, thruster, false);
    CHECK(&help.Page() == page);
    help.Open(p, p.sensors[0].id, false);
    CHECK(&help.Page() == core::PageOf(p, p.sensors[0].id));
    help.Open(p, p.sensors[0].id, true);
    CHECK(&help.Page() == core::PageOf(p, thruster));
    // Before anything was shown, each starts with one of its own.
    studio::ComponentHelp fresh;
    fresh.Open(p, "", false);
    CHECK(!fresh.Page().engine);
    fresh.Open(p, "", true);
    CHECK(fresh.Page().engine);
}
