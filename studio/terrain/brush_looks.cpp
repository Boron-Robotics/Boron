#include "studio/terrain/brush_looks.h"

#include "core/terrain/stamps.h"
#include "core/text.h"
#include "core/units.h"
#include "studio/amount.h"
#include "studio/ui/components.h"

#include <array>
#include <numbers>

namespace boron::studio {

namespace {

using namespace ui;
using core::Brush;
using core::BrushKind;
using core::Say;
using core::Vec2;
using core::Word;

const glm::vec4 kRim = Rgba(tokens::AccentHover, 0.95f), kInner = Rgba(tokens::AccentHover, 0.35f);

// ---- Flatten ----
void FlattenRows(Brush& b) {
    PropertyToggle("to", Word("terrain.to_height"), &b.to_height);
    if (b.to_height) PropertyNumber("height", Word("field.height"), &b.height, {.min = -1000, .max = 1000, .slider_min = -10, .slider_max = 10, .unit = core::unit::kMetres});
}

// ---- Roughen ----
void RoughenRows(Brush& b) {
    PropertyNumber("bumps", Word("terrain.bump_size"), &b.bump_size, {.min = 0.1, .max = 200, .slider_min = 0.1, .slider_max = 20, .unit = core::unit::kMetres});
}

// ---- Ramp ----
void DrawRamp(const Pen& pen, const BrushCursor& c) {
    DrawBrushRing(pen, c);
    if (!c.stroke) return;
    DrawRing(pen, c.ground, c.stroke->From(), c.radius, kRim);
    DrawOnGround(pen, c.ground, c.stroke->From(), c.at, kRim);
}
std::string RampSays(const BrushCursor& c) {
    if (!c.stroke) return {};
    const float length = core::Distance(c.stroke->From(), c.at);
    if (length < c.ground.cell) return {};
    const float rise = c.ground.HeightAt(c.at) - c.ground.HeightAt(c.stroke->From());
    return Say("terrain.ramp_now", {{"length", Amount(length, core::unit::kMetres)}, {"slope", Amount(std::atan(std::abs(rise) / length) * core::kDegPerRad, core::unit::kDegrees, 0)}});
}

// ---- Stamp ----
void StampRows(Brush& b) {
    const std::array kNames = {Word("terrain.stamp.hill"), Word("terrain.stamp.rock"), Word("terrain.stamp.step"), Word("terrain.stamp.ditch"), Word("terrain.stamp.crater")};
    int kind = static_cast<int>(b.stamp);
    if (PropertySelect("stamp", Word("field.shape"), &kind, kNames, 130)) b.stamp = static_cast<core::StampKind>(kind);
    PropertyNumber("tall", Word("field.height"), &b.stamp_height, {.min = 0.01, .max = 500, .slider_min = 0.01, .slider_max = 10, .unit = core::unit::kMetres});
    if (core::SpecOf(b.stamp).square) PropertyNumber("turn", Word("field.turn"), &b.turn, {.min = -180, .max = 180, .slider_min = -180, .slider_max = 180, .unit = core::unit::kDegrees});
}
void DrawStamp(const Pen& pen, const BrushCursor& c) {
    if (!core::SpecOf(c.brush.stamp).square) return DrawRing(pen, c.ground, c.at, c.radius, kRim);
    const float turn = c.brush.turn * core::kDegToRad, x = std::cos(turn) * c.radius, y = std::sin(turn) * c.radius;
    const Vec2 corners[] = {{c.at.x + x - y, c.at.y + y + x}, {c.at.x - x - y, c.at.y - y + x}, {c.at.x - x + y, c.at.y - y - x}, {c.at.x + x + y, c.at.y + y - x}};
    for (size_t i = 0; i < 4; ++i) DrawOnGround(pen, c.ground, corners[i], corners[(i + 1) % 4], kRim);
}

constexpr BrushLook kRaise = {.kind = BrushKind::Raise, .name = "terrain.raise", .hint = "terrain.raise_hint"};
constexpr BrushLook kSmooth = {.kind = BrushKind::Smooth, .name = "terrain.smooth", .hint = "terrain.smooth_hint"};
constexpr BrushLook kFlatten = {.kind = BrushKind::Flatten, .name = "terrain.flatten", .hint = "terrain.flatten_hint", .rows = FlattenRows};
constexpr BrushLook kRoughen = {.kind = BrushKind::Roughen, .name = "terrain.roughen", .hint = "terrain.roughen_hint", .rows = RoughenRows};
constexpr BrushLook kRamp = {.kind = BrushKind::Ramp, .name = "terrain.ramp", .hint = "terrain.ramp_hint", .strength = false, .draw = DrawRamp, .says = RampSays};
constexpr BrushLook kStamp = {.kind = BrushKind::Stamp, .name = "terrain.stamp_name", .hint = "terrain.stamp_hint", .strength = false, .edge = false, .rows = StampRows, .draw = DrawStamp};
constexpr const BrushLook* kAll[] = {&kRaise, &kSmooth, &kFlatten, &kRoughen, &kRamp, &kStamp};

}  // namespace

const BrushLook& LookOf(BrushKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const BrushLook* const> AllBrushLooks() { return kAll; }

void DrawOnGround(const Pen& pen, const core::GroundView& ground, const Vec2& a, const Vec2& b, const glm::vec4& color) {
    const int pieces = std::clamp(static_cast<int>(std::ceil(core::Distance(a, b) / ground.cell)), 1, 128);
    const auto on = [&](int i) {
        const float t = static_cast<float>(i) / static_cast<float>(pieces), x = std::lerp(a.x, b.x, t), y = std::lerp(a.y, b.y, t);
        return glm::vec3(x, y, ground.HeightAt(x, y));
    };
    for (int i = 0; i < pieces; ++i) pen.Line(on(i), on(i + 1), color);
}

void DrawRing(const Pen& pen, const core::GroundView& ground, const Vec2& at, float radius, const glm::vec4& color) {
    constexpr int kPieces = 72;
    const auto on = [&](int i) {
        const float a = 2 * std::numbers::pi_v<float> * static_cast<float>(i) / kPieces, x = at.x + radius * std::cos(a), y = at.y + radius * std::sin(a);
        return glm::vec3(x, y, ground.HeightAt(x, y));
    };
    for (int i = 0; i < kPieces; ++i) pen.Line(on(i), on(i + 1), color);
}

void DrawBrushRing(const Pen& pen, const BrushCursor& c) {
    DrawRing(pen, c.ground, c.at, c.radius, kRim);
    const float inner = c.radius * (1 - 0.01f * c.brush.edge);
    if (inner > 0.05f * c.radius && inner < 0.98f * c.radius) DrawRing(pen, c.ground, c.at, inner, kInner);
}

}  // namespace boron::studio
