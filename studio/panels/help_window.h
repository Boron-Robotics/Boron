#pragma once

#include <array>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// A window that explains settings, opened by the question marks beside them. What it says is in assets/help/. The
// Settings Help and the help of sensors and engines are both one of these.
namespace boron::studio {

// The explanation of one setting. `higher` and `lower` say what changing it does.
struct HelpItem {
    std::string title;  // the label of the setting
    std::string text, higher, lower;
};
struct HelpSection {
    std::string title;
    std::vector<HelpItem> items;
};
// Reads the sections of a file in assets/help/. An item that is only a name is the one of that name in `shared`.
std::vector<HelpSection> ReadHelp(std::string_view file, std::string_view shared = "[]");
const HelpItem* FindHelp(std::span<const HelpSection> sections, std::string_view title);

// Settings as text, by their label.
using HelpValues = std::map<std::string, std::string, std::less<>>;

class HelpWindow {
public:
    explicit HelpWindow(const char* id) : id_(id) {}

    // Adds question marks to those of `rows` that `has` knows, and returns the one that was clicked. `lit`: whether the
    // window is about these rows, so that the mark of the setting it shows is highlighted.
    std::string Marks(const std::function<bool(std::string_view label)>& has, bool lit, const std::function<void()>& rows) const;
    // Without a title it opens at the top.
    void Open(std::string_view title = {});
    // `above` draws something between the search and the page, `above_h` high. May be null.
    void Render(const char* title, std::span<const HelpSection> sections, const HelpValues& now, const HelpValues& defaults,
                const std::function<void(float width)>& above = {}, float above_h = 0);

    bool IsOpen() const noexcept { return open_; }
    const std::string& Shown() const noexcept { return shown_; }

private:
    void RenderPage(std::span<const HelpSection> sections, const HelpValues& now, const HelpValues& defaults);

    const char* id_;
    bool open_ = false, raise_ = false;
    std::string shown_;  // the highlighted setting
    int jump_ = 0;       // frames left in which the page moves to it
    std::array<char, 64> search_{};
};

}  // namespace boron::studio
