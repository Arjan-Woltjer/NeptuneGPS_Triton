/*
  SettingsTable - every planter setting's name, range and step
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

#include "PlanterSettings.hpp"

namespace triton
{

// In the wizard's order, which is the user manual's. The position calibration
// is not a line: it is measured, or copied as three readings.
enum class PlanterSetting : uint8_t {
    Kp,
    Ki,
    Kd,
    PwmManual,
    PwmAuto,
    StartError,
    MaxPosition,
    Offset,
    PwmBypass,
    InvertHydraulics,
    InvertPlantingElement,
    GpsBaudrate,
    RtkQuality,
    Count
};

// How a value is shown and stepped.
enum class SettingKind : uint8_t {
    Number,
    Hundredths,     // 50 is shown as 0.50
    YesNo,
    Baudrate,       // an index into InterfaceGuidance's rates
    RtkQuality,     // 4 or 2
};

struct PlanterSettingLine {
    PlanterSetting id;
    const char*    key;         // the console's name for it, unique
    SettingKind    kind;
    int16_t        lowest;
    int16_t        highest;
    int16_t        step;        // one press of + or -
};

// The one place a setting's range is defined: the wizard, the console and the
// load at start-up all use it, so what can be saved is what is loaded back.
struct SettingsTable {
    static constexpr uint8_t kCount = static_cast<uint8_t>(PlanterSetting::Count);

    static const PlanterSettingLine& Line(PlanterSetting id);
    static const PlanterSettingLine* Find(const char* key);
    static bool IsValid(PlanterSetting id, int16_t value);

    // One press from value, direction 1 or -1, never past the range. Yes/no
    // and the RTK quality go to the highest or the lowest value.
    static int16_t Step(PlanterSetting id, int16_t value, int direction);

    static int16_t Get(const PlanterSettings& settings, PlanterSetting id);
    // False, changing nothing, when the value is out of range.
    static bool Set(PlanterSettings& settings, PlanterSetting id, int16_t value);
};

}  // namespace triton
