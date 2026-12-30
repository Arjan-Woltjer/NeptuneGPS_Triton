/*
  test_SettingsTable - the ranges and steps of the planter's settings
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
// Before Arduino.h, whose min() and max() macros break GCC's headers.
#include <initializer_list>

#include <AUnit.h>
#include <string.h>

#include <Arduino.h>

#include "config/SettingsTable.hpp"

using namespace triton;

namespace {
PlanterSetting id(uint8_t i) { return static_cast<PlanterSetting>(i); }
}

test(SettingsTable, everyLineIsAtItsOwnPlaceWithItsOwnKey) {
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        const PlanterSettingLine& line = SettingsTable::Line(id(i));
        assertEqual(static_cast<int>(line.id), static_cast<int>(i));
        assertTrue(SettingsTable::Find(line.key) == &line);
        assertTrue(line.lowest < line.highest);
    }
    assertTrue(SettingsTable::Find("nothing") == nullptr);
}

test(SettingsTable, theDefaultsAreInRange) {
    const PlanterSettings settings;
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        assertTrue(SettingsTable::IsValid(id(i), SettingsTable::Get(settings, id(i))));
    }
}

test(SettingsTable, setChangesOneSettingAndOnlyInRange) {
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        const PlanterSettingLine& line = SettingsTable::Line(id(i));
        for (int16_t value : { line.lowest, line.highest }) {
            PlanterSettings settings;
            assertTrue(SettingsTable::Set(settings, id(i), value));
            assertEqual(static_cast<int>(SettingsTable::Get(settings, id(i))), static_cast<int>(value));
            const PlanterSettings fresh;
            for (uint8_t j = 0; j < SettingsTable::kCount; j++) {
                if (j != i) {
                    assertEqual(static_cast<int>(SettingsTable::Get(settings, id(j))),
                                static_cast<int>(SettingsTable::Get(fresh, id(j))));
                }
            }
        }
        PlanterSettings settings;
        const int16_t before = SettingsTable::Get(settings, id(i));
        assertFalse(SettingsTable::Set(settings, id(i), line.lowest - 1));
        assertFalse(SettingsTable::Set(settings, id(i), line.highest + 1));
        // What a byte too many would turn into.
        assertFalse(SettingsTable::Set(settings, id(i), line.highest + 256));
        assertEqual(static_cast<int>(SettingsTable::Get(settings, id(i))), static_cast<int>(before));
    }
    assertFalse(SettingsTable::IsValid(PlanterSetting::RtkQuality, 3));
}

test(SettingsTable, stepsStayInRange) {
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        const PlanterSettingLine& line = SettingsTable::Line(id(i));
        for (int direction : { 1, -1 }) {
            int16_t value = SettingsTable::Get(PlanterSettings(), id(i));
            for (int n = 0; n < 300; n++) {
                value = SettingsTable::Step(id(i), value, direction);
                assertTrue(SettingsTable::IsValid(id(i), value));
            }
            assertEqual(static_cast<int>(value), static_cast<int>(direction > 0 ? line.highest : line.lowest));
        }
        assertEqual(static_cast<int>(SettingsTable::Step(id(i), line.lowest, 0)), static_cast<int>(line.lowest));
    }
    assertEqual(static_cast<int>(SettingsTable::Step(PlanterSetting::PwmManual, 90, 1)), 95);
    assertEqual(static_cast<int>(SettingsTable::Step(PlanterSetting::Kp, 50, -1)), 49);
}

// The calibration points are not the end of the drawbar's travel.
test(SettingsTable, theLargestPositionMayBePastTheCalibrationPoints) {
    assertEqual(static_cast<int>(PlanterSettings().maxPositionCm), 6);
    assertTrue(SettingsTable::IsValid(PlanterSetting::MaxPosition, 10));
    assertFalse(SettingsTable::IsValid(PlanterSetting::MaxPosition, 11));
}

test(SettingsTable, usablePositionReadings) {
    const int16_t rising[] = { 201, 428, 687 };
    const int16_t falling[] = { 687, 428, 201 };
    const int16_t tight[] = { 400, 430, 460 };
    const int16_t tooTight[] = { 400, 430, 459 };
    const int16_t tooTightFalling[] = { 459, 430, 401 };
    const int16_t same[] = { 428, 428, 428 };
    const int16_t backAndForth[] = { 201, 428, 210 };
    const int16_t loose[] = { 5, 428, 687 };
    const int16_t shorted[] = { 201, 428, 1018 };
    const int16_t erased[] = { -1, -1, -1 };
    assertTrue(PlanterSettings::IsUsable(rising));
    assertTrue(PlanterSettings::IsUsable(falling));
    assertTrue(PlanterSettings::IsUsable(tight));
    assertFalse(PlanterSettings::IsUsable(tooTight));
    assertFalse(PlanterSettings::IsUsable(tooTightFalling));
    assertFalse(PlanterSettings::IsUsable(same));
    assertFalse(PlanterSettings::IsUsable(backAndForth));
    assertFalse(PlanterSettings::IsUsable(loose));
    assertFalse(PlanterSettings::IsUsable(shorted));
    assertFalse(PlanterSettings::IsUsable(erased));
}
