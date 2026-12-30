/*
  SteeringLaw - from cross-track error to a drawbar position
  Copyright (C) 2011-2026 J.A. Woltjer.
  All rights reserved.

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU Lesser General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU Lesser General Public License for more details.

  You should have received a copy of the GNU Lesser General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#pragma once

#include <stdint.h>

#include "../config/PlanterSettings.hpp"

namespace triton
{

// The 2023 control law (owner's choice, NeptuneGPS_Triton#339): the
// drawbar goes to the position P + I + D, in cm, with
//   P  the cross-track error (offset included) * KP
//   I  its average over the last 5 seconds * KI
//   D  a slow sum of the error against the distance driven * KD: it takes up
//      a constant pull, such as planting along a ditch slope
// KP and KI together are about 100 %: the drawbar then moves the planter by as
// much as the tractor is off the line.
//
// The 2023 code took a step on every fix, for a receiver at 5 Hz. This one
// steps on its own 200 ms clock and uses the latest error, so it behaves the
// same at any receiver rate. Also different: the speed counts in full (it was
// cut to whole m/s, so D did nothing below 1 m/s), the result is limited to
// maxPositionCm and D does not grow while that limit holds it back.
class SteeringLaw {
public:
    static constexpr unsigned long kStepMs = 200;
    static constexpr uint8_t kSamples = 25;      // 25 * 200 ms = 5 s
    static constexpr int   kMaxErrorCm = 50;     // a larger error counts as this
    static constexpr float kMaxDriftCm = 15.0f;  // the limit on D, as in 2023

    // Forget the history: the average starts again with the next error, D at 0.
    void Restart();

    // Call on every loop pass while steering; returns the setpoint in cm.
    // After a pause it goes on with one step, whatever the pause took.
    float Follow(int errorCm, float speedMs, const PlanterSettings& settings, unsigned long nowMs);

private:
    void step(int errorCm, float speedMs, const PlanterSettings& settings);
    float unlimited(int errorCm, const PlanterSettings& settings) const;

    int16_t history[kSamples] = {};
    uint8_t next = 0;             // where the next error goes
    uint8_t count = 0;            // errors in history
    int32_t sum = 0;              // of the errors in history
    float   drift = 0.0f;         // D, in cm
    bool    running = false;      // lastStepMs counts
    unsigned long lastStepMs = 0;
};

}  // namespace triton
