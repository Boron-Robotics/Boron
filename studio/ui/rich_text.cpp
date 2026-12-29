#include "studio/ui/rich_text.h"

#include "studio/ui/theme.h"
#include "studio/ui/typography.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

namespace boron::studio::ui {

namespace {

using Style = RichSpan::Style;
using Kind = RichBlock::Kind;

std::string_view Trim(std::string_view s) {
    const size_t from = s.find_first_not_of(" \t\r");
    return from == std::string_view::npos ? std::string_view{} : s.substr(from, s.find_last_not_of(" \t\r") - from + 1);
}

// `code` first, as nothing inside it is formatted. A mark without its partner is just text.
std::vector<RichSpan> Spans(std::string_view text) {
    std::vector<RichSpan> out;
    const auto add = [&](std::string_view s, Style style) {
        if (s.empty()) return;
        if (!out.empty() && out.back().style == style) out.back().text += s;
        else out.push_back({std::string(s), style});
    };
    for (size_t at = 0; at < text.size();) {
        const std::string_view rest = text.substr(at);
        const std::string_view mark = rest.starts_with("`") ? "`" : rest.starts_with("**") ? "**" : "";
        if (!mark.empty()) {
            const size_t end = rest.find(mark, mark.size());
            if (end != std::string_view::npos && end > mark.size()) {
                add(rest.substr(mark.size(), end - mark.size()), mark == "`" ? Style::Code : Style::Bold);
                at += end + mark.size();
                continue;
            }
            add(mark, Style::Plain);
            at += mark.size();
            continue;
        }
        const size_t next = std::min(rest.find("**"), rest.find('`'));
        add(rest.substr(0, next), Style::Plain);
        at = next == std::string_view::npos ? text.size() : at + next;
    }
    return out;
}

// "- ", "* ", "• " or "12. " at the start of a line. Returns its length, 0 = none.
size_t ListMark(std::string_view line, std::string& marker) {
    for (const std::string_view dot : {"- ", "* ", "+ ", "\xE2\x80\xA2 "}) {
        if (line.starts_with(dot)) return marker.clear(), dot.size();
    }
    size_t digits = 0;
    while (digits < line.size() && digits < 3 && std::isdigit(static_cast<unsigned char>(line[digits]))) ++digits;
    if (!digits || digits + 1 >= line.size() || (line[digits] != '.' && line[digits] != ')') || line[digits + 1] != ' ') return 0;
    marker = std::string(line.substr(0, digits)) + ".";
    return digits + 2;
}

float CodePad() { return tokens::SpaceSm; }

// Draws words one after another between two edges, and starts a new line when one does not fit.
class Flow {
public:
    Flow(ImVec2 at, float right) : dl_(ImGui::GetWindowDrawList()), left_(at.x), right_(right), x_(at.x), y_(at.y) {}

    void Add(const RichSpan& span, TextVariant plain) {
        const std::string_view text = span.text;
        for (size_t from = 0; from < text.size();) {
            if (text[from] == '\n') {
                NewLine();
                ++from;
                continue;
            }
            const size_t word = text.find_first_not_of(' ', from);
            const size_t end = std::min(text.find_first_of(" \n", std::min(word, text.size())), text.size());
            Word(text.substr(from, end - from), span.style, plain);
            from = end;
        }
    }
    float Bottom() const { return y_ + line_; }

private:
    void NewLine() {
        x_ = left_;
        y_ += line_;
    }
    void Word(std::string_view word, Style style, TextVariant plain) {
        const TextVariant variant = style == Style::Code ? TextVariant::MonoValue : plain;
        if (x_ > left_ && x_ + Width(word, style, variant) > right_) {
            NewLine();
            word.remove_prefix(std::min(word.find_first_not_of(' '), word.size()));
        }
        // One that is longer than a whole line is cut, never inside a letter.
        while (!word.empty() && x_ + Width(word, style, variant) > right_) {
            size_t fits = 0;
            for (size_t next = 1; next <= word.size(); ++next) {
                if (next < word.size() && (word[next] & 0xC0) == 0x80) continue;
                if (fits > 0 && x_ + Width(word.substr(0, next), style, variant) > right_) break;
                fits = next;
            }
            Draw(word.substr(0, fits), style, variant);
            word.remove_prefix(fits);
            if (!word.empty()) NewLine();
            else return;
        }
        Draw(word, style, variant);
    }
    static float Width(std::string_view word, Style style, TextVariant variant) {
        return MeasureText(variant, word).x + (style == Style::Bold ? kBold : 0);
    }
    void Draw(std::string_view word, Style style, TextVariant variant) {
        const float width = Width(word, style, variant);
        const ImVec2 at(x_, std::floor(y_ + (line_ - FontHeight(variant)) * 0.5f));
        if (style == Style::Code) {
            // The space before it has no background.
            const float space = MeasureText(variant, word.substr(0, std::min(word.find_first_not_of(' '), word.size()))).x;
            if (space < width) dl_->AddRectFilled(ImVec2(x_ + space - 2, y_ + 1), ImVec2(x_ + width + 2, y_ + line_ - 1), ToImU32(tokens::BgHover), tokens::RadiusXs);
        }
        const ImVec4 color = style == Style::Code ? tokens::AccentHover : tokens::TextPrimary;
        DrawTextShadowed(dl_, variant, at, color, word, false);
        // Not every system has a bolder font, so the same one is drawn twice. ImGui puts text on whole points, so it is
        // shifted once it is drawn.
        if (style == Style::Bold) {
            const int first = dl_->VtxBuffer.Size;
            DrawTextShadowed(dl_, variant, at, color, word, false);
            for (int i = first; i < dl_->VtxBuffer.Size; ++i) dl_->VtxBuffer[i].pos.x += kBold;
        }
        x_ += width;
    }

