#include "studio/ui/rich_text.h"
#include "tests/ui_test_harness.h"

#include <doctest/doctest.h>

using namespace boron::studio::ui;
using Style = RichSpan::Style;
using Kind = RichBlock::Kind;

TEST_CASE("Formatted text is read into blocks") {
    const auto got = ParseRichText("# The rocket\nIt tips **over** because `Main_Engine`\nis too strong.\n\n- one\n  - **two**\n12. three\n\n```cpp\nint a;\n\n  b();\n```\nEnd");
    const std::vector<RichBlock> want = {
        {Kind::Heading, {{"The rocket", Style::Plain}}, 0, ""},
        {Kind::Paragraph, {{"It tips ", Style::Plain}, {"over", Style::Bold}, {" because ", Style::Plain}, {"Main_Engine", Style::Code}, {"\nis too strong.", Style::Plain}}, 0, ""},
        {Kind::Item, {{"one", Style::Plain}}, 0, ""},
        {Kind::Item, {{"two", Style::Bold}}, 1, ""},
        {Kind::Item, {{"three", Style::Plain}}, 0, "12."},
        {Kind::Code, {{"int a;\n\n  b();", Style::Code}}, 0, ""},
        {Kind::Paragraph, {{"End", Style::Plain}}, 0, ""},
    };
    CHECK(got == want);
}

TEST_CASE("What is no formatting stays as it was written") {
    const auto plain = [](std::string_view text) {
        const auto got = ParseRichText(text);
        return got.size() == 1 && got[0].kind == Kind::Paragraph && got[0].spans == std::vector<RichSpan>{{std::string(text), Style::Plain}};
    };
    CHECK(plain("2 ** 3 is 8"));
    CHECK(plain("a ` alone"));
    CHECK(plain("**"));
    CHECK(plain("****"));
    CHECK(plain("#tag"));
    CHECK(plain("-5 deg"));
    CHECK(plain("1.5 m"));
    CHECK(plain("[link](https://example.com) | a | b |"));
    CHECK(ParseRichText("").empty());
    CHECK(ParseRichText("\n \n").empty());
    CHECK(ParseRichText("`**not bold**`")[0].spans == std::vector<RichSpan>{{"**not bold**", Style::Code}});
    CHECK(ParseRichText("```\ncut off")[0].kind == Kind::Code);
}

TEST_CASE("Formatted text wraps, and is one item of its full size") {
    boron::tests::HeadlessUiHarness ui(ImVec2(300, 900));
    ui.RunFrame([] {
        const float room = ImGui::GetContentRegionAvail().x;
        RichText("Short");
        const ImVec2 one = ImGui::GetItemRectSize();
        CHECK(one.x == doctest::Approx(room));
        RichText("A much longer text with **bold words** and `code` in it that needs several lines in such a narrow window, because it goes on and on until it is really long");
        CHECK(ImGui::GetItemRectSize().y >= one.y * 3);
        RichText(std::string(400, 'x') + "\xC3\xBC\xC3\xBC");  // a word that is longer than a line
        CHECK(ImGui::GetItemRectSize().y >= one.y * 5);
        RichText("# Title\n- one\n- two\n\n```\ncode\n```");
        CHECK(ImGui::GetItemRectSize().y >= one.y * 4);
        for (const ImDrawVert& v : ImGui::GetWindowDrawList()->VtxBuffer) CHECK(v.pos.x <= 301);  // soft edges
        RichText("");
    });
}

TEST_CASE("Every bold word is equally bold, wherever it stands") {
    boron::tests::HeadlessUiHarness ui(ImVec2(600, 300));
    ui.RunFrame([] {
        auto& drawn = ImGui::GetWindowDrawList()->VtxBuffer;
        // The second drawing of each letter is half a point beside the first.
        for (const char* text : {"**a**", "i **a**", "il **a**", "ill. **a**"}) {
            CAPTURE(text);
            RichText(text);
            REQUIRE(drawn.Size >= 8);
            CHECK(drawn[drawn.Size - 4].pos.x - drawn[drawn.Size - 8].pos.x == doctest::Approx(0.5f));
        }
    });
}
