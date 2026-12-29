#pragma once

#include "agent/connector/connector.h"

#include <array>
#include <functional>
#include <string>

namespace boron::studio {

// "Connect AI": which of the providers answers in the chat, with which model, and the key that it needs.
class ConnectAiPanel {
public:
    void Open(agent::Connector& ai);
    bool IsOpen() const noexcept { return open_; }
    // `open_page` shows a web page in the browser.
    void Render(agent::Connector& ai, const std::function<void(const char* url)>& open_page);

private:
    void Choose(agent::Connector& ai, const agent::Provider& p);
    void RenderKey(agent::Connector& ai, const std::function<void(const char* url)>& open_page);
    void RenderAccount(agent::Connector& ai);
    void ForgetTyped();

    const agent::Provider* shown_ = nullptr;
    std::array<char, 512> key_{};  // while it is typed
    bool open_ = false;
};

}  // namespace boron::studio
