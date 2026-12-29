/*
  ConfigImplementPlanter - valve and sensor pins of the planter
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

#include "ConfigPlanter.hpp"

// _3 are the defines for the planter, as in every MeijWorks module.
//
// Left and right are the planter's directions: left is the + key and a rising
// position in cm. The left valve is the one the 2023 firmware called NARROW,
// the right one WIDE, on the same outputs.
//
// OUTPUT_LEFT_3 and OUTPUT_RIGHT_3 have no PWM on a Teensy 4.x: analogWrite()
// does nothing there, so they are only ever switched with digitalWrite().
// OUTPUT_BYPASS_3 is the other way round: once analogWrite() has claimed a
// pin, digitalWrite() no longer reaches it. Only PlanterValves writes them.
// On a Teensy 3.2 all three have PWM; they are driven the same way.

#if defined(TEENSY40)

// Digital input, 12 V on the connector
#define PLANTINGELEMENT_PIN_3 2     // planting element sensor (input 1 connector)

// Digital output
#define OUTPUT_LED_3          33    // bottom pad on the 4.0

// FET outputs (22/23 are CAN TX/RX on this board; 4 is the spare FET)
#define OUTPUT_RIGHT_3        20
#define OUTPUT_LEFT_3         21
#define OUTPUT_BYPASS_3       3     // PWM

#elif defined(TEENSY32)

// The Teensy 3.2 production board, with the pins of the 2023 firmware.

// Digital input, 12 V on the connector
#define PLANTINGELEMENT_PIN_3 2     // planting element sensor (input 1 connector)

// Digital output. A14 is the 3.2's analog output, which digitalWrite() does
// not reach: this LED stays off, as it did with the 2023 firmware.
#define OUTPUT_LED_3          A14

// FET outputs (23 is the spare FET)
#define OUTPUT_RIGHT_3        20
#define OUTPUT_LEFT_3         21
#define OUTPUT_BYPASS_3       22    // PWM

#else

// Digital input, 12 V on the connector
#define PLANTINGELEMENT_PIN_3 2     // planting element sensor (input 1 connector)

// Digital output
#define OUTPUT_LED_3          33

// FET outputs (23 is the spare FET)
#define OUTPUT_RIGHT_3        20
#define OUTPUT_LEFT_3         21
#define OUTPUT_BYPASS_3       22    // PWM

#endif

// Analog input: the drawbar's position sensor (input 1 connector). The pin
// takes 3.3 V at most on every Teensy, so what the board makes of the
// sensor's voltage is measured before a sensor is connected.
#define POSITION_SENS_PIN_3   A0
