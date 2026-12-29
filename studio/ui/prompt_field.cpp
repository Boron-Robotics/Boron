#include "studio/ui/prompt_field.h"

#include "studio/ui/theme.h"
#include "studio/ui/tokens.h"
#include "studio/ui/typography.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace boron::studio::ui {

namespace {

constexpr float kMostLines = 6;

bool Continues(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }  // a further byte of a UTF-8 character

float Measure(std::string_view text) {
    return ResolveFont(TextVariant::Body)->CalcTextSizeA(FontHeight(TextVariant::Body), FLT_MAX, 0, text.data(), text.data() + text.size()).x;
}

// Room for the text itself. The scrollbar always counts, so that the breaks do not move when it appears.
float TextWidth(float width) { return width - ImGui::GetStyle().FramePadding.x * 2 - ImGui::GetStyle().ScrollbarSize - 2; }

}  // namespace

std::string PlainPrompt(std::string_view text) { return WrapPrompt(text, 0, FLT_MAX, [](std::string_view) { return 0.0f; }).text; }

WrappedPrompt WrapPrompt(std::string_view text, size_t caret, float width, const std::function<float(std::string_view)>& measure) {
    std::string plain;
    size_t at = 0, breaks = 0;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == std::min(caret, text.size())) at = plain.size();
        if (i == text.size()) break;
        if (text[i] == '\r') ++breaks;
        else if (text[i] == '\n' && breaks > 0) --breaks;  // the user may have typed inside the break
        else plain += text[i];
    }

    WrappedPrompt out;
    const auto copy = [&](size_t from, size_t to) {
        if (at >= from && at < to) out.caret = out.text.size() + (at - from);
        out.text.append(plain, from, to - from);
    };
    size_t line = 0;
    while (line < plain.size()) {
        const size_t hard = std::min(plain.find('\n', line), plain.size());
        size_t end = hard;
        if (measure(std::string_view(plain).substr(line, hard - line)) > width) {
            size_t fits = line, space = line;
            for (size_t next = line; next < hard;) {
                size_t after = next + 1;
                while (after < hard && Continues(plain[after])) ++after;
                // A space at the end may stick out, as nobody sees it.
                if (plain[next] != ' ' && measure(std::string_view(plain).substr(line, after - line)) > width) break;
                fits = after;
                if (plain[next] == ' ') space = after;
                next = after;
            }
            end = space > line ? space : std::max(fits, line + 1);  // a very long word is cut
            while (end < hard && Continues(plain[end])) ++end;
        }
        copy(line, end);
        if (end < hard) {
            out.text += "\r\n";
        } else if (hard < plain.size()) {
            copy(hard, hard + 1);
            ++end;
        }
        line = end;
    }
    if (at >= plain.size()) out.caret = out.text.size();
    return out;
}

WrappedPrompt MendPrompt(const WrappedPrompt& before, std::string_view text, size_t caret) {
    WrappedPrompt out{std::string(text), caret};
    if (before.text.size() != text.size() + 1 || caret >= before.text.size()) return out;
    const bool lost_end = caret > 0 && before.text[caret] == '\n' && before.text[caret - 1] == '\r';
    const bool lost_start = before.text[caret] == '\r' && caret + 1 < before.text.size() && before.text[caret + 1] == '\n';
    if ((!lost_end && !lost_start) || before.text.compare(0, caret, text, 0, caret) != 0) return out;
    if (lost_end) out.caret = caret - 1;
    out.text.erase(out.caret, 1);  // the other half
    if (before.caret > caret) {    // Backspace
        size_t from = out.caret;
        while (from > 0 && Continues(out.text[--from])) {}
        out.text.erase(from, out.caret - from);
        out.caret = from;
    } else {
        size_t to = std::min(out.caret + 1, out.text.size());
        while (to < out.text.size() && Continues(out.text[to])) ++to;
        out.text.erase(out.caret, to - out.caret);
    }
    return out;
}

void PromptField::Wrap(float width) {
    if (width == wrapped_for_) return;
    wrapped_for_ = width;
    now_ = WrapPrompt(now_.text, now_.caret, TextWidth(width), Measure);
}

void PromptField::SetText(std::string_view text) {
    now_ = {std::string(text), text.size()};
    wrapped_for_ = 0;
}

float PromptField::Height(float width) {
    if (!typing_) Wrap(width);
    const float lines = 1 + static_cast<float>(std::count(now_.text.begin(), now_.text.end(), '\n'));
    return std::ceil(std::min(lines, kMostLines) * FontHeight(TextVariant::Body) + ImGui::GetStyle().FramePadding.y * 2 + 2);
}

bool PromptField::Render(const char* id, const char* hint, float width) {
    struct Job {
        PromptField& field;
        std::string& buffer;
        float width;
    };
    const auto on_event = [](ImGuiInputTextCallbackData* data) {
        Job& job = *static_cast<Job*>(data->UserData);
        if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
            job.buffer.resize(static_cast<size_t>(data->BufTextLen));
            data->Buf = job.buffer.data();
            return 0;
        }
        WrappedPrompt& now = job.field.now_;
        const std::string_view text(data->Buf, static_cast<size_t>(data->BufTextLen));
        const auto caret = static_cast<size_t>(data->CursorPos);
        const auto put_back = [&] {
            if (now.text != text) {
                data->DeleteChars(0, data->BufTextLen);
                data->InsertChars(0, now.text.data(), now.text.data() + now.text.size());
            }
            data->CursorPos = data->SelectionStart = data->SelectionEnd = static_cast<int>(now.caret);
            return 0;
        };
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) return put_back();  // it would undo everything that was typed
        if (text == now.text && job.width == job.field.wrapped_for_) {
            now.caret = caret;
            return 0;
        }
        const WrappedPrompt mended = MendPrompt(now, text, caret);
        now = WrapPrompt(mended.text, mended.caret, TextWidth(job.width), Measure);
        job.field.wrapped_for_ = job.width;
        return put_back();
    };

    const float height = Height(width);
    if (!typing_) Wrap(width);
    std::string buffer = now_.text;
    Job job{*this, buffer, width};
    if (focus_) ImGui::SetKeyboardFocusHere();
    const ImGuiIO& io = ImGui::GetIO();
    // With the flag Enter ends typing, unless Ctrl is held. Shift does the same here.
    const ImGuiInputTextFlags enter = io.KeyShift ? 0 : ImGuiInputTextFlags_CtrlEnterForNewLine;
    ImGui::PushFont(ResolveFont(TextVariant::Body));
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const bool sent = ImGui::InputTextMultiline(id, buffer.data(), buffer.capacity() + 1, ImVec2(width, height),
        enter | ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackAlways | ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_NoHorizontalScroll,
        on_event, &job);
    typing_ = ImGui::IsItemActive();
    if (typing_) focus_ = false;
    if (now_.text.empty()) {
        const ImVec2 pad = ImGui::GetStyle().FramePadding;
        ImGui::GetWindowDrawList()->PushClipRect(at, ImVec2(at.x + width, at.y + height), true);
        DrawTextShadowed(ImGui::GetWindowDrawList(), TextVariant::Body, ImVec2(at.x + pad.x, at.y + pad.y), tokens::TextSecondary, hint, false);
        ImGui::GetWindowDrawList()->PopClipRect();
    }
    ImGui::PopFont();
    return sent;
}

}  // namespace boron::studio::ui