    static constexpr float kBold = 0.5f;
    ImDrawList* dl_;
    float left_, right_, x_, y_;
    float line_ = std::ceil(FontHeight(TextVariant::Body) * 1.35f);
};

}  // namespace

std::vector<RichBlock> ParseRichText(std::string_view text) {
    std::vector<RichBlock> out;
    std::string paragraph, code;
    bool in_code = false, code_line = false;
    const auto finish = [&] {
        if (!paragraph.empty()) out.push_back({Kind::Paragraph, Spans(paragraph), 0, {}});
        paragraph.clear();
    };
    const auto finish_code = [&] {
        out.push_back({Kind::Code, {{code, Style::Code}}, 0, {}});
        code.clear();
        in_code = code_line = false;
    };
    for (size_t from = 0; from <= text.size();) {
        const size_t end = std::min(text.find('\n', from), text.size());
        std::string_view line = text.substr(from, end - from);
        from = end + 1;
        if (line.ends_with('\r')) line.remove_suffix(1);
        const std::string_view bare = Trim(line);
        if (bare.starts_with("```")) {
            finish();
            if (in_code) finish_code();
            else in_code = true;
            continue;
        }
        if (in_code) {
            if (std::exchange(code_line, true)) code += '\n';
            code += line;
            continue;
        }
        if (bare.empty()) {
            finish();
            continue;
        }
        const size_t hashes = std::min(bare.find_first_not_of('#'), bare.size());
        std::string marker;
        if (hashes > 0 && hashes <= 6 && hashes < bare.size() && bare[hashes] == ' ') {
            finish();
            out.push_back({Kind::Heading, Spans(Trim(bare.substr(hashes))), 0, {}});
        } else if (const size_t mark = ListMark(bare, marker)) {
            finish();
            const size_t indent = line.find_first_not_of(" \t");
            out.push_back({Kind::Item, Spans(Trim(bare.substr(mark))), std::min(static_cast<int>(indent + 1) / 2, 4), marker});
        } else {
            if (!paragraph.empty()) paragraph += '\n';
            paragraph += bare;
        }
    }
    finish();
    if (in_code && code_line) finish_code();  // an answer that was cut off
    return out;
}

void RichText(std::string_view text) {
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x), right = start.x + width;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float y = start.y;
    Kind last = Kind::Paragraph;
    for (const RichBlock& block : ParseRichText(text)) {
        // Items of one list stay close together.
        if (y > start.y) y += block.kind == Kind::Item && last == Kind::Item ? tokens::SpaceXs : tokens::SpaceMd;
        last = block.kind;
        if (block.kind == Kind::Code) {
            dl->ChannelsSplit(2);  // its height is known after its text
            dl->ChannelsSetCurrent(1);
            Flow flow(ImVec2(start.x + CodePad(), y + CodePad()), right - CodePad());
            // Drawn as plain text in a fixed width: a box around every word would be too much.
            flow.Add({block.spans.front().text, Style::Plain}, TextVariant::MonoValue);
            const float bottom = flow.Bottom() + CodePad();
            dl->ChannelsSetCurrent(0);
            dl->AddRectFilled(ImVec2(start.x, y), ImVec2(right, bottom), ToImU32(tokens::BgInset), tokens::RadiusSm);
            dl->AddRect(ImVec2(start.x, y), ImVec2(right, bottom), ToImU32(tokens::Border), tokens::RadiusSm);
            dl->ChannelsMerge();
            y = bottom;
            continue;
        }
        float left = start.x;
        if (block.kind == Kind::Item) {
            left += static_cast<float>(block.depth) * tokens::SpaceLg;
            const float line = std::ceil(FontHeight(TextVariant::Body) * 1.35f), text_y = std::floor(y + (line - FontHeight(TextVariant::Body)) * 0.5f);
            if (block.marker.empty()) dl->AddCircleFilled(ImVec2(left + 5, y + line * 0.5f), 2, ToImU32(tokens::TextSecondary));
            else DrawTextShadowed(dl, TextVariant::Body, ImVec2(left, text_y), tokens::TextSecondary, block.marker, false);
            left += std::max(tokens::SpaceLg, MeasureText(TextVariant::Body, block.marker).x + tokens::SpaceXs);
        }
        Flow flow(ImVec2(left, y), right);
        for (RichSpan span : block.spans) {
            if (block.kind == Kind::Heading && span.style == Style::Plain) span.style = Style::Bold;
            flow.Add(span, TextVariant::Body);
        }
        y = flow.Bottom();
    }
    ImGui::Dummy(ImVec2(width, std::max(1.0f, y - start.y)));
}

}  // namespace boron::studio::ui
