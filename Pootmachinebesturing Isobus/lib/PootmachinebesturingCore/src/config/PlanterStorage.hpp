/*
  PlanterStorage - the planter's settings in EEPROM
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

#include "PlanterSettings.hpp"

namespace triton
{

// Block 4 (60-89) of the EEPROM memory map, and the receiver's two shared
// bytes. The map is in NeptuneGPS Documentation, Design documents/Triton/
// eeprom-memory-map.md; a new field gets its address there first. Every
// number of two bytes is low byte first.
struct PlanterStorage {
    static constexpr uint16_t kVersion        = 4;
    static constexpr uint16_t kBaudrate       = 10;
    static constexpr uint16_t kRtkQuality     = 11;
    static constexpr uint16_t kPosition       = 60;     // 3 x int16; all -1: not calibrated
    static constexpr uint16_t kPwmManual      = 72;
    static constexpr uint16_t kPwmAuto        = 74;
    static constexpr uint16_t kKp             = 76;
    static constexpr uint16_t kKi             = 78;
    static constexpr uint16_t kKd             = 80;
    static constexpr uint16_t kOffset         = 82;     // int16
    static constexpr uint16_t kFlags          = 84;
    static constexpr uint16_t kStartError     = 86;
    static constexpr uint16_t kMaxPosition    = 88;

    static constexpr uint8_t kLayoutVersion = 1;

    // The flags byte.

    static constexpr uint8_t kFlagGps             = 0b00100000;    // always 1: there is no feeler sensor input yet
    static constexpr uint8_t kFlagPwmBypass       = 0b00001000;
    static constexpr uint8_t kFlagOnOffValve      = 0b00000100;    // always 1: the only valve block it drives
    static constexpr uint8_t kFlagInvertHydraulics = 0b00000010;
    static constexpr uint8_t kFlagInvertElement   = 0b00000001;
    // The bits that are the same in every flags byte this firmware writes.
    static constexpr uint8_t kFixedFlagsMask      = 0b11110100;
    static constexpr uint8_t kFixedFlags          = kFlagGps | kFlagOnOffValve;

    // Puts what is stored into settings, which holds the defaults. A value
    // out of range leaves its default; so does the whole block when it is
    // not this firmware's.
    static void Load(PlanterSettings& settings);

    static void Save(const PlanterSettings& settings);

    // One value each, for a change outside a calibration.
    static void SaveOffset(int8_t offsetCm);
    static void SaveBaudrate(uint8_t index);
};

}  // namespace triton
