#include "core/signals.h"

#include "core/units.h"

#include <iterator>

namespace boron::core {

namespace {

// In the order of SignalKind. Units and directions as Simulation::Observe() gives them.
constexpr SignalSpec kSpecs[] = {
    {SignalKind::GoalDirection, "goal_dir", "signal.goal_direction", 3, "-", "Direction to the nearest goal, length 1, from the robot's first part. x ahead, y left, z up"},
    {SignalKind::GoalDistance, "goal_dist", "signal.goal_distance", 1, "m", "Distance to the middle of the nearest goal"},
    {SignalKind::Velocity, "velocity", "signal.velocity", 3, unit::kMetresPerSecond, "Speed of the part, seen from the part. x ahead, y left, z up"},
    {SignalKind::TurnRate, "gyro", "signal.turn_rate", 3, "rad/s", "Turn rate around the part's own x, y and z, like a gyroscope"},
    {SignalKind::Acceleration, "accel", "signal.acceleration", 3, "m/s^2", "Like an accelerometer: 9.81 upwards while standing still"},
    {SignalKind::Gravity, "gravity_dir", "signal.gravity_direction", 3, "-", "Direction of gravity, length 1, seen from the part"},
    {SignalKind::Altitude, "altitude", "signal.altitude", 2, "m", "Height above the ground, then height above zero"},
    {SignalKind::Contact, "contact", "signal.contact", 1, "0 or 1", "1 while the part touches something"},
    {SignalKind::ContactForce, "contact_force", "signal.contact_force", 1, "weight", "Force of all contacts. 1 = the robot's weight on Earth"},
    {SignalKind::Airflow, "airflow", "signal.airflow", 3, unit::kMetresPerSecond, "Air against the wing, wind included, seen from the part. x ahead, y left, z up"},
    {SignalKind::AttackAngle, "attack_angle", "signal.attack_angle", 1, "rad", "Angle of the air against the wing, up is positive. 0 below 0.1 m/s"},
    {SignalKind::Sideslip, "sideslip", "signal.sideslip", 1, "rad", "Angle of the air from the side. 0 below 0.1 m/s"},
    {SignalKind::Pressure, "dynamic_pressure", "signal.dynamic_pressure", 1, "kPa", "Half the air density times the square of the airflow's speed"},
    {SignalKind::EngineForce, "force", "signal.force", 1, "share", "Force the engine gives now. -1 to 1 is its whole range"},
    {SignalKind::EnginePosition, "position", "field.position", 1},
    {SignalKind::EngineSpeed, "speed", "field.speed", 1},
    {SignalKind::Reading, "reading", "signal.reading", 0},
};

constexpr bool InOrder() {
    for (size_t i = 0; i < std::size(kSpecs); ++i) if (static_cast<size_t>(kSpecs[i].kind) != i) return false;
    return std::size(kSpecs) == static_cast<size_t>(SignalKind::Reading) + 1;
}
static_assert(InOrder());

}  // namespace

const SignalSpec& SpecOf(SignalKind kind) { return kSpecs[static_cast<size_t>(kind)]; }
std::span<const SignalSpec> AllSignalSpecs() { return kSpecs; }

std::optional<SignalKind> SignalNamed(std::string_view saved) {
    for (const auto& s : kSpecs) if (saved == s.saved) return s.kind;
    return std::nullopt;
}

}  // namespace boron::core
