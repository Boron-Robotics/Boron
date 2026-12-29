#pragma once

#include "studio/agent/agent.h"

namespace boron::studio {

// Gives the same made-up answer on each screen, to try the chat until an AI is connected. It changes nothing.
class SampleAgent : public Agent {
public:
    static constexpr float kThinks = 1.2f;  // seconds

    void Ask(const std::string& question, const AgentView& view) override;
    std::optional<AgentAnswer> Poll(float seconds) override;
    void Stop() override { waiting_.reset(); }
    std::string Set(const AgentChanges&, bool) override { return {}; }
    bool IsSample() const override { return true; }

private:
    std::optional<AgentAnswer> waiting_;
    float left_ = 0;
};

}  // namespace boron::studio
