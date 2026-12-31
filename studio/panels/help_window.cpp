#include "studio/panels/help_window.h"

#include "core/text.h"
#include "studio/ui/components.h"

#include <imgui.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

namespace boron::studio {

using namespace ui;
using core::Word;

namespace {

HelpItem ItemOf(const nlohmann::json& i) {
    return {Word(i.at("title").get<std::string>()), i.at("text").get<std::string>(), i.value("higher", std::string()), i.value("lower", std::string())};
}

}  // namespace

std::vector<HelpSection> ReadHelp(std::string_view file, std::string_view shared) {
    std::map<std::string, HelpItem> known;
    for (const auto& i : nlohmann::json::parse(shared)) known.emplace(i.at("title").get<std::string>(), ItemOf(i));
    std::vector<HelpSection> out;
    for (const auto& s : nlohmann::json::parse(file)) {
        auto& section = out.emplace_back();
        section.title = Word(s.at("section").get<std::string>());
        for (const auto& i : s.at("items")) section.items.push_back(i.is_string() ? known.at(i.get<std::string>()) : ItemOf(i));
    }
    return out;
}

const HelpItem* FindHelp(std::span<const HelpSection> sections, std::string_view title) {
    for (const auto& s : sections) {
        for (const auto& i : s.items) if (i.title == title) return &i;
    }
    return nullptr;
}

namespace {

constexpr float kPad = 14, kHeadingH = 28;

bool Matches(const HelpItem& h, std::string_view query) {
    const auto same = [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); };
    for (const std::string_view text : {std::string_view(h.title), std::string_view(h.text), std::string_view(h.higher), std::string_view(h.lower)}) {
        if (std::search(text.begin(), text.end(), query.begin(), query.end(), same) != text.end()) return true;
    }
    return false;
}

void Heading(float y, std::string_view title) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float x = ImGui::GetWindowPos().x, w = ImGui::GetContentRegionMax().x;
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + kHeadingH), ToImU32(tokens::BgElevated));
    dl->AddLine(ImVec2(x, y + kHeadingH - 1), ImVec2(x + w, y + kHeadingH - 1), ToImU32(tokens::Border));
    const std::string text = ToUppercaseAscii(title);
    const float h = MeasureText(TextVariant::CardTitle, text).y;
    DrawTextShadowed(dl, TextVariant::CardTitle, ImVec2(x + kPad, std::floor(y + (kHeadingH - h) * 0.5f)), tokens::TextSecondary, text, false);
}

void Wrapped(std::string_view text) {
    ImGui::PushTextWrapPos(ImGui::GetContentRegionMax().x - kPad);
    Text(TextVariant::Body, text);
    ImGui::PopTextWrapPos();
}

void Effect(std::string_view name, const std::string& text) {
    if (text.empty()) return;
    ImGui::SetCursorPosX(kPad);
    Text(TextVariant::Body, TextTone::Secondary, name);
    ImGui::SameLine(kPad + MeasureText(TextVariant::Body, Word("help.higher")).x + tokens::SpaceSm);
    Wrapped(text);
}

void Item(const HelpItem& h, const std::string* now, const std::string* standard, bool lit) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionMax().x;
    dl->ChannelsSplit(2);  // the highlight goes behind the text, once the height is known
    dl->ChannelsSetCurrent(1);

    ImGui::SetCursorPos(ImVec2(kPad, ImGui::GetCursorPosY() + tokens::SpaceLg));
    Text(TextVariant::HeadingSm, h.title);
    if (now) {
        const std::string value = *now, before = std::string(Word("help.now")) + " ", rest = standard ? std::string("  ") + Word("help.default") + " " + *standard : "";
        const float right = w - kPad - MeasureText(TextVariant::MonoChip, before + value + rest).x;
        ImGui::SameLine(right);
        Text(TextVariant::MonoChip, TextTone::Secondary, before);
        ImGui::SameLine(0, 0);
        Text(TextVariant::MonoChip, value);
        ImGui::SameLine(0, 0);
        Text(TextVariant::MonoChip, TextTone::Secondary, rest);
    }
    Gap(tokens::SpaceXs);
    ImGui::SetCursorPosX(kPad);
    Wrapped(h.text);
    if (!h.higher.empty() || !h.lower.empty()) Gap(tokens::SpaceSm);
    Effect(Word("help.higher"), h.higher);
    Effect(Word("help.lower"), h.lower);
    Gap(tokens::SpaceLg);

    const ImVec2 b(a.x + w, ImGui::GetCursorScreenPos().y);
    dl->ChannelsSetCurrent(0);
    if (lit) {
        ImVec4 fill = tokens::Accent;
        fill.w = 0.10f;
        dl->AddRectFilled(a, b, ToImU32(fill));
        dl->AddRectFilled(a, ImVec2(a.x + 3, b.y), ToImU32(tokens::Accent));
    }
    dl->AddLine(ImVec2(a.x, b.y - 1), ImVec2(b.x, b.y - 1), ToImU32(tokens::Border));
    dl->ChannelsMerge();
}

}  // namespace

