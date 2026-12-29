/*
  PlanterSettings - what the operator can set on the planter control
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

namespace triton
{

// Every value the steering reads that is not measured. The defaults are the
// 2023 firmware's, except where a line says otherwise. Storing them and
// changing them in the cab come with the calibration wizard; until then
// positionCalibrated stays false and the control does not go to Auto.
struct PlanterSettings {
    // The drawbar's position sensor: its reading with the drawbar at
    // -kCalibrationCm (right), 0 (middle) and +kCalibrationCm (left). It may
    // rise or fall towards the left.
    static constexpr int16_t kCalibrationCm = 6;
    static constexpr int16_t kPositionPoints[3] = { -kCalibrationCm, 0, kCalibrationCm };
    int16_t positionReadings[3] = { 201, 428, 687 };
    bool    positionCalibrated = false;

    // The steering law's gains, in hundredths (SteeringLaw.hpp).
    uint8_t kp = 50;
    uint8_t ki = 50;
    uint8_t kd = 1;

    // The bypass valve's PWM, 0-255: how fast the drawbar moves.
    uint8_t pwmManual = 90;
    uint8_t pwmAuto   = 70;

    // Auto starts moving the drawbar when it is this many cm from the
    // setpoint, and then moves it onto the setpoint. 2 is the user manual's
    // margin; the 2023 firmware reacted at 1. At 1 a drawbar that runs on for
    // a centimetre after the valve closes keeps going back and forth.
    uint8_t startErrorCm = 2;

    // Auto never asks for more than this many cm either way. New: the 2023
    // firmware had no limit and could push against the end stop.
    uint8_t maxPositionCm = kCalibrationCm;

    // Added to the cross-track error, in cm; the + key raises it, which moves
    // the planter to the left.
    static constexpr int8_t kMaxOffsetCm = 20;
    int8_t offsetCm = 0;

    // The valve block: the bypass on PWM, or fully on while a valve is open.
    bool pwmBypass = true;
    // Swaps the left and right valve.
    bool invertHydraulics = false;
    // Off: a high input means the planting element is in work.
    bool invertPlantingElement = false;

    // The receiver's rate, as an index into InterfaceGuidance's table
    // (5 = 38400).
    uint8_t gpsBaudIndex = 5;
};

}  // namespace triton
