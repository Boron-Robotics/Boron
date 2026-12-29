#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace boron::studio::ui {

// The simple formatting that every AI writes: **bold**, `code`, # headings, lists and blocks of code between ```.
// Everything else, such as links and tables, stays as it was written.
struct RichSpan {
    enum class Style : uint8_t { Plain, Bold, Code };
    std::string text;
    Style style = Style::Plain;

    bool operator==(const RichSpan&) const = default;
};
struct RichBlock {
    enum class Kind : uint8_t { Paragraph, Heading, Item, Code };
    Kind kind = Kind::Paragraph;
    std::vector<RichSpan> spans;  // Code: one, with all its lines
    int depth = 0;                // Item: how far it is inside other lists
    std::string marker;           // Item: "2." of a numbered list, empty for a dot

    bool operator==(const RichBlock&) const = default;
};
std::vector<RichBlock> ParseRichText(std::string_view text);

// Draws it over the full width, as one item.
void RichText(std::string_view text);

}  // namespace boron::studio::ui
