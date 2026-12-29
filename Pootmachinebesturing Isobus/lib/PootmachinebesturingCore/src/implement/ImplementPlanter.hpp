/*
  ImplementPlanter - steers the planter with its drawbar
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

#include <Arduino.h>

#include "../config/ConfigImplementPlanter.hpp"
#include "../config/PlanterSettings.hpp"
#include "../state/ControlState.hpp"
#include "EndShutoff.hpp"
#include "GuidanceSource.hpp"
#include "SteeringLaw.hpp"

namespace triton
{

// Positions are in cm, positive to the left; so is the setpoint.
class ImplementPlanter {
public:
    // A valve that drives for this long without the drawbar moving is at the
    // end stop. 20 s is what the 2023 firmware ran with (its comment said 3);
    // the right value is found on the machine.
    static constexpr unsigned long kShutoffMs = 20000;
    static constexpr float kShutoffMoveCm = 1.0f;   // what counts as moving

    ImplementPlanter(GuidanceSource* guidance, PlanterSettings* settings);

    // Measures the drawbar and works out the setpoint, on every loop pass.
    void Update(ControlMode mode);

    // Drives the valves. direction: 1 left, -1 right, 0 none; used in Hold
    // and Manual, Auto goes to the setpoint.
    void Adjust(ControlMode mode, int direction);

    // Closes every valve until the next Adjust().
    void Stop();

    // The planting element is down.
    bool InWork() const       { return ElementInput() != settings->invertPlantingElement; }
    // Its sensor's input as it is.
    bool ElementInput() const { return digitalRead(PLANTINGELEMENT_PIN_3) != 0; }

    // The position sensor has read something a connected sensor can give for
    // the last kSensorBackMs. One reading at the very end is enough to say no:
    // a loose wire comes and goes, and must not pass for a position.
    bool PositionSensorOk() const { return sensorOk; }

    // The valve is closed because the drawbar no longer moves: end stop.
    bool AtEndStop() const { return atEndStop; }

    // The position sensor, 0-1023, for the calibration.
    int GetSensorReading() const { return toInt(filteredReading); }

    int GetPosition() const { return toInt(position); }
    int GetSetpoint() const { return toInt(setpoint); }
    int GetXte() const      { return guidance->GetXte(); }

private:
    static constexpr unsigned long kSampleMs = 10;
    static constexpr unsigned long kSensorBackMs = 500;

    // Manual for this long means the row has ended; shorter is a contact that
    // bounces, and the control goes on where it was.
    static constexpr unsigned long kRowEndMs = 2000;

    static int toInt(float value) { return static_cast<int>(value < 0.0f ? value - 0.5f : value + 0.5f); }

    static bool isPosition(int reading) {
        return reading >= PlanterSettings::kLowestReading && reading <= PlanterSettings::kHighestReading;
    }

    void readSensor();
    void measurePosition();
    int8_t autoDirection();

    GuidanceSource*  guidance;
    PlanterSettings* settings;

    SteeringLaw law;
    bool        rowEnded = true;        // the next Auto starts a new row
    bool        inManual = false;
    unsigned long manualSinceMs = 0;
    EndShutoff  endShutoff;
    bool        inverted;               // the valves, when endShutoff last started

    float filteredReading = 0.0f;       // the position sensor, 0-1023
    unsigned long lastSampleMs = 0;
    bool  sensorOk = false;
    unsigned long lastBadReadingMs = 0;
    float position = 0.0f;
    float setpoint = 0.0f;
    int8_t correcting = 0;              // the way Auto is moving the drawbar
    int8_t driving = 0;                 // the way the valves are open
    float shutoffPosition = 0.0f;       // where the end shutoff's timer last restarted
    bool  atEndStop = false;
};

}  // namespace triton
