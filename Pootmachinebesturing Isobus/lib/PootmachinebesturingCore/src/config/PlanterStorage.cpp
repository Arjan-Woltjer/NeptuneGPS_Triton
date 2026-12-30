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
#include "PlanterStorage.hpp"

#include <Arduino.h>

#include "EepromStore.hpp"
#include "SettingsTable.hpp"

namespace triton
{

void PlanterStorage::Load(PlanterSettings& settings) {
    // Shared with the other projects and never moved, so without a version.
    SettingsTable::Set(settings, PlanterSetting::GpsBaudrate, EepromStore::ReadUint8(kBaudrate));
    SettingsTable::Set(settings, PlanterSetting::RtkQuality, EepromStore::ReadUint8(kRtkQuality));

    if (EepromStore::ReadUint8(kVersion) != kLayoutVersion) {
        return;
    }
    // The old Pootmachinebesturing writes 70-94 without touching the version.
    // Two bytes this layout leaves empty then hold its position readings.
    if (EepromStore::ReadUint8(kUnused1) != 0xFF || EepromStore::ReadUint8(kUnused2) != 0xFF) {
        return;
    }

    int16_t readings[PlanterSettings::kPointCount];
    for (uint8_t i = 0; i < PlanterSettings::kPointCount; i++) {
        readings[i] = EepromStore::ReadInt16Le(kPosition + 2 * i);
    }
    if (PlanterSettings::IsUsable(readings)) {
        for (uint8_t i = 0; i < PlanterSettings::kPointCount; i++) {
            settings.positionReadings[i] = readings[i];
        }
        settings.positionCalibrated = true;
    }

    SettingsTable::Set(settings, PlanterSetting::PwmManual, EepromStore::ReadUint8(kPwmManual));
    SettingsTable::Set(settings, PlanterSetting::PwmAuto, EepromStore::ReadUint8(kPwmAuto));
    SettingsTable::Set(settings, PlanterSetting::Kp, EepromStore::ReadUint8(kKp));
    SettingsTable::Set(settings, PlanterSetting::Ki, EepromStore::ReadUint8(kKi));
    SettingsTable::Set(settings, PlanterSetting::Kd, EepromStore::ReadUint8(kKd));
    SettingsTable::Set(settings, PlanterSetting::Offset, EepromStore::ReadInt16Le(kOffset));
    SettingsTable::Set(settings, PlanterSetting::StartError, EepromStore::ReadUint8(kStartError));
    SettingsTable::Set(settings, PlanterSetting::MaxPosition, EepromStore::ReadUint8(kMaxPosition));

    const uint8_t flags = EepromStore::ReadUint8(kFlags);
    settings.pwmBypass = (flags & kFlagPwmBypass) != 0;
    settings.invertHydraulics = (flags & kFlagInvertHydraulics) != 0;
    settings.invertPlantingElement = (flags & kFlagInvertElement) != 0;
}

void PlanterStorage::Save(const PlanterSettings& settings) {
    // The version goes last: when the power fails halfway, the next start
    // finds no version and uses the defaults, not a mix of old and new.
    EepromStore::WriteUint8(kVersion, 0xFF);

    for (uint8_t i = 0; i < PlanterSettings::kPointCount; i++) {
        EepromStore::WriteInt16Le(kPosition + 2 * i,
                                  settings.positionCalibrated ? settings.positionReadings[i] : int16_t(-1));
    }
    EepromStore::WriteUint8(kUnused1, 0xFF);
    EepromStore::WriteUint8(kUnused2, 0xFF);
    EepromStore::WriteUint8(kPwmManual, settings.pwmManual);
    EepromStore::WriteUint8(kPwmAuto, settings.pwmAuto);
    EepromStore::WriteUint8(kKp, settings.kp);
    EepromStore::WriteUint8(kKi, settings.ki);
    EepromStore::WriteUint8(kKd, settings.kd);
    EepromStore::WriteInt16Le(kOffset, settings.offsetCm);
    EepromStore::WriteUint8(kStartError, settings.startErrorCm);
    EepromStore::WriteUint8(kMaxPosition, settings.maxPositionCm);

    uint8_t flags = kFlagGps | kFlagOnOffValve;
    if (settings.pwmBypass) {
        flags |= kFlagPwmBypass;
    }
    if (settings.invertHydraulics) {
        flags |= kFlagInvertHydraulics;
    }
    if (settings.invertPlantingElement) {
        flags |= kFlagInvertElement;
    }
    EepromStore::WriteUint8(kFlags, flags);

    EepromStore::WriteUint8(kBaudrate, settings.gpsBaudIndex);
    EepromStore::WriteUint8(kRtkQuality, settings.rtkQuality);

    EepromStore::WriteUint8(kVersion, kLayoutVersion);
}

void PlanterStorage::SaveOffset(int8_t offsetCm) {
    // Nothing saved yet: these two bytes alone would not be read back.
    if (EepromStore::ReadUint8(kVersion) == kLayoutVersion) {
        EepromStore::WriteInt16Le(kOffset, offsetCm);
    }
}

void PlanterStorage::SaveBaudrate(uint8_t index) {
    EepromStore::WriteUint8(kBaudrate, index);
}

}  // namespace triton
