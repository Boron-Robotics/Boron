#include "agent/instructions.h"
#include "core/components/engine_kinds.h"
#include "core/components/sensor_kinds.h"
#include "core/help.h"
#include "core/settings/setting.h"
#include "core/text.h"
#include "tests/agent_helpers.h"

using namespace boron;
using core::Word;
using boron::tests::PlainProject;

namespace {
bool Has(std::string_view text, std::string_view part) { return text.find(part) != std::string_view::npos; }
}  // namespace

TEST_CASE("An AI can read the help about every sensor and engine, and each of their options") {
    PlainProject s;
    const std::string all = s.Read("help.read");
    REQUIRE(core::ComponentPages().size() == core::AllEngineSpecs().size() + core::AllSensorSpecs().size());
    for (const auto& page : core::ComponentPages()) {
        const std::string name = Word(page.name);
        CAPTURE(name);
        CHECK(Has(all, "- **" + name + "** " + page.sections[0].items[0].text));
        const std::string text = s.Read("help.read", {{"about", name}});
        for (const auto& section : page.sections) {
            CHECK(Has(text, "# " + name + ": " + section.title));
            for (const auto& i : section.items) {
                CAPTURE(i.title);
                CHECK(Has(text, "- **" + i.title + "** " + i.text));
                CHECK(Has(text, i.higher));
                CHECK(Has(text, i.lower));
                const std::string one = s.Read("help.read", {{"about", name}, {"option", i.title}});
                CHECK(one.starts_with("- **" + i.title + "** "));
                CHECK(Has(text, one));
            }
        }
        CHECK(text.size() < 12000);  // it is read again with every question of a conversation
    }
    CHECK(s.steps == 0);
}

TEST_CASE("Every setting an AI can change on a sensor, an engine or the project is explained to it") {
    PlainProject s;
    const std::string body = tests::AddPart(s.p);
    std::vector<std::string> ids = {std::string(core::kProjectSettings)};
    for (const auto* e : core::AllEngineSpecs()) ids.push_back(core::AddEngine(s.p, e->kind, body));
    for (const auto* k : core::AllSensorSpecs()) ids.push_back(core::AddSensor(s.p, k->kind, body));
    const auto check = [&](const std::string& id) {
        const auto* page = core::PageOf(s.p, id);
        const std::string about = page ? Word(page->name) : "Project";
        CAPTURE(about);
        CHECK(Has(s.Read("settings.list", {{"item", id}}), "`help.read about=\"" + about + "\"`"));
        for (const auto& setting : core::SettingsOf(s.p, id)) {
            const std::string option = Word(setting.name);
            CAPTURE(option);
            s.Read("help.read", {{"about", about}, {"option", option}});
        }
    };
    for (const auto& id : ids) check(id);
    // Some settings only count in some cases: not controlled by the network, a wheel, following another engine.
    for (auto& e : s.p.engines) {
        e.in_network = false;
        check(e.id);
        e.range_min = e.range_max = 0;
        check(e.id);
    }
    for (size_t i = 1; i < s.p.engines.size(); ++i) s.p.engines[i].follows_id = s.p.engines[0].id;
    for (const auto& e : s.p.engines) check(e.id);
    CHECK(Has(s.Read("help.read", {{"about", "Sonar"}, {"option", "Sees Objects"}}), "Sees Terrain"));
    CHECK_FALSE(Has(s.Read("settings.list", {{"item", "Environment"}}), "help.read"));
}

TEST_CASE("The help is found by what a thing in the scene is, and says what there is instead") {
    PlainProject s;
    const std::string body = tests::AddPart(s.p), eye = core::AddSensor(s.p, core::SensorKind::DepthGrid, body);
    core::RenameEntity(s.p, eye, "Left Eye");
    core::RenameEntity(s.p, body, "Body");
    const std::string grid = s.Read("help.read", {{"about", "depth_grid"}});
    CHECK(s.Read("help.read", {{"about", "left eye"}}) == grid);
    CHECK(Has(grid, "It starts with the top row"));
    CHECK(Has(s.Read("help.read", {{"about", "Left Eye"}, {"option", "measure_straight_ahead"}}), "A trained brain needs it"));
    CHECK(Has(s.Read("help.read", {{"about", "project"}, {"option", "brain rate"}}), "Brain Rate"));
    for (const char* what : {"Body", "Wing", "Environment"}) CHECK(Has(s.Refuse("help.read", {{"about", what}}), "Ray Fan"));
    CHECK(Has(s.Refuse("help.read", {{"about", "Sonar"}, {"option", "Color"}}), "Max Range"));
    CHECK(Has(s.Refuse("help.read", {{"option", "Max Range"}}), "`about`"));
    for (const auto where : {agent::Where::Chat, agent::Where::OtherApp}) CHECK(Has(agent::Instructions(where), "Read the help"));
}
