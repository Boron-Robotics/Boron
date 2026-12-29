#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

namespace boron::studio::ui {

// The text of a prompt with line breaks where it is too wide. ImGui's own fields cannot do that, so these breaks are
// written as "\r\n" (a "\r" is not drawn), and the ones that the user made as "\n".
struct WrappedPrompt {
    std::string text;
    size_t caret = 0;

    bool operator==(const WrappedPrompt&) const = default;
};
// Breaks it again after any change. `caret` is where the user types, in `text`.
WrappedPrompt WrapPrompt(std::string_view text, size_t caret, float width, const std::function<float(std::string_view)>& measure);
// Without the breaks that WrapPrompt made.
std::string PlainPrompt(std::string_view text);
// When the user deleted half of such a break, deletes the character that it hides instead.
WrappedPrompt MendPrompt(const WrappedPrompt& before, std::string_view text, size_t caret);

// A text field for questions and instructions of any length. It grows with the text up to a few lines. Enter sends,
// Shift+Enter starts a new line, and Esc leaves the field but keeps what was typed.
class PromptField {
public:
    // Returns whether the user wants to send it.
    bool Render(const char* id, const char* hint, float width);
    float Height(float width);

    std::string Text() const { return PlainPrompt(now_.text); }
    void SetText(std::string_view text);
    // Starts typing in it, from the next frame on.
    void Focus() noexcept { focus_ = true; }
    bool Typing() const noexcept { return typing_; }

private:
    void Wrap(float width);

    WrappedPrompt now_;
    float wrapped_for_ = 0;
    bool focus_ = false, typing_ = false;
};

}  // namespace boron::studio::ui
