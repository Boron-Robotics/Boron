#include "agent/tool.h"
#include "core/brain_export.h"
#include "core/file_names.h"
#include "core/scene_data.h"
#include "core/scene_json.h"
#include "core/scene_ops.h"
#include "core/signals.h"
#include "core/text.h"
#include "core/training_changes.h"
#include "studio/app_config.h"
#include "tests/config_folder.h"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <vector>

using namespace boron;
using namespace boron::core;
using nlohmann::json;

namespace {

template <typename Kind>
void CheckNames(std::initializer_list<const char*> saved) {
    std::set<std::string_view> names;
    REQUIRE(NamesOf(Kind{}).size() == saved.size());
    size_t i = 0;
    for (const char* name : saved) {
        CAPTURE(name);
        const auto& n = NamesOf(Kind{})[i];
        CHECK(static_cast<size_t>(n.kind) == i++);
        CHECK(NameOf(n.kind) == std::string_view(name));
        CHECK(KindNamed<Kind>(name) == n.kind);
        CHECK(names.insert(n.name).second);
    }
    CHECK_FALSE(KindNamed<Kind>("something else").has_value());
}

std::string TextOf(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    REQUIRE(in.good());
    return {std::istreambuf_iterator<char>(in), {}};
}

}  // namespace

TEST_CASE("Names in files never change") {
    CheckNames<Algorithm>({"PPO", "SAC"});
    CheckNames<Optimizer>({"Adam", "AdamW"});
    CheckNames<agent::ToolArea>({"scene", "world", "settings", "network", "training", "help"});
    CheckNames<OnnxFile>({"checked", "unchecked", "wrong", "missing"});
    CheckNames<LandscapeKind>({"Flat", "Meadow", "Desert", "Rocky", "Mountains", "Moon"});
    CheckNames<Finish>({"Normal", "Dark", "Shiny", "Glass", "Soft"});
    CheckNames<RollKind>({"None", "X", "Y", "Z", "Free"});
    CheckNames<TouchRule>({"Automatic", "Allowed", "LosePoints", "Crash"});
    CheckNames<NodeType>({"RobotInput", "RunningNorm", "HistoryStack", "Linear", "LayerNorm", "Dropout", "GRU", "LSTM", "Activation", "MathOp", "Concat", "Split",
                          "CustomCode", "EngineOutput"});
    CheckNames<NodeOp>({"", "xavier_uniform", "kaiming_normal", "Tanh", "SiLU", "ReLU", "GELU", "Sigmoid", "Add", "Multiply"});
    CheckNames<PinKind>({"Input", "Output"});
    CheckNames<ProjectTemplateKind>({"empty_arena", "blank_import_glb", "starter_rc_plane", "ground_rover_maze", "rocket_landing", "walking_duck", "robot_arm"});
}

TEST_CASE("Signals keep the names they are saved with, and say what they are") {
    const std::vector<std::string_view> saved = {"goal_dir", "goal_dist", "velocity", "gyro", "accel", "gravity_dir", "altitude", "contact", "contact_force", "airflow",
                                                 "attack_angle", "sideslip", "dynamic_pressure", "force", "position", "speed", "reading"};
    REQUIRE(AllSignalSpecs().size() == saved.size());
    for (size_t i = 0; i < saved.size(); ++i) {
        const SignalSpec& s = AllSignalSpecs()[i];
        CAPTURE(saved[i]);
        CHECK(s.saved == saved[i]);
        CHECK(SignalNamed(saved[i]) == s.kind);
        CHECK(AllTexts().contains(s.label));
        const bool depends = s.kind == SignalKind::EnginePosition || s.kind == SignalKind::EngineSpeed || s.kind == SignalKind::Reading;
        CHECK((s.unit == nullptr) == depends);
        CHECK((s.meaning == nullptr) == depends);
    }
    CHECK_FALSE(SignalNamed("smell").has_value());
}

TEST_CASE("The learner knows every optimizer") {
    const std::string learner = TextOf(std::filesystem::path(BORON_SOURCE) / "trainer" / "learner.py");
    for (const auto& n : NamesOf(Optimizer{})) CHECK(learner.find('"' + std::string(n.name) + "\": torch.optim." + n.name) != std::string::npos);
}

