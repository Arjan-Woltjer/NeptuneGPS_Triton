/*
  ConfigPlanter - board selection for the planter control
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

#define PLANTER

// Defines for serial ports
#define SERIALDATARATE    115200    // Serial USB

// Board type. As in Ploegbesturing Isobus, every board but the default comes
// from platformio.ini: [env:teensy32] passes -D TEENSY32, the board of the
// first box (owner, 2026-12-30), [env:teensy40] and [env:teensy40_isobus]
// -D TEENSY40. Without a board flag the Teensy 4.1 production board is the
// default.
#if !defined(TEENSY40) && !defined(TEENSY32)
#define TEENSY      // Teensy 4.1 on the production board (besturing 0.1)
#endif

// CAN peripheral per board, as an AgIsoStack FlexCANT4Plugin / ACAN_T4
// channel number: 0 = FLEXCAN1 (pins 22 TX / 23 RX), 2 = FLEXCAN3 (31 / 30).
// The Teensy 3.2 has one, CAN0 on pins 3 TX / 4 RX.
#if defined(TEENSY40)
#define ISOBUS_CAN_CHANNEL  0   // FLEXCAN1: pins 22 TX / 23 RX
#elif defined(TEENSY32)
#define ISOBUS_CAN_CHANNEL  0   // CAN0: pins 3 TX / 4 RX
#else
#define ISOBUS_CAN_CHANNEL  2   // FLEXCAN3: pins 31 TX / 30 RX, bodge-wired on besturing 0.1
#endif
