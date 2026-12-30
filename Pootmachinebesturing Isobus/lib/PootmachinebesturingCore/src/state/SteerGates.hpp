/*
  SteerGates - the conditions the planter control needs before it may steer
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

#include "ControlState.hpp"
#include "GuidanceSource.hpp"

namespace triton
{

// One definition of "may steer", for the control and for the screens that
// show why it holds.

// How old a position, speed, cross-track error or fix quality may be.
constexpr unsigned long kSteerFixMaxAgeMs = 2000;

// The speeds Auto works at. The lower one is the 2023 firmware's 0.5 km/h (the
// plough holds below 0.5 m/s); above the upper one the speed is not real.
constexpr float kSteerMinSpeedMs = 0.5f / 3.6f;
constexpr float kSteerMaxSpeedMs = 20.0f;

// A GuidanceSource timestamp (0 = never) no older than the limit.
inline bool SteerFresh(unsigned long timestamp, unsigned long nowMs) {
    return timestamp != 0 && nowMs - timestamp <= kSteerFixMaxAgeMs;
}

inline HoldReason SteerHoldReason(GuidanceSource& guidance, bool positionCalibrated, bool positionSensorOk,
                                  unsigned long nowMs) {
    if (!positionCalibrated) {
        return HoldReason::Calibration;
    }
    if (!positionSensorOk) {
        return HoldReason::Sensor;
    }
    if (!SteerFresh(guidance.GetGgaTimestamp(), nowMs) || !SteerFresh(guidance.GetVtgTimestamp(), nowMs) ||
        !SteerFresh(guidance.GetXteTimestamp(), nowMs)) {
        return HoldReason::Gps;
    }
    if (!SteerFresh(guidance.GetQualityTimestamp(), nowMs) || !guidance.IsRtkQuality()) {
        return HoldReason::Quality;
    }
    // Written so that a speed that is not a number holds too.
    const float speedMs = guidance.GetSpeedMs();
    if (!(speedMs > kSteerMinSpeedMs && speedMs < kSteerMaxSpeedMs)) {
        return HoldReason::Speed;
    }
    return HoldReason::None;
}

}  // namespace triton
