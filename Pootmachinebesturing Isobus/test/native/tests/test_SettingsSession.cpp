/*
  test_SettingsSession - changing the settings, one front end at a time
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

#include <AUnit.h>

#include <Arduino.h>

#include "config/PlanterStorage.hpp"
#include "config/SettingsSession.hpp"

using namespace triton;

test(SettingsSession, aDraftReachesTheControlAndEepromOnlyOnSave) {
    EEPROM.eepromReset();
    PlanterSettings settings;
    SettingsSession session(&settings);
    assertTrue(session.Begin(SettingsOwner::Cab));
    assertTrue(session.Set(SettingsOwner::Cab, PlanterSetting::Kp, 70));
    const int16_t readings[] = { 700, 500, 300 };
    assertTrue(session.SetPosition(SettingsOwner::Cab, readings));
    assertEqual(static_cast<int>(session.Get(PlanterSetting::Kp)), 70);
    assertEqual(static_cast<int>(settings.kp), 50);
    assertFalse(settings.positionCalibrated);
    assertEqual(EEPROM.changes, 0);

    assertTrue(session.Save(SettingsOwner::Cab));
    assertTrue(session.GetOwner() == SettingsOwner::None);
    assertEqual(static_cast<int>(settings.kp), 70);
    assertTrue(settings.positionCalibrated);
    assertEqual(static_cast<int>(settings.positionReadings[2]), 300);
    PlanterSettings loaded;
    PlanterStorage::Load(loaded);
    assertEqual(static_cast<int>(loaded.kp), 70);
    assertTrue(loaded.positionCalibrated);
}

test(SettingsSession, cancelChangesNothing) {
    EEPROM.eepromReset();
    PlanterSettings settings;
    SettingsSession session(&settings);
    session.Begin(SettingsOwner::Serial);
    session.Set(SettingsOwner::Serial, PlanterSetting::Kp, 70);
    session.Cancel(SettingsOwner::Serial);
    assertEqual(static_cast<int>(session.Get(PlanterSetting::Kp)), 50);
    assertEqual(static_cast<int>(settings.kp), 50);
    assertEqual(EEPROM.changes, 0);
    // The next draft does not have the dropped value.
    session.Begin(SettingsOwner::Cab);
    assertEqual(static_cast<int>(session.Get(PlanterSetting::Kp)), 50);
}

test(SettingsSession, onlyTheOwnerCanTouchTheDraft) {
    EEPROM.eepromReset();
    PlanterSettings settings;
    SettingsSession session(&settings);
    const int16_t readings[] = { 700, 500, 300 };
    assertFalse(session.Set(SettingsOwner::Cab, PlanterSetting::Kp, 70));
    assertFalse(session.Set(SettingsOwner::None, PlanterSetting::Kp, 70));
    assertFalse(session.Save(SettingsOwner::None));
    assertFalse(session.Begin(SettingsOwner::None));
    assertTrue(session.Begin(SettingsOwner::Cab));
    assertFalse(session.Begin(SettingsOwner::Serial));
    assertFalse(session.Set(SettingsOwner::Serial, PlanterSetting::Kp, 70));
    assertFalse(session.SetPosition(SettingsOwner::Serial, readings));
    assertFalse(session.Save(SettingsOwner::Serial));
    session.Cancel(SettingsOwner::Serial);
    assertTrue(session.GetOwner() == SettingsOwner::Cab);
    // Beginning again keeps the draft.
    session.Set(SettingsOwner::Cab, PlanterSetting::Ki, 40);
    assertTrue(session.Begin(SettingsOwner::Cab));
    assertEqual(static_cast<int>(session.Get(PlanterSetting::Ki)), 40);
}

test(SettingsSession, refusesWhatCannotBeUsed) {
    PlanterSettings settings;
    SettingsSession session(&settings);
    session.Begin(SettingsOwner::Cab);
    const int16_t readings[] = { 500, 500, 500 };
    assertFalse(session.SetPosition(SettingsOwner::Cab, readings));
    assertFalse(session.Set(SettingsOwner::Cab, PlanterSetting::StartError, 0));
    session.Save(SettingsOwner::Cab);
    assertFalse(settings.positionCalibrated);
    assertEqual(static_cast<int>(settings.startErrorCm), 2);
}
