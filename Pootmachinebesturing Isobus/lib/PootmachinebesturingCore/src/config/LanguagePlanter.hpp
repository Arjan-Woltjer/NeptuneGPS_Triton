/*
  LanguagePlanter - the planter control's own LCD texts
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

#define NEDERLANDS

#include "TritonText.hpp"

// Every line is exactly 20 characters, the LCD's width.
#if defined NEDERLANDS
#define L_DEVICE        " Pootm.best. v 2.00 "
#define L_OFFSET        "Offset:             "
// The calibration; the texts every project uses are in TritonText.hpp.
#define L_CAL_POS       "Dissel calibratie   "
// The points, PlanterSettings::kCalibrationCm to each side; the last two
// columns are for the arrow, P! and E!.
#define L_CAL_POS_RIGHT  "Dissel rechts 6 cm  "
#define L_CAL_POS_MIDDLE "Dissel midden 0 cm  "
#define L_CAL_POS_LEFT   "Dissel links  6 cm  "
#define L_CAL_POS_BAD   "Meting onbruikbaar  "
#define L_CAL_MARGIN    "Wijzig foutmarge    "
#define L_CAL_MARGIN_AD "Foutmarge:        cm"
#define L_CAL_MAXPOS    "Wijzig max. uitslag "
#define L_CAL_MAXPOS_AD "Uitslag:          cm"
#define L_CAL_OFFSET    "Wijzig offset       "
#define L_CAL_OFFSET_AD "Offset:           cm"
#define L_CAL_BYPASS    "Snelheid met PWM    "
#define L_CAL_SWAP      "Kleppen omwisselen  "
#define L_CAL_ELEMENT   "Pootelement omkeren "
#define L_CAL_BAUD      "Wijzig GPS baudrate "
#define L_CAL_BAUD_AD   "Baudrate:           "
#define L_CAL_COMPLETE  "Calibratie afronden "
#define L_CAL_ON_USB    "Calibratie via USB  "
#define L_CAL_ON_USB_2  "Opslaan/annul. op pc"
// What the sensor of the planting element says right now.
#define L_CAL_IN_WORK   "Nu: in het werk     "
#define L_CAL_LIFTED    "Nu: geheven         "
#elif defined ENGLISH
#define L_DEVICE        "Planter control 2.00"
#define L_OFFSET        "Offset:             "
#define L_CAL_POS       "Drawbar calibration "
#define L_CAL_POS_RIGHT  "Drawbar right 6 cm  "
#define L_CAL_POS_MIDDLE "Drawbar mid.  0 cm  "
#define L_CAL_POS_LEFT   "Drawbar left  6 cm  "
#define L_CAL_POS_BAD   "Readings not usable "
#define L_CAL_MARGIN    "Adjust margin       "
#define L_CAL_MARGIN_AD "Margin:           cm"
#define L_CAL_MAXPOS    "Adjust max. position"
#define L_CAL_MAXPOS_AD "Max.:             cm"
#define L_CAL_OFFSET    "Adjust offset       "
#define L_CAL_OFFSET_AD "Offset:           cm"
#define L_CAL_BYPASS    "Speed with PWM      "
#define L_CAL_SWAP      "Swap the valves     "
#define L_CAL_ELEMENT   "Invert plant. sensor"
#define L_CAL_BAUD      "Adjust GPS baud rate"
#define L_CAL_BAUD_AD   "Baud rate:          "
#define L_CAL_COMPLETE  "Finish calibration  "
#define L_CAL_ON_USB    "Calibration on USB  "
#define L_CAL_ON_USB_2  "Save or cancel there"
#define L_CAL_IN_WORK   "Now: in work        "
#define L_CAL_LIFTED    "Now: lifted         "
#endif
