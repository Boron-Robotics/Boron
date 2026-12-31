#pragma once

#include "core/scene_data.h"
#include "core/settings/setting_names.h"
#include "core/units.h"

#include <array>
#include <span>

// Every kind of engine has one description, in its own file in core/components/engines/. Everything in `core/` asks it
// instead of checking for a kind by name. How an engine looks and what its Inspector says is in studio/components/engines/.
//
// To add one: its kind at the end of EngineKind, a file here and one there, and a line in each of the two lists
// (engine_kinds.cpp and engine_looks.cpp), and what the help says about it in assets/help/engines/. A test tells what is missing.
namespace boron::core {

struct EngineSpec {
    EngineKind kind;
    const char* saved;     // in project files, so it never changes
    const char* new_name;  // of a new one
    const char* name;      // the key of its text, "Hinge"
    const char* a;         // the same with its article, "a Hinge"
    const char* exported;  // in the manifest of an exported brain, for the programs that read it

    // What it does. One that does not move a part pushes it instead, the way its axis points.
    bool moves = true;     // the part it is on goes along or around its axis, and it has a position and a speed
    bool turns = false;    // around it: its position is an angle and its force a torque

    // What a new one starts with.
    Vec3 axis = {0, 0, 1};
    std::array<float, 2> range = {-30, 30};  // degrees or metres
    float power_min = -100;                  // % of its max force

    // Told to stay somewhere while it has no limits, it can be told this far to both sides, in degrees or metres.
    float farthest = 0;
    // Told to go somewhere, it gives all its force when it is this far from there, in degrees or metres.
    double gives_all_at = 0;

    // How its settings are called, as keys of their texts, and their limits. One that moves nothing has no places.
    const char* max_force = setting::kMaxForce;
    const char* hold;                 // what it does while the network does not control it
    const char* sets = nullptr;       // "the brain sets its ...", when that is a place
    const char* lowest = nullptr;
    const char* highest = nullptr;
    double most_force = 100000;
    double longest_range = 0;         // how far from 0 its limits may be
    double range_slider = 0;          // how far the sliders of its places go, 0 = only a field

    // Units in the program and in the manifest.
    const char* PlaceUnit() const { return turns ? unit::kDegrees : unit::kMetres; }
    const char* ForceUnit() const { return turns ? unit::kNewtonMetres : unit::kNewtons; }
    const char* HoldUnit() const { return moves ? PlaceUnit() : unit::kPercent; }
};

const EngineSpec& SpecOf(EngineKind kind);
// In the order of EngineKind.
std::span<const EngineSpec* const> AllEngineSpecs();

inline bool Moves(const EngineMount& e) { return SpecOf(e.kind).moves; }
inline bool Turns(const EngineMount& e) { return SpecOf(e.kind).turns; }
// Whether what it moves can only go so far.
inline bool HasLimits(const EngineMount& e) { return Moves(e) && e.range_min < e.range_max; }
// A wheel is a hinge without limits.
inline bool IsWheel(const EngineMount& e) { return Turns(e) && !HasLimits(e); }

}  // namespace boron::core
