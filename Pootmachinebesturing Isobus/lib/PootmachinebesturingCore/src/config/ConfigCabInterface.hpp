/*
  ConfigCabInterface - button and switch pins of the cab box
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

// The same pins on the Teensy 4.0 and the Teensy 4.1 board. The joystick
// inputs (11, 12, 13) are not read: the 2023 firmware had them switched off.
#define MODE_PIN_3          8
#define LEFT_BUTTON_3       9       // the - key: drawbar to the right
#define RIGHT_BUTTON_3      10      // the + key: drawbar to the left
