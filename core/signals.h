#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

// Everything a robot can tell its network. Every kind has one description here, for the blueprint, the simulation and
// the manifest of an exported brain.
//
// To add one: its kind at the end of SignalKind, a line in signals.cpp, who has it in SignalsOf() in graph.cpp, and its
// value in Simulation::Observe(). The compiler and a test tell what is missing.
namespace boron::core {

enum class SignalKind : uint8_t {
    GoalDirection, GoalDistance,                                                                    // of the robot
    Velocity, TurnRate, Acceleration, Gravity, Altitude, Contact, ContactForce,                     // of a part
    Airflow, AttackAngle, Sideslip, Pressure,                                                       // of a wing
    EngineForce, EnginePosition, EngineSpeed,
    Reading,                                                                                        // of a sensor
};

struct SignalSpec {
    SignalKind kind;
    const char* saved;              // in project files and connections, so it never changes
    const char* label;              // the key of its text
    int count;                      // how many values. 0 = that depends on the sensor
    // In the manifest of an exported brain. Null when that depends on the engine or the sensor.
    const char* unit = nullptr;
    const char* meaning = nullptr;
};

const SignalSpec& SpecOf(SignalKind kind);
// In the order of SignalKind.
std::span<const SignalSpec> AllSignalSpecs();
// Nothing for a name that this version does not know.
std::optional<SignalKind> SignalNamed(std::string_view saved);

}  // namespace boron::core
