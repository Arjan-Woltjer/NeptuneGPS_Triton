/*
  ControlState - what the planter control is doing, for every screen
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

enum class ControlMode : uint8_t {
    Auto,     // steers on the guidance line
    Hold,     // the switch says automatic, but a condition is missing
    Manual,   // the switch is off, or the planting element is out of work
    Stop,     // the tractor's ISOBUS stop button; left only through Manual
};

// Why Auto is not allowed, in the order it is checked; the letter is what the
// LCD shows in front of the exclamation mark.
enum class HoldReason : uint8_t {
    None,
    Calibration,   // C! the drawbar position was never calibrated
    Sensor,        // P! the position sensor reads its very end: loose or shorted
    Gps,           // G! no fresh position, speed or cross-track error
    Quality,       // Q! not RTK fixed
    Speed,         // S! slower than 0.5 km/h
};

struct ControlState {
    ControlMode mode = ControlMode::Manual;
    HoldReason  hold = HoldReason::None;
};

}  // namespace triton
