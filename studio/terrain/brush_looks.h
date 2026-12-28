#pragma once

#include "core/terrain/brush.h"
#include "studio/view/pen.h"

#include <span>
#include <string>

// How the studio shows every brush and stamp: its name, its settings and what it draws in the 3D view. What they do is in
// core/terrain. To add one, see core/terrain/brush.h and stamps.h.
namespace boron::studio {

// Where the brush is, for drawing.
struct BrushCursor {
    const core::Brush& brush;
    core::GroundView ground;
    core::Vec2 at;
    float radius;
    const core::BrushStroke* stroke;  // while the button is held
};

struct BrushLook {
    core::BrushKind kind;
    const char* name;  // the key of its text
    const char* hint;  // likewise: what it does, below its settings
    bool strength = true, edge = true;  // whether these settings show
    // Its other settings.
    void (*rows)(core::Brush& brush) = nullptr;
    // Its shape on the ground, instead of a ring.
    void (*draw)(const Pen& pen, const BrushCursor& cursor) = nullptr;
    // What the mouse says, instead of the height and slope of the ground.
    std::string (*says)(const BrushCursor& cursor) = nullptr;
};
const BrushLook& LookOf(core::BrushKind kind);
// In the order of BrushKind.
std::span<const BrushLook* const> AllBrushLooks();

// Lines that lie on the ground.
void DrawOnGround(const Pen& pen, const core::GroundView& ground, const core::Vec2& a, const core::Vec2& b, const glm::vec4& color);
void DrawRing(const Pen& pen, const core::GroundView& ground, const core::Vec2& at, float radius, const glm::vec4& color);
// The rim of the brush, and where it starts to fade out.
void DrawBrushRing(const Pen& pen, const BrushCursor& cursor);

}  // namespace boron::studio
