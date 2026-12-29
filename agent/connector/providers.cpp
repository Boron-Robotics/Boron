#include "agent/connector/providers.h"

#include <algorithm>

namespace boron::agent {

std::span<const Provider> Providers() {
    static const Provider all[] = {
        {.id = "claude", .name = "Claude", .company = "Anthropic", .address = "https://api.anthropic.com", .key_page = "https://platform.claude.com/settings/keys",
         .good_models = {"claude-opus-5-6", "claude-opus-5-5", "claude-sonnet-5-6"}, .format = ClaudeFormat},
        {.id = "chatgpt", .name = "ChatGPT", .company = "OpenAI", .address = "https://api.openai.com", .key_page = "https://platform.openai.com/settings/organization/api-keys",
         .good_models = {"gpt-6.2-sol", "gpt-6.1-terra"}, .format = ChatGptFormat},
        {.id = "gemini", .name = "Gemini", .company = "Google", .address = "https://generativelanguage.googleapis.com", .key_page = "https://aistudio.google.com/apikey",
         .good_models = {"gemini-3.8-flash", "gemini-3.6-flash"}, .format = GeminiFormat},
        {.id = "grok", .name = "Grok", .company = "xAI", .address = "https://api.grok.com", .key_page = "https://console.x.ai/team/default/api-keys",
         .good_models = {"grok-4.7", "grok-4.6"}, .format = GrokFormat},
        {.id = "deepseek", .name = "DeepSeek", .company = "DeepSeek", .address = "https://api.deepseek.com", .key_page = "https://platform.deepseek.com/api_keys",
         .good_models = {"deepseek-flash", "deepseek-v4-pro"}, .format = DeepSeekFormat},
    };
    return all;
}

const Provider* FindProvider(std::string_view id) {
    const auto all = Providers();
    const auto it = std::find_if(all.begin(), all.end(), [&](const Provider& p) { return p.id == id; });
    return it == all.end() ? nullptr : &*it;
}

}  // namespace boron::agent