TEST_CASE("A template of a newer version keeps its name") {
    ProjectData p, q;
    std::string error;
    json saved = ProjectToJson(p);
    CHECK(saved["metadata"]["template_id"] == "empty_arena");
    saved["metadata"]["template_id"] = "submarine";
    REQUIRE(ProjectFromJson(saved, q, error));
    CHECK_FALSE(q.made_from.Is(ProjectTemplateKind::EmptyArena));
    CHECK(ProjectToJson(q)["metadata"]["template_id"] == "submarine");
}

TEST_CASE("A damaged recent project is left out, and the others stay") {
    const auto folder = std::filesystem::temp_directory_path() / "boron_damaged_recent";
    std::filesystem::remove_all(folder);
    const tests::ConfigFolder config_folder(folder);
    studio::AppConfigManager config;
    ProjectData p;
    p.name = "Good";
    p.project_dir = (folder / "good").string();
    p.trainer.algo = Algorithm::Sac;
    p.made_from = ProjectOrigin::FromSaved("submarine");
    config.TouchRecentProject(p);
    json j = json::parse(TextOf(config.ConfigFilePath()));
    json bad = j["recent_projects"][0];
    bad["template_id"] = 5;
    j["recent_projects"].insert(j["recent_projects"].begin(), bad);
    std::ofstream(config.ConfigFilePath()) << j;

    studio::AppConfigManager later;
    REQUIRE(later.Load());
    REQUIRE(later.RecentProjects().size() == 1);
    CHECK(later.RecentProjects()[0].name == "Good");
    CHECK(later.RecentProjects()[0].algorithm == Algorithm::Sac);
    CHECK(later.RecentProjects()[0].made_from == p.made_from);
    std::filesystem::remove_all(folder);
}

TEST_CASE("The scripts in trainer/ and Boron call their files the same") {
    namespace names = core::file_names;
    const auto check = [](const char* script, std::initializer_list<const char*> files) {
        const std::string text = TextOf(std::filesystem::path(BORON_SOURCE) / "trainer" / script);
        for (const char* file : files) CHECK_MESSAGE(text.find("\"" + std::string(file)) != std::string::npos, script, ": ", file);
    };
    check("learner.py", {names::kLearnerInput, names::kNetworkCode, names::kBestBrain, names::kUpdateStart, names::kBestUntilStart, names::kBrainEnd, names::kScores, names::kProgress, names::kUnfinishedEnd});
    check("brain.py", {names::kBrainInput, names::kNetworkCode});
    check("export_brain.py", {names::kExportInput, names::kNetworkCode});
    check("run_brain.py", {names::kManifest, names::kNetworkCode});
}

TEST_CASE("Boron knows every answer of the export script about the ONNX file") {
    const std::string script = TextOf(std::filesystem::path(BORON_SOURCE) / "trainer" / "export_brain.py");
    for (const auto& answer : NamesOf(OnnxFile{})) CHECK_MESSAGE(script.find("\"" + std::string(answer.name) + "\"") != std::string::npos, answer.name);
    CHECK(TextOf(std::filesystem::path(BORON_SOURCE) / "trainer" / "run_brain.py").find("== \"position\"") != std::string::npos);
}

TEST_CASE("The list of changes only names values that a project has") {
    ProjectData p;
    p.containers.emplace_back();
    p.triggers.emplace_back();
    p.obstacles.emplace_back();
    p.parts.emplace_back();
    p.engines.emplace_back();
    p.sensors.emplace_back();
    const json all = ProjectToJson(p).flatten();
    std::set<std::string, std::less<>> names;
    for (const auto& [path, value] : all.items()) {
        for (size_t at = 0; at != std::string::npos;) {
            const size_t next = path.find('/', at + 1);
            names.insert(path.substr(at + 1, next == std::string::npos ? next : next - at - 1));
            at = next;
        }
    }
    for (const auto name : NamedValues()) CHECK_MESSAGE(names.contains(name), std::string(name));
}
