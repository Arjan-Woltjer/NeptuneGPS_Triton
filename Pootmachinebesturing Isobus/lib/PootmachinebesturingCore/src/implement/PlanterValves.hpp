/*
  PlanterValves - the valve outputs of the planter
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

namespace triton
{

// The left and right valve (on/off), the bypass valve (PWM: the speed) and the
// LED. Nothing else writes these pins; see ConfigImplementPlanter.hpp for why
// left and right only see digitalWrite() and the bypass only analogWrite().
class PlanterValves {
public:
    // First thing in setup(): every valve closed.
    static void Begin() {
        digitalWrite(OUTPUT_LEFT_3, LOW);
        digitalWrite(OUTPUT_RIGHT_3, LOW);
        pinMode(OUTPUT_LEFT_3, OUTPUT);
        pinMode(OUTPUT_RIGHT_3, OUTPUT);
        pinMode(OUTPUT_LED_3, OUTPUT);
        // 488 Hz, what the Teensy 3 boards the 2023 settings were made on
        // use; a Teensy 4.x starts at 4.5 kHz.
        analogWriteFrequency(OUTPUT_BYPASS_3, 488);
        Close();
    }

    // direction: 1 is left, -1 is right.
    static void Move(int8_t direction, uint8_t pwm, const PlanterSettings& settings) {
        const bool left = (direction > 0) != settings.invertHydraulics;
        // The other valve closes before this one opens.
        digitalWrite(left ? OUTPUT_RIGHT_3 : OUTPUT_LEFT_3, LOW);
        digitalWrite(left ? OUTPUT_LEFT_3 : OUTPUT_RIGHT_3, HIGH);
        analogWrite(OUTPUT_BYPASS_3, settings.pwmBypass ? pwm : 255);
        digitalWrite(OUTPUT_LED_3, HIGH);
    }

    static void Close() {
        digitalWrite(OUTPUT_LEFT_3, LOW);
        digitalWrite(OUTPUT_RIGHT_3, LOW);
        analogWrite(OUTPUT_BYPASS_3, 0);
        digitalWrite(OUTPUT_LED_3, LOW);
    }
};

}  // namespace triton
