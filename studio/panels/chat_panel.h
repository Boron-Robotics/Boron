#pragma once

#include "studio/agent/conversation.h"
#include "studio/dock/panel_dock.h"
#include "studio/ui/prompt_field.h"

#include <functional>
#include <memory>

namespace boron::studio {

// The chat with an AI about the open project (`#ai-chat` in boron_product_ui.html).
class ChatPanel {
public:
    // `connect` lets the user choose an AI.
    ChatPanel(std::unique_ptr<Agent> agent, std::function<void()> connect) : talk_(std::move(agent)), connect_(std::move(connect)) {}

    void Update(float seconds) { talk_.Update(seconds); }  // every frame, also while it is closed
    void Render(const AgentView& view);
    void RenderTools(const ui::BarArea& bar);
    // While it is closed: one line that opens it. Returns true when it is clicked.
    bool RenderLine(AgentScreen screen);

    void Focus() noexcept { prompt_.Focus(); }
    bool HasKeyFocus() const noexcept { return key_focus_; }
    Conversation& Talk() noexcept { return talk_; }
    ui::PromptField& Prompt() noexcept { return prompt_; }

private:
    void Send(const std::string& question, const AgentView& view);
    void RenderEmpty(const AgentView& view);
    void RenderMessages();
    void RenderPrompt(const AgentView& view, float width);

    Conversation talk_;
    std::function<void()> connect_;
    ui::PromptField prompt_;
    size_t shown_ = 0;            // changes with everything that is said
    unsigned window_ = 0;         // where it was drawn, to scroll down again in another place
    int scroll_ = 0;              // for so many frames, until the size of what is new is known
    float question_y_ = 0;        // where the last question is
    bool key_focus_ = false;
};

// The same as a panel of the project window, on every screen. `view` is what the user has in front of them.
inline constexpr std::string_view kChatPanel = "ai_chat";
DockPanel AiChatPanel(ChatPanel& chat, std::function<AgentView()> view, std::function<void()> open);

}  // namespace boron::studio
