#pragma once

#include "agent/tool_runner.h"
#include "core/scene_ops.h"
#include "tests/robot_helpers.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>

namespace boron::tests {

// A project without a studio.
class PlainProject : public agent::ProjectAccess {
public:
    core::ProjectData p;
    uint64_t version = 1;
    int steps = 0;
    std::set<std::string> locked;
    std::vector<std::string> selected;
    std::optional<core::Training> training;
    std::vector<core::CheckNote> notes;

    const core::ProjectData& Project() const override { return p; }
    uint64_t Version() const override { return version; }
    void Replace(core::ProjectData changed) override { p = std::move(changed), ++version, ++steps; }
    const std::set<std::string>& Locked() const override { return locked; }
    std::vector<std::string> Selected() const override { return selected; }
    int MirrorAxis() const override { return 1; }
    void PutOnSurface(core::ProjectData&, const std::string&) const override {}
    const core::Training* LastTraining() const override { return training ? &*training : nullptr; }
    std::vector<core::CheckNote> CheckTraining() override { return notes; }

    // Runs one tool and keeps what it did.
    agent::ToolResult Run(const std::string& tool, nlohmann::json inputs = nlohmann::json::object()) {
        agent::ToolRunner runner(*this);
        auto result = runner.Run({tool, std::move(inputs)});
        CHECK(runner.Apply() == "");
        return result;
    }
    void Do(const std::string& tool, nlohmann::json inputs = nlohmann::json::object()) {
        const auto result = Run(tool, std::move(inputs));
        CHECK_MESSAGE(result.ok, result.text);
        CHECK_FALSE(result.change.empty());
    }
    std::string Read(const std::string& tool, nlohmann::json inputs = nlohmann::json::object()) {
        const auto result = Run(tool, std::move(inputs));
        CHECK_MESSAGE(result.ok, result.text);
        CHECK(result.change.empty());
        return result.text;
    }
    // Why it does not work. The project has to stay as it was.
    std::string Refuse(const std::string& tool, nlohmann::json inputs = nlohmann::json::object()) {
        const uint64_t before = version;
        const auto result = Run(tool, std::move(inputs));
        CHECK_FALSE(result.ok);
        CHECK(version == before);
        return result.text;
    }
};

}  // namespace boron::tests
