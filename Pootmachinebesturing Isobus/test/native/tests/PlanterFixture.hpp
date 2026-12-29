/*
  PlanterFixture - a planter on the bench for the native tests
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

#include "cab/CabInterface.hpp"
#include "cab/CalibrationPlanter.hpp"
#include "config/PlanterSettings.hpp"
#include "config/SettingsSession.hpp"
#include "GuidanceSource.hpp"
#include "implement/ImplementPlanter.hpp"
#include "implement/PlanterValves.hpp"

// A calibrated planter with its sensor at 0 cm, the switch off, the planting
// element down and no GPS.
struct PlanterFixture {
    triton::PlanterSettings   settings;
    triton::GuidanceSource    guidance;
    InterfaceI2CLCD           lcd;
    triton::ImplementPlanter* implement;
    triton::CabInterface*     cab;
    triton::SettingsSession   session{ &settings };
    triton::CalibrationPlanter* calibration;

    PlanterFixture() {
        resetArduinoStub();
        EEPROM.eepromReset();
        settings.positionReadings[0] = 200;
        settings.positionReadings[1] = 500;
        settings.positionReadings[2] = 800;
        settings.positionCalibrated = true;
        settings.kd = 0;
        analogReadValue(POSITION_SENS_PIN_3, 500);
        digitalReadValue(PLANTINGELEMENT_PIN_3, true);
        triton::PlanterValves::Begin();
        implement = new triton::ImplementPlanter(&guidance, &settings);
        cab = new triton::CabInterface(&lcd, implement, &guidance, &settings);
        calibration = new triton::CalibrationPlanter(&lcd, implement, cab, &session);
        cab->DrawScreen();
    }
    ~PlanterFixture() {
        delete calibration;
        delete cab;
        delete implement;
    }
    PlanterFixture(const PlanterFixture&) = delete;
    PlanterFixture& operator=(const PlanterFixture&) = delete;

    void DrawbarAt(int cm)    { analogReadValue(POSITION_SENS_PIN_3, 500 + cm * 50); }
    void Switch(bool on)      { digitalReadValue(MODE_PIN_3, on); }
    void InWork(bool down)    { digitalReadValue(PLANTINGELEMENT_PIN_3, down); }
    void Plus(bool pressed)   { digitalReadValue(RIGHT_BUTTON_3, pressed); }
    void Minus(bool pressed)  { digitalReadValue(LEFT_BUTTON_3, pressed); }

    // RTK fixed, 1.5 m/s, this far off the line.
    void Gps(int xteCm) {
        guidance.SetPosition(52.0f, 5.0f);
        guidance.SetSpeedKnots(1.5f / GPS_MS_PER_KNOT);
        guidance.SetXte(xteCm, 4);
    }

    // As main.cpp's loop().
    void Pass() {
        if (!calibration->Update()) {
            cab->Update();
        }
    }

    // Loop passes of 10 ms, with or without a receiver.
    void Run(unsigned long ms) {
        for (unsigned long t = 0; t < ms; t += 10) {
            millisValue(millis() + 10);
            Pass();
        }
    }
    void RunWithGps(unsigned long ms, int xteCm) {
        for (unsigned long t = 0; t < ms; t += 10) {
            millisValue(millis() + 10);
            Gps(xteCm);
            Pass();
        }
    }

    // What comes out of the box.
    bool Left() const   { return pinOutput(OUTPUT_LEFT_3) == 255 && pinOutput(OUTPUT_RIGHT_3) == 0; }
    bool Right() const  { return pinOutput(OUTPUT_RIGHT_3) == 255 && pinOutput(OUTPUT_LEFT_3) == 0; }
    int  Bypass() const { return pinOutput(OUTPUT_BYPASS_3); }
    bool Closed() const {
        return pinOutput(OUTPUT_LEFT_3) == 0 && pinOutput(OUTPUT_RIGHT_3) == 0 && Bypass() == 0;
    }
    triton::ControlMode Mode() const { return cab->GetState().mode; }
    bool ModeIs(triton::ControlMode mode) const { return Mode() == mode; }
    bool HoldIs(triton::HoldReason reason) const {
        return Mode() == triton::ControlMode::Hold && cab->GetState().hold == reason;
    }
};