std::string HelpWindow::Marks(const std::function<bool(std::string_view)>& has, bool lit, const std::function<void()>& rows) const {
    return WithRowHelp({has, open_ && lit ? std::string_view(shown_) : ""}, rows);
}

void HelpWindow::Open(std::string_view title) {
    open_ = raise_ = true;
    shown_ = title;
    search_.fill('\0');
    jump_ = 2;  // the heights are only known after the page was drawn once
}

void HelpWindow::Render(const char* title, std::span<const HelpSection> sections, const HelpValues& now, const HelpValues& defaults,
                        const std::function<void(float)>& above, float above_h) {
    if (!open_) return;
    // Beside the Inspector, where the question marks are.
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 size(std::min(460.0f, vp->Size.x - 40), std::min(620.0f, vp->Size.y - 140));
    const ImVec2 pos(std::max(vp->Pos.x + 20, vp->Pos.x + vp->Size.x - tokens::InspectorWidth - size.x - 16), vp->Pos.y + 96);
    FloatingWindow(id_, title, &open_, pos, size, std::exchange(raise_, false), [&] {
        const float width = size.x - kPad * 2;
        ImGui::SetCursorPos(ImVec2(kPad, tokens::SpaceMd));
        if (above) {
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
            ImGui::BeginChild("##above", ImVec2(width, above_h));
            above(width);
            ImGui::EndChild();
            ImGui::PopStyleColor();
            Gap(tokens::SpaceSm);
            ImGui::SetCursorPosX(kPad);
        }
        SearchInput("##search", Word("help.search"), search_.data(), search_.size(), width);
        Gap(tokens::SpaceMd);
        ImGui::BeginChild("##page", ImVec2(0, 0));
        RenderPage(sections, now, defaults);
        ImGui::EndChild();
    });
}

void HelpWindow::RenderPage(std::span<const HelpSection> all, const HelpValues& now, const HelpValues& defaults) {
    const std::string_view query = search_.data();
    const auto find = [](const HelpValues& values, const std::string& title) {
        const auto it = values.find(title);
        return it == values.end() ? nullptr : &it->second;
    };
    struct Shown { float top, bottom; std::string_view title; };
    std::vector<Shown> sections;
    float target = 0, last_top = 0;
    for (const auto& s : all) {
        if (std::none_of(s.items.begin(), s.items.end(), [&](const auto& i) { return Matches(i, query); })) continue;
        const float top = ImGui::GetCursorPosY();
        Gap(kHeadingH);
        for (const auto& i : s.items) {
            if (!Matches(i, query)) continue;
            last_top = ImGui::GetCursorPosY();
            if (i.title == shown_) target = last_top;
            Item(i, find(now, i.title), find(defaults, i.title), i.title == shown_);
        }
        sections.push_back({top, ImGui::GetCursorPosY(), s.title});
    }
    if (sections.empty()) {
        ImGui::SetCursorPos(ImVec2(kPad, tokens::SpaceLg));
        Text(TextVariant::Body, TextTone::Secondary, Word("help.nothing"));
    } else if (query.empty()) {  // so that the last setting can also move to the top
        Gap(std::max(0.0f, ImGui::GetWindowHeight() - kHeadingH - (ImGui::GetCursorPosY() - last_top)));
    }
    // Headings last, over the text. The one of the section in view stays at the top until the next one pushes it out.
    const float scroll = ImGui::GetScrollY(), origin = ImGui::GetWindowPos().y;
    for (const auto& s : sections) {
        if (s.bottom <= scroll) continue;
        Heading(std::floor(origin - scroll + std::min(std::max(s.top, scroll), s.bottom - kHeadingH)), s.title);
    }
    if (jump_ > 0) {
        --jump_;
        ImGui::SetScrollY(std::max(0.0f, target - kHeadingH));
    }
}

}  // namespace boron::studio
