/*
  SettingsSession - changing the settings, one front end at a time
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
#include "SettingsSession.hpp"

#include "PlanterStorage.hpp"

namespace triton
{

bool SettingsSession::Begin(SettingsOwner who) {
    if (who == SettingsOwner::None) {
        return false;
    }
    if (owner == SettingsOwner::None) {
        draft = *settings;
        owner = who;
    }
    return owner == who;
}

bool SettingsSession::Set(SettingsOwner who, PlanterSetting id, int16_t value) {
    return holds(who) && SettingsTable::Set(draft, id, value);
}

bool SettingsSession::SetPosition(SettingsOwner who, const int16_t* readings) {
    if (!holds(who) || !PlanterSettings::IsUsable(readings)) {
        return false;
    }
    for (uint8_t i = 0; i < PlanterSettings::kPointCount; i++) {
        draft.positionReadings[i] = readings[i];
    }
    draft.positionCalibrated = true;
    return true;
}

bool SettingsSession::Save(SettingsOwner who) {
    if (!holds(who)) {
        return false;
    }
    *settings = draft;
    PlanterStorage::Save(*settings);
    owner = SettingsOwner::None;
    return true;
}

void SettingsSession::Cancel(SettingsOwner who) {
    if (holds(who)) {
        owner = SettingsOwner::None;
    }
}

}  // namespace triton
