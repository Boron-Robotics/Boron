#pragma once

#include "studio/components/sensor_looks.h"

// The looks of all kinds, and what several of them share. Only for the files of the sensors.
namespace boron::studio::sensors {

extern const SensorLook kRayFan, kSonar, kRadar, kAltimeter, kDepthGrid, kTracker;

// How many rays, and over which angle.
bool RayRows(const Editor& ed, core::SensorMount& s);
bool ViewRow(core::SensorMount& s, double slider_max = 360);
void RaysHit(const core::SensorReading& now, size_t hits);
// Joins the ends of the rays, and where the blind zone ends.
void FanGuide(const Pen& pen, const SensorScene& scene);

inline glm::vec4 RimColor() { return Rgba(ui::tokens::NodeInputsPin, 0.45f); }
inline glm::vec4 BlindColor() { return Rgba(ui::tokens::Danger, 0.8f); }

}  // namespace boron::studio::sensors
