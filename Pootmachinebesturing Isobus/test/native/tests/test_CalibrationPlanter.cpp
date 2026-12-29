/*
  test_CalibrationPlanter - the calibration wizard on the cab's LCD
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
#include <string.h>

#include "PlanterFixture.hpp"
#include "config/LanguagePlanter.hpp"
#include "config/PlanterStorage.hpp"

using namespace triton;

namespace {

// A planter with a calibration of its own to lose, at the wizard's keys.
struct WizardFixture : PlanterFixture {
    bool Shows(uint8_t row, const char* text) const { return strcmp(lcd.Row(row), text) == 0; }
    bool Title(const char* text) const { return calibration->IsOpen() && Shows(0, text); }

    void Both(bool pressed) { Plus(pressed); Minus(pressed); }
    // A press and its release, no longer than one step of a value.
    void TapPlus(unsigned long ms = 150)  { Plus(true); Run(ms); Plus(false); Run(100); }
    void TapMinus(unsigned long ms = 150) { Minus(true); Run(ms); Minus(false); Run(100); }
    void TapBoth(unsigned long ms = 600)  { Both(true); Run(ms); Both(false); Run(100); }

    void Open() {
        Both(true);
        Run(1100);
        Both(false);
        Run(100);
    }
    // - on every screen up to this title.
    bool GoTo(const char* title) {
        for (int i = 0; i < 20 && !Title(title); i++) {
            TapMinus();
            Run(1000);
        }
        return Title(title);
    }
    // Stores one point with the drawbar there.
    void StoreAt(int reading) {
        analogReadValue(POSITION_SENS_PIN_3, reading);
        Run(500);
        TapBoth();
    }
    void Finish() {
        GoTo(L_CAL_COMPLETE);
        TapPlus();
        Run(1100);
    }
};

}  // namespace

test(CalibrationPlanter, bothKeysForASecondOpenIt) {
    WizardFixture f;
    f.Both(true);
    f.Run(900);
    assertFalse(f.calibration->IsOpen());
    f.Run(200);
    assertTrue(f.Title(L_CAL_POS));
    // Still held: nothing more happens.
    f.Run(5000);
    assertTrue(f.Title(L_CAL_POS));
    assertTrue(f.Shows(1, L_CAL_ACCEPT));
    // One of them comes up later than the other: not a choice.
    f.Plus(false);
    f.Run(1000);
    assertTrue(f.Shows(1, L_CAL_ACCEPT));
    assertTrue(f.Closed());
}

test(CalibrationPlanter, bothKeysAreNoChoice) {
    WizardFixture f;
    f.Open();
    f.Run(200);
    f.Both(true);
    f.Run(300);
    f.Minus(false);
    f.Run(1000);
    assertTrue(f.Shows(1, L_CAL_ACCEPT));
    f.Plus(false);
    f.Run(100);
    f.TapPlus();
    assertTrue(f.Shows(1, L_CAL_ADJUST));
}

test(CalibrationPlanter, aLongPressAndAShortTouchOfTheOtherKeyDoNotOpenIt) {
    WizardFixture f;
    f.Plus(true);
    f.Run(5000);
    f.Minus(true);
    f.Run(900);
    assertFalse(f.calibration->IsOpen());
    f.Plus(false);
    f.Run(5000);
    f.Plus(true);
    f.Run(10);
    f.Minus(false);
    f.Run(1000);
    assertFalse(f.calibration->IsOpen());
    f.Minus(true);
    f.Run(1100);
    assertTrue(f.calibration->IsOpen());
}

test(CalibrationPlanter, theKeyThatComesUpLastDoesNothing) {
    WizardFixture f;
    f.Open();
    f.GoTo(L_CAL_SWAP);
    f.TapPlus();
    f.Both(true);
    f.Run(80);
    f.Minus(false);
    f.Run(400);
    assertEqual(f.lcd.Row(3), "                 uit");
    f.Plus(false);
    f.Run(100);

    WizardFixture point;
    point.Open();
    point.TapPlus();
    point.Both(true);
    point.Run(400);
    point.Minus(false);
    point.Run(400);
    assertTrue(point.Closed());
}

test(CalibrationPlanter, oneHoldStoresOnePoint) {
    WizardFixture f;
    f.Open();
    f.TapPlus();
    f.Both(true);
    f.Run(600);
    assertTrue(f.Shows(3, "Dissel midden 0 cm  "));
    f.Minus(false);
    f.Run(200);
    f.Minus(true);
    f.Run(1000);
    assertTrue(f.Shows(3, "Dissel midden 0 cm  "));
}

test(CalibrationPlanter, swappingTheValvesFreesTheEndStop) {
    WizardFixture f;
    f.DrawbarAt(-6);
    f.Plus(true);
    f.Run(21000);
    f.Plus(false);
    assertTrue(f.implement->AtEndStop());
    f.Run(100);
    f.Open();
    f.GoTo(L_CAL_SWAP);
    f.TapPlus();
    f.TapPlus();
    f.TapBoth(200);
    f.Run(1000);
    f.Finish();
    assertTrue(f.settings.invertHydraulics);
    f.Switch(true);
    f.RunWithGps(300, 5);
    assertTrue(f.ModeIs(ControlMode::Auto));
    assertFalse(f.Closed());
}

test(CalibrationPlanter, opensInHoldButNotInAutoOrStop) {
    WizardFixture f;
    f.Switch(true);
    f.Run(100);
    assertTrue(f.ModeIs(ControlMode::Hold));
    f.Open();
    assertTrue(f.calibration->IsOpen());

    WizardFixture steering;
    steering.Switch(true);
    steering.RunWithGps(200, 0);
    assertTrue(steering.ModeIs(ControlMode::Auto));
    steering.Both(true);
    steering.RunWithGps(5000, 0);
    assertFalse(steering.calibration->IsOpen());
    assertTrue(steering.ModeIs(ControlMode::Auto));
    assertEqual(static_cast<int>(steering.settings.offsetCm), 0);

    WizardFixture stopped;
    stopped.cab->RequestStop();
    stopped.Both(true);
    stopped.Run(5000);
    assertFalse(stopped.calibration->IsOpen());
}

test(CalibrationPlanter, minusGoesThroughEveryScreenInTheManualsOrder) {
    WizardFixture f;
    f.Open();
    const char* const titles[] = {
        L_CAL_POS, L_CAL_KP, L_CAL_KI, L_CAL_KD, L_CAL_PWM_M, L_CAL_PWM_A, L_CAL_MARGIN, L_CAL_MAXPOS, L_CAL_OFFSET,
        L_CAL_BYPASS, L_CAL_SWAP, L_CAL_ELEMENT, L_CAL_BAUD, L_CAL_QUAL, L_CAL_COMPLETE,
    };
    for (const char* title : titles) {
        assertTrue(f.Title(title));
        assertTrue(f.Shows(2, L_CAL_DECLINE));
        f.TapMinus();
        assertTrue(f.Shows(1, L_CAL_DECLINED));
        f.Run(1000);
    }
    assertFalse(f.calibration->IsOpen());
    assertTrue(strncmp(f.lcd.Row(1), "Actuele positie", 15) == 0);
    assertEqual(EEPROM.changes, 0);
}

test(CalibrationPlanter, theDrawbarCalibration) {
    WizardFixture f;
    f.settings.positionCalibrated = false;
    f.Open();
    f.TapPlus();
    assertTrue(f.Shows(3, "Dissel rechts 6 cm  "));

    // The keys move the drawbar, at the manual speed.
    f.Minus(true);
    f.Run(200);
    assertTrue(f.Right());
    assertEqual(f.Bypass(), 90);
    assertEqual(f.lcd.Row(3)[18], '<');
    f.Minus(false);
    f.Run(20);
    assertTrue(f.Closed());
    f.Plus(true);
    f.Run(200);
    assertTrue(f.Left());
    assertEqual(f.lcd.Row(3)[19], '>');
    f.Plus(false);
    f.Run(100);

    f.StoreAt(820);
    assertTrue(f.Shows(3, "Dissel midden 0 cm  "));
    f.StoreAt(510);
    assertTrue(f.Shows(3, "Dissel links  6 cm  "));
    f.StoreAt(190);
    assertTrue(f.Shows(1, L_CAL_DONE));
    assertFalse(f.settings.positionCalibrated);
    f.Run(1000);
    assertTrue(f.Title(L_CAL_KP));
    f.Finish();

    assertFalse(f.calibration->IsOpen());
    assertTrue(f.settings.positionCalibrated);
    assertEqual(static_cast<int>(f.settings.positionReadings[0]), 820);
    assertEqual(static_cast<int>(f.settings.positionReadings[1]), 510);
    assertEqual(static_cast<int>(f.settings.positionReadings[2]), 190);
    f.Run(100);
    assertEqual(f.implement->GetPosition(), 6);
    PlanterSettings loaded;
    PlanterStorage::Load(loaded);
    assertTrue(loaded.positionCalibrated);
    assertEqual(static_cast<int>(loaded.positionReadings[0]), 820);
}

test(CalibrationPlanter, aCalibratedPlanterSteers) {
    WizardFixture f;
    f.settings.positionCalibrated = false;
    f.Open();
    f.TapPlus();
    f.StoreAt(200);
    f.StoreAt(500);
    f.StoreAt(800);
    f.Run(1000);
    f.Finish();
    f.DrawbarAt(0);
    f.Switch(true);
    f.RunWithGps(500, 5);
    assertTrue(f.ModeIs(ControlMode::Auto));
    assertTrue(f.Left());
}

test(CalibrationPlanter, bothKeysDoNotMoveTheDrawbarOnTheWay) {
    WizardFixture f;
    f.Open();
    f.TapPlus();
    // One key 60 ms ahead of the other, at both ends.
    f.Plus(true);
    f.Run(60);
    assertTrue(f.Closed());
    f.Minus(true);
    f.Run(300);
    assertTrue(f.Closed());
    assertTrue(f.Shows(3, "Dissel rechts 6 cm  "));
    f.Run(300);
    assertTrue(f.Shows(3, "Dissel midden 0 cm  "));
    f.Plus(false);
    f.Run(500);
    // The key that is still down moves nothing until it has been up.
    assertTrue(f.Closed());
    f.Minus(false);
    f.Run(100);
    f.Minus(true);
    f.Run(200);
    assertTrue(f.Right());
}

test(CalibrationPlanter, readingsThatAreNoPositionStartOver) {
    WizardFixture f;
    f.Open();
    f.TapPlus();
    f.StoreAt(500);
    f.StoreAt(505);
    f.StoreAt(510);
    // Stays until a key is chosen.
    f.Run(5000);
    assertTrue(f.Title(L_CAL_POS));
    assertTrue(f.Shows(1, L_CAL_ACCEPT));
    assertTrue(f.Shows(3, L_CAL_POS_BAD));
    f.Finish();
    assertEqual(static_cast<int>(f.settings.positionReadings[0]), 200);
}

test(CalibrationPlanter, aLooseSensorIsNotStored) {
    WizardFixture f;
    f.Open();
    f.TapPlus();
    analogReadValue(POSITION_SENS_PIN_3, 0);
    f.Run(100);
    assertEqual(f.lcd.Row(3)[18], 'P');
    assertEqual(f.lcd.Row(3)[19], '!');
    // Both keys do not store it, but they do lead out of the screen.
    f.TapBoth();
    assertTrue(f.Title(L_CAL_POS));
    assertTrue(f.Shows(1, L_CAL_ACCEPT));
    assertTrue(f.Shows(3, L_CAL_POS_BAD));
    f.TapMinus();
    f.Run(1000);
    assertTrue(f.Title(L_CAL_KP));
}

test(CalibrationPlanter, theEndShutoffWorksHereToo) {
    WizardFixture f;
    f.Open();
    f.TapPlus();
    f.Plus(true);
    f.Run(ImplementPlanter::kShutoffMs - 1000);
    assertTrue(f.Left());
    f.Run(2000);
    assertTrue(f.Closed());
    assertEqual(f.lcd.Row(3)[18], 'E');
}

test(CalibrationPlanter, editingANumber) {
    WizardFixture f;
    f.Open();
    f.GoTo(L_CAL_KP);
    f.TapPlus();
    assertTrue(f.Shows(3, "KP:          0.50   "));
    f.TapPlus();
    assertTrue(f.Shows(3, "KP:          0.51   "));
    f.TapMinus();
    f.TapMinus();
    assertTrue(f.Shows(3, "KP:          0.49   "));
    // Held: 100 ms, then every 250 ms.
    f.Plus(true);
    f.Run(1110);
    f.Plus(false);
    f.Run(100);
    assertTrue(f.Shows(3, "KP:          0.54   "));
    assertEqual(static_cast<int>(f.settings.kp), 50);
    f.TapBoth(200);
    assertTrue(f.Shows(1, L_CAL_DONE));
    assertTrue(f.Shows(3, "KP:          0.54   "));
    f.Run(1000);
    assertTrue(f.Title(L_CAL_KI));
    f.Finish();
    assertEqual(static_cast<int>(f.settings.kp), 54);
    assertEqual(static_cast<int>(EEPROM.read(76)), 54);
}

test(CalibrationPlanter, everySettingIsShownAndSaved) {
    struct Case { const char* title; bool plus; const char* before; const char* after; };
    const Case cases[] = {
        { L_CAL_KP,       true,  "KP:          0.50   ", "KP:          0.51   " },
        { L_CAL_KI,       true,  "KI:          0.50   ", "KI:          0.51   " },
        { L_CAL_KD,       true,  "KD:          0.01   ", "KD:          0.02   " },
        { L_CAL_PWM_M,    true,  "PWM handmatig: 90   ", "PWM handmatig: 95   " },
        { L_CAL_PWM_A,    false, "PWM automaat:  70   ", "PWM automaat:  65   " },
        { L_CAL_MARGIN,   true,  "Foutmarge:      2 cm", "Foutmarge:      3 cm" },
        { L_CAL_MAXPOS,   false, "Uitslag:        6 cm", "Uitslag:        5 cm" },
        { L_CAL_OFFSET,   false, "Offset:         0 cm", "Offset:        -1 cm" },
        { L_CAL_BYPASS,   false, "                 aan", "                 uit" },
        { L_CAL_SWAP,     true,  "                 uit", "                 aan" },
        { L_CAL_ELEMENT,  true,  "Nu: in het werk     ", "Nu: geheven         " },
        { L_CAL_BAUD,     true,  "Baudrate:      38400", "Baudrate:      57600" },
        { L_CAL_QUAL,     false, "Quality:        4   ", "Quality:        2   " },
    };
    assertEqual(sizeof(cases) / sizeof(cases[0]), static_cast<size_t>(SettingsTable::kCount));
    WizardFixture f;
    f.settings.kd = 1;
    f.Open();
    for (const Case& c : cases) {
        assertTrue(f.GoTo(c.title));
        f.TapPlus();
        assertTrue(f.Shows(1, L_CAL_ADJUST));
        assertTrue(f.Shows(2, L_CAL_ENTER));
        assertEqual(f.lcd.Row(3), c.before);
        if (c.plus) f.TapPlus(); else f.TapMinus();
        assertEqual(f.lcd.Row(3), c.after);
        f.TapBoth(200);
        f.Run(1000);
    }
    assertTrue(f.Title(L_CAL_COMPLETE));
    f.TapPlus();
    assertTrue(f.Shows(2, L_CAL_SAVE));
    f.Run(1000);
    assertFalse(f.calibration->IsOpen());
    const int expected[SettingsTable::kCount] = { 51, 51, 2, 95, 65, 3, 5, -1, 0, 1, 1, 6, 2 };
    PlanterSettings loaded;
    PlanterStorage::Load(loaded);
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        const PlanterSetting id = static_cast<PlanterSetting>(i);
        assertEqual(static_cast<int>(SettingsTable::Get(f.settings, id)), expected[i]);
        assertEqual(static_cast<int>(SettingsTable::Get(loaded, id)), expected[i]);
    }
    // The control took over the RTK quality.
    f.Run(20);
    assertEqual(static_cast<int>(f.guidance.GetRtkQuality()), 2);
}

test(CalibrationPlanter, thePlantingElementsStateIsLive) {
    WizardFixture f;
    f.Open();
    f.GoTo(L_CAL_ELEMENT);
    f.TapPlus();
    assertEqual(f.lcd.Row(3), "Nu: in het werk     ");
    f.InWork(false);
    f.Run(50);
    assertEqual(f.lcd.Row(3), "Nu: geheven         ");
}

test(CalibrationPlanter, minusAtTheEndKeepsTheOldSettings) {
    WizardFixture f;
    f.Open();
    f.GoTo(L_CAL_KP);
    f.TapPlus();
    f.TapPlus();
    f.TapBoth(200);
    f.Run(1000);
    f.GoTo(L_CAL_COMPLETE);
    f.TapMinus();
    assertTrue(f.Shows(2, L_CAL_NOSAVE));
    f.Run(1000);
    assertFalse(f.calibration->IsOpen());
    assertEqual(static_cast<int>(f.settings.kp), 50);
    assertEqual(EEPROM.changes, 0);
    assertTrue(f.session.GetOwner() == SettingsOwner::None);
}

test(CalibrationPlanter, aKeyHeldWhenItClosesDoesNotMoveTheDrawbar) {
    WizardFixture f;
    f.Open();
    f.GoTo(L_CAL_COMPLETE);
    f.Plus(true);
    f.Run(3000);
    assertFalse(f.calibration->IsOpen());
    assertTrue(f.Closed());
    f.Plus(false);
    f.Run(100);
    f.Plus(true);
    f.Run(100);
    assertTrue(f.Left());
}

test(CalibrationPlanter, doesNotSteerWhileItIsOpen) {
    WizardFixture f;
    f.Open();
    f.Switch(true);
    f.RunWithGps(5000, 10);
    assertTrue(f.calibration->IsOpen());
    assertTrue(f.Closed());
}

test(CalibrationPlanter, theStopButtonClosesItAndTheValves) {
    WizardFixture f;
    f.Open();
    f.TapPlus();
    f.Plus(true);
    f.Run(200);
    assertTrue(f.Left());
    f.cab->RequestStop();
    assertTrue(f.Closed());
    f.Run(10);
    assertFalse(f.calibration->IsOpen());
    assertTrue(f.session.GetOwner() == SettingsOwner::None);
    f.Run(10000);
    assertTrue(f.Closed());
    assertTrue(f.ModeIs(ControlMode::Stop));
    assertTrue(strncmp(f.lcd.Row(3) + 14, "STOP", 4) == 0);
    f.Plus(false);
    f.Run(1000);
    assertTrue(f.ModeIs(ControlMode::Manual));
    assertEqual(EEPROM.changes, 0);
}

test(CalibrationPlanter, oneCharacterOfTheLcdPerPass) {
    WizardFixture f;
    f.lcd.multiCharWrites = 0;
    f.Open();
    f.TapPlus();
    f.StoreAt(200);
    f.StoreAt(500);
    f.StoreAt(800);
    f.Run(1000);
    f.Finish();
    f.Run(500);
    assertFalse(f.calibration->IsOpen());
    assertEqual(f.lcd.multiCharWrites, 0);
}

test(CalibrationPlanter, everyTextIsAsWideAsTheLcd) {
    const char* const texts[] = {
        L_DEVICE, L_OFFSET, L_CAL_POS, L_CAL_POS_RIGHT, L_CAL_POS_MIDDLE, L_CAL_POS_LEFT, L_CAL_POS_BAD, L_CAL_IN_WORK, L_CAL_LIFTED, L_CAL_MARGIN, L_CAL_MARGIN_AD,
        L_CAL_MAXPOS, L_CAL_MAXPOS_AD, L_CAL_OFFSET, L_CAL_OFFSET_AD, L_CAL_BYPASS, L_CAL_SWAP, L_CAL_ELEMENT,
        L_CAL_BAUD, L_CAL_BAUD_AD, L_CAL_COMPLETE, L_CAL_ON_USB, L_CAL_ON_USB_2,
    };
    for (const char* text : texts) {
        assertEqual(strlen(text), static_cast<size_t>(20));
    }
}
