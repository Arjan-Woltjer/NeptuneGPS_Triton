/*
  test_PlanterStorage - the planter's settings in EEPROM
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

#include <Arduino.h>

#include "config/PlanterStorage.hpp"
#include "config/SettingsTable.hpp"

using namespace triton;

namespace {

bool GSame(const PlanterSettings& a, const PlanterSettings& b) {
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        const PlanterSetting id = static_cast<PlanterSetting>(i);
        if (SettingsTable::Get(a, id) != SettingsTable::Get(b, id)) {
            return false;
        }
    }
    for (uint8_t i = 0; i < PlanterSettings::kPointCount; i++) {
        if (a.positionReadings[i] != b.positionReadings[i]) {
            return false;
        }
    }
    return a.positionCalibrated == b.positionCalibrated;
}

PlanterSettings GLoaded() {
    PlanterSettings settings;
    PlanterStorage::Load(settings);
    return settings;
}

// Every value differs from its default.
PlanterSettings GOther() {
    PlanterSettings s;
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        const PlanterSetting id = static_cast<PlanterSetting>(i);
        const int16_t value = SettingsTable::Get(s, id);
        const int16_t up = SettingsTable::Step(id, value, 1);
        SettingsTable::Set(s, id, up != value ? up : SettingsTable::Step(id, value, -1));
    }
    s.offsetCm = -7;
    s.positionReadings[0] = 900;
    s.positionReadings[1] = 512;
    s.positionReadings[2] = 257;
    s.positionCalibrated = true;
    return s;
}

}  // namespace

test(PlanterStorage, anEmptyBoardStartsWithTheDefaultsUncalibrated) {
    EEPROM.eepromReset();
    assertTrue(GSame(GLoaded(), PlanterSettings()));
    assertFalse(GLoaded().positionCalibrated);
}

test(PlanterStorage, everySettingComesBack) {
    EEPROM.eepromReset();
    const PlanterSettings other = GOther();
    const PlanterSettings fresh;
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        const PlanterSetting id = static_cast<PlanterSetting>(i);
        assertNotEqual(static_cast<int>(SettingsTable::Get(other, id)), static_cast<int>(SettingsTable::Get(fresh, id)));
    }
    PlanterStorage::Save(other);
    assertTrue(GSame(GLoaded(), other));
}

test(PlanterStorage, theWholeRangeOfEverySettingComesBack) {
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        const PlanterSettingLine& line = SettingsTable::Line(static_cast<PlanterSetting>(i));
        for (int16_t value = line.lowest; value <= line.highest; value = static_cast<int16_t>(value + 1)) {
            PlanterSettings settings;
            if (!SettingsTable::Set(settings, line.id, value)) {
                continue;
            }
            EEPROM.eepromReset();
            PlanterStorage::Save(settings);
            assertTrue(GSame(GLoaded(), settings));
        }
    }
}

// The addresses and the byte order of the memory map.
test(PlanterStorage, theBytesAreWhereTheMemoryMapSaysTheyAre) {
    EEPROM.eepromReset();
    PlanterSettings s;
    s.positionReadings[0] = 0x0102;
    s.positionReadings[1] = 0x0203;
    s.positionReadings[2] = 0x0304;
    s.positionCalibrated = true;
    s.offsetCm = -2;
    s.invertPlantingElement = true;
    s.gpsBaudIndex = 7;
    s.rtkQuality = 2;
    PlanterStorage::Save(s);
    const int expected[][2] = {
        { 4, 1 }, { 10, 7 }, { 11, 2 },
        { 60, 0x02 }, { 61, 0x01 }, { 62, 0x03 }, { 63, 0x02 }, { 64, 0x04 }, { 65, 0x03 },
        { 72, 90 }, { 74, 70 }, { 76, 50 }, { 78, 50 }, { 80, 1 }, { 82, 0xFE }, { 83, 0xFF },
        { 84, 0b00101101 }, { 86, 2 }, { 88, 6 },
    };
    for (const auto& e : expected) {
        assertEqual(static_cast<int>(EEPROM.read(e[0])), e[1]);
    }
    // And nothing else: the other blocks belong to other projects.
    for (int address = 0; address < EEPROM_FAKE_SIZE; address++) {
        bool ours = false;
        for (const auto& e : expected) {
            ours = ours || e[0] == address;
        }
        if (!ours) {
            assertEqual(static_cast<int>(EEPROM.read(address)), 255);
        }
    }
}

test(PlanterStorage, anotherLayoutIsNotRead) {
    for (int version : { 0, 2, 255 }) {
        EEPROM.eepromReset();
        PlanterStorage::Save(GOther());
        EEPROM.eepromValue(4, static_cast<uint8_t>(version));
        const PlanterSettings loaded = GLoaded();
        assertFalse(loaded.positionCalibrated);
        assertEqual(static_cast<int>(loaded.kp), 50);
        assertFalse(loaded.invertHydraulics);
        // The receiver's bytes are shared and have no version.
        assertEqual(static_cast<int>(loaded.gpsBaudIndex), static_cast<int>(GOther().gpsBaudIndex));
    }
}

// The old Pootmachinebesturing writes 70-94, high byte first, and leaves the
// version alone.
test(PlanterStorage, whatTheOldFirmwareWroteOverItIsNotRead) {
    // Whatever its automatic PWM, which lands on the flags.
    for (int pwm = 0; pwm < 256; pwm++) {
        EEPROM.eepromReset();
        PlanterStorage::Save(GOther());
        const uint8_t old[] = { 0, 201, 1, 172, 2, 175, 0, 201, 1, 172, 2, 175, 90, 255, static_cast<uint8_t>(pwm), 255,
                                50, 255, 50, 255, 1, 255, 0, 0, 44 };
        for (size_t i = 0; i < sizeof(old); i++) {
            EEPROM.write(70 + static_cast<int>(i), old[i]);
        }
        const PlanterSettings loaded = GLoaded();
        assertFalse(loaded.positionCalibrated);
        assertFalse(loaded.invertHydraulics);
        assertEqual(static_cast<int>(loaded.kp), 50);
    }
}

test(PlanterStorage, aBoardThatHadTheOldFirmwareCanBeCalibrated) {
    EEPROM.eepromReset();
    for (int address = 70; address < 95; address++) {
        EEPROM.write(address, 44);
    }
    PlanterStorage::Save(GOther());
    assertTrue(GSame(GLoaded(), GOther()));
}

test(PlanterStorage, aSpoiledByteCostsOnlyItsOwnSetting) {
    for (int address : { 10, 11, 72, 74, 76, 78, 80, 82, 86, 88 }) {
        EEPROM.eepromReset();
        PlanterStorage::Save(GOther());
        EEPROM.eepromValue(address, address == 72 || address == 74 ? 3 : 200);
        const PlanterSettings loaded = GLoaded();
        const PlanterSettings fresh;
        int changed = 0;
        for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
            const PlanterSetting id = static_cast<PlanterSetting>(i);
            if (SettingsTable::Get(loaded, id) != SettingsTable::Get(GOther(), id)) {
                changed++;
                assertEqual(static_cast<int>(SettingsTable::Get(loaded, id)), static_cast<int>(SettingsTable::Get(fresh, id)));
            }
        }
        assertEqual(changed, 1);
        assertTrue(loaded.positionCalibrated);
    }
}

test(PlanterStorage, spoiledPositionReadingsAreNoCalibration) {
    EEPROM.eepromReset();
    PlanterStorage::Save(GOther());
    EEPROM.eepromValue(63, 0xFF);
    assertFalse(GLoaded().positionCalibrated);
    assertEqual(static_cast<int>(GLoaded().positionReadings[1]), 428);
}

test(PlanterStorage, anUncalibratedPlanterStaysThat) {
    EEPROM.eepromReset();
    PlanterStorage::Save(GOther());
    PlanterStorage::Save(PlanterSettings());
    assertFalse(GLoaded().positionCalibrated);
}

test(PlanterStorage, thePowerFailingHalfwayNeverMixesOldAndNew) {
    PlanterSettings old;
    old.positionCalibrated = true;
    bool sawNew = false;
    for (int writes = 0; writes < 40; writes++) {
        EEPROM.eepromReset();
        PlanterStorage::Save(old);
        EEPROM.powerFailsAfter(writes);
        PlanterStorage::Save(GOther());
        EEPROM.powerFailsAfter(-1);
        PlanterSettings loaded = GLoaded();
        const bool isNew = GSame(loaded, GOther());
        sawNew = sawNew || isNew;
        // The receiver's two bytes stand apart.
        loaded.gpsBaudIndex = old.gpsBaudIndex;
        loaded.rtkQuality = old.rtkQuality;
        assertTrue(isNew || GSame(loaded, old) || GSame(loaded, PlanterSettings()));
    }
    assertTrue(sawNew);
}

test(PlanterStorage, savingTheSameAgainOnlyTouchesTheVersion) {
    EEPROM.eepromReset();
    PlanterStorage::Save(GOther());
    EEPROM.changes = 0;
    PlanterStorage::Save(GOther());
    assertEqual(EEPROM.changes, 2);
}

test(PlanterStorage, theOffsetAloneNeedsAStoredBlock) {
    EEPROM.eepromReset();
    PlanterStorage::SaveOffset(5);
    assertEqual(static_cast<int>(EEPROM.read(82)), 255);
    PlanterStorage::Save(PlanterSettings());
    PlanterStorage::SaveOffset(-5);
    assertEqual(static_cast<int>(GLoaded().offsetCm), -5);
    PlanterStorage::SaveBaudrate(3);
    assertEqual(static_cast<int>(GLoaded().gpsBaudIndex), 3);
}
