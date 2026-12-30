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
#include "ImplementPlanter.hpp"

#include "Interpolation.hpp"
#include "PlanterValves.hpp"

namespace triton
{

ImplementPlanter::ImplementPlanter(GuidanceSource* guidance, PlanterSettings* settings)
    : guidance(guidance), settings(settings), inverted(settings->invertHydraulics) {
    // Pulled up, as in 2023: an open input reads as "in work".
    pinMode(PLANTINGELEMENT_PIN_3, INPUT_PULLUP);
    pinMode(POSITION_SENS_PIN_3, INPUT);

    const int reading = analogRead(POSITION_SENS_PIN_3);
    sensorOk = isPosition(reading);
    filteredReading = reading;
    lastSampleMs = millis();
    lastBadReadingMs = lastSampleMs;
    measurePosition();

    shutoffPosition = position;
    endShutoff.Begin(kShutoffMs, millis());
}

void ImplementPlanter::Update(ControlMode mode) {
    if (millis() - lastSampleMs >= kSampleMs) {
        lastSampleMs = millis();
        readSensor();
    }

    const int error = guidance->GetXte() + settings->offsetCm;
    switch (mode) {
        case ControlMode::Auto:
            inManual = false;
            if (rowEnded) {
                // Without the headland's errors.
                law.Restart();
                rowEnded = false;
            }
            break;
        case ControlMode::Hold:
            // The setpoint stands, and so does the history: after a short
            // loss of GPS the drawbar goes on from where it was.
            inManual = false;
            return;
        case ControlMode::Manual:
        case ControlMode::Stop:
            if (!inManual) {
                inManual = true;
                manualSinceMs = millis();
            }
            if (millis() - manualSinceMs >= kRowEndMs) {
                rowEnded = true;
            }
            if (!rowEnded) {
                return;
            }
            // The setpoint on the screen is where Auto would start.
            law.Restart();
            break;
    }
    setpoint = law.Follow(error, guidance->GetSpeedMs(), *settings, millis());
}

void ImplementPlanter::Adjust(ControlMode mode, int direction) {
    int8_t wanted = 0;
    uint8_t pwm = settings->pwmManual;
    switch (mode) {
        case ControlMode::Auto:
            wanted = autoDirection();
            pwm = settings->pwmAuto;
            break;
        case ControlMode::Hold:
        case ControlMode::Manual:
            correcting = 0;
            wanted = direction == 1 || direction == -1 ? static_cast<int8_t>(direction) : 0;
            break;
        case ControlMode::Stop:
            correcting = 0;
            break;
    }

    if (settings->invertHydraulics != inverted) {
        // The other direction is the one at the end stop now.
        inverted = settings->invertHydraulics;
        endShutoff.Begin(kShutoffMs, millis());
    }

    // The end shutoff works in every mode, on the measured position. A closed
    // direction opens again once the drawbar has been driven the other way.
    const float moved = position - shutoffPosition;
    const bool  hasMoved = moved >= kShutoffMoveCm || moved <= -kShutoffMoveCm;
    if (hasMoved) {
        shutoffPosition = position;
    }
    const EndShutoff::Direction side = wanted > 0 ? EndShutoff::kNarrower : EndShutoff::kWider;
    atEndStop = wanted != 0 && endShutoff.Latched(side);

    if (wanted != 0 && !atEndStop) {
        if (wanted != driving) {
            // Each side gets the full time to start moving.
            endShutoff.Stopped(millis());
            shutoffPosition = position;
            driving = wanted;
        }
        PlanterValves::Move(wanted, pwm, *settings);
        endShutoff.Moving(side, hasMoved, millis());
    }
    else {
        driving = 0;
        PlanterValves::Close();
        endShutoff.Stopped(millis());
        shutoffPosition = position;
    }
}

void ImplementPlanter::Stop() {
    correcting = 0;
    driving = 0;
    PlanterValves::Close();
}

void ImplementPlanter::readSensor() {
    const int reading = analogRead(POSITION_SENS_PIN_3);
    if (!isPosition(reading)) {
        // Not a position: the last good one stands.
        sensorOk = false;
        lastBadReadingMs = millis();
        return;
    }
    if (sensorOk) {
        filteredReading += (reading - filteredReading) / 4.0f;
    }
    else {
        filteredReading = reading;
        sensorOk = millis() - lastBadReadingMs >= kSensorBackMs;
    }
    measurePosition();
}

void ImplementPlanter::measurePosition() {
    const int reading = toInt(filteredReading);
    const int i = Interpolation::SegmentAroundMiddle(settings->positionReadings, reading);
    position = Interpolation::Evaluate(settings->positionReadings, PlanterSettings::kPositionPoints, i, reading);
}

// Starts at startErrorCm from the setpoint and stops on it, so noise around
// one value does not switch the valves on and off.
int8_t ImplementPlanter::autoDirection() {
    const float error = setpoint - position;
    if (correcting * error <= 0.0f) {
        correcting = 0;
    }
    if (correcting == 0) {
        const float start = settings->startErrorCm > 0 ? settings->startErrorCm : 1;
        if (error >= start) {
            correcting = 1;
        }
        else if (error <= -start) {
            correcting = -1;
        }
    }
    return correcting;
}

}  // namespace triton
