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
#include "SettingsTable.hpp"

#include <string.h>

namespace triton
{

// KP and KI: the manual wants their sum near 1. KD: the manual advises against
// more than 0.04, where the control starts to swing.
static const PlanterSettingLine kLines[SettingsTable::kCount] = {
    { PlanterSetting::Kp,                    "kp",       SettingKind::Hundredths, 0,  100, 1 },
    { PlanterSetting::Ki,                    "ki",       SettingKind::Hundredths, 0,  100, 1 },
    { PlanterSetting::Kd,                    "kd",       SettingKind::Hundredths, 0,  10,  1 },
    { PlanterSetting::PwmManual,             "pwmman",   SettingKind::Number,     20, 255, 5 },
    { PlanterSetting::PwmAuto,               "pwmauto",  SettingKind::Number,     20, 255, 5 },
    { PlanterSetting::StartError,            "margin",   SettingKind::Number,     1,  5,   1 },
    { PlanterSetting::MaxPosition,           "maxpos",   SettingKind::Number,     1,  PlanterSettings::kLargestMaxPositionCm, 1 },
    { PlanterSetting::Offset,                "offset",   SettingKind::Number,
      -PlanterSettings::kMaxOffsetCm, PlanterSettings::kMaxOffsetCm, 1 },
    { PlanterSetting::PwmBypass,             "bypass",   SettingKind::YesNo,      0,  1,   1 },
    { PlanterSetting::InvertHydraulics,      "valveinv", SettingKind::YesNo,      0,  1,   1 },
    { PlanterSetting::InvertPlantingElement, "workinv",  SettingKind::YesNo,      0,  1,   1 },
    { PlanterSetting::GpsBaudrate,           "baud",     SettingKind::Baudrate,   0,  7,   1 },
    { PlanterSetting::RtkQuality,            "rtkq",     SettingKind::RtkQuality, 2,  4,   2 },
};

const PlanterSettingLine& SettingsTable::Line(PlanterSetting id) {
    return kLines[static_cast<uint8_t>(id)];
}

const PlanterSettingLine* SettingsTable::Find(const char* key) {
    for (const PlanterSettingLine& line : kLines) {
        if (strcmp(line.key, key) == 0) {
            return &line;
        }
    }
    return nullptr;
}

bool SettingsTable::IsValid(PlanterSetting id, int16_t value) {
    const PlanterSettingLine& line = Line(id);
    if (line.kind == SettingKind::RtkQuality) {
        return value == line.lowest || value == line.highest;
    }
    return value >= line.lowest && value <= line.highest;
}

int16_t SettingsTable::Step(PlanterSetting id, int16_t value, int direction) {
    const PlanterSettingLine& line = Line(id);
    if (direction != 1 && direction != -1) {
        return value;
    }
    if (line.kind == SettingKind::YesNo || line.kind == SettingKind::RtkQuality) {
        return direction > 0 ? line.highest : line.lowest;
    }
    const int next = value + direction * line.step;
    return next >= line.lowest && next <= line.highest ? static_cast<int16_t>(next) : value;
}

int16_t SettingsTable::Get(const PlanterSettings& settings, PlanterSetting id) {
    switch (id) {
        case PlanterSetting::Kp:                    return settings.kp;
        case PlanterSetting::Ki:                    return settings.ki;
        case PlanterSetting::Kd:                    return settings.kd;
        case PlanterSetting::PwmManual:             return settings.pwmManual;
        case PlanterSetting::PwmAuto:               return settings.pwmAuto;
        case PlanterSetting::StartError:            return settings.startErrorCm;
        case PlanterSetting::MaxPosition:           return settings.maxPositionCm;
        case PlanterSetting::Offset:                return settings.offsetCm;
        case PlanterSetting::PwmBypass:             return settings.pwmBypass ? 1 : 0;
        case PlanterSetting::InvertHydraulics:      return settings.invertHydraulics ? 1 : 0;
        case PlanterSetting::InvertPlantingElement: return settings.invertPlantingElement ? 1 : 0;
        case PlanterSetting::GpsBaudrate:           return settings.gpsBaudIndex;
        case PlanterSetting::RtkQuality:            return settings.rtkQuality;
        case PlanterSetting::Count:                 break;
    }
    return 0;
}

bool SettingsTable::Set(PlanterSettings& settings, PlanterSetting id, int16_t value) {
    if (id == PlanterSetting::Count || !IsValid(id, value)) {
        return false;
    }
    const uint8_t byteValue = static_cast<uint8_t>(value);
    switch (id) {
        case PlanterSetting::Kp:                    settings.kp = byteValue; break;
        case PlanterSetting::Ki:                    settings.ki = byteValue; break;
        case PlanterSetting::Kd:                    settings.kd = byteValue; break;
        case PlanterSetting::PwmManual:             settings.pwmManual = byteValue; break;
        case PlanterSetting::PwmAuto:               settings.pwmAuto = byteValue; break;
        case PlanterSetting::StartError:            settings.startErrorCm = byteValue; break;
        case PlanterSetting::MaxPosition:           settings.maxPositionCm = byteValue; break;
        case PlanterSetting::Offset:                settings.offsetCm = static_cast<int8_t>(value); break;
        case PlanterSetting::PwmBypass:             settings.pwmBypass = value != 0; break;
        case PlanterSetting::InvertHydraulics:      settings.invertHydraulics = value != 0; break;
        case PlanterSetting::InvertPlantingElement: settings.invertPlantingElement = value != 0; break;
        case PlanterSetting::GpsBaudrate:           settings.gpsBaudIndex = byteValue; break;
        case PlanterSetting::RtkQuality:            settings.rtkQuality = byteValue; break;
        case PlanterSetting::Count:                 break;
    }
    return true;
}

}  // namespace triton
