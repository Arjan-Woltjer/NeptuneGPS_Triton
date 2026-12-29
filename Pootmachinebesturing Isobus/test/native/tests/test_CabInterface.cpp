/*
  test_CabInterface - the modes, the keys, the stop and the LCD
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
// Before Arduino.h, whose min() and max() macros break GCC's <math.h>.
#include <math.h>

#include <AUnit.h>
#include <string.h>

#include "PlanterFixture.hpp"
#include "config/PlanterStorage.hpp"

using namespace triton;

test(CabInterface, startsInManualWithTheValvesClosed) {
    PlanterFixture f;
    assertTrue(f.ModeIs(ControlMode::Manual));
    f.Run(100);
    assertTrue(f.ModeIs(ControlMode::Manual));
    assertTrue(f.Closed());
}

test(CabInterface, automaticNeedsTheSwitchAndThePlantingElement) {
    PlanterFixture f;
    f.RunWithGps(100, 0);
    assertTrue(f.ModeIs(ControlMode::Manual));
    f.Switch(true);
    f.RunWithGps(100, 0);
    assertTrue(f.ModeIs(ControlMode::Auto));
    f.InWork(false);
    f.RunWithGps(100, 0);
    assertTrue(f.ModeIs(ControlMode::Manual));
    f.settings.invertPlantingElement = true;
    f.RunWithGps(100, 0);
    assertTrue(f.ModeIs(ControlMode::Auto));
}

test(CabInterface, neverAutomaticWithoutACalibration) {
    PlanterFixture f;
    PlanterSettings fresh;
    assertFalse(fresh.positionCalibrated);
    f.settings.positionCalibrated = false;
    f.Switch(true);
    f.RunWithGps(500, 5);
    assertTrue(f.HoldIs(HoldReason::Calibration));
    assertTrue(f.Closed());
    assertEqual(f.lcd.Row(3)[17], 'C');
}

test(CabInterface, holdsRightAfterPowerUpWithoutGps) {
    PlanterFixture f;
    millisValue(500);          // younger than the 2 s a fix may be old
    f.Switch(true);
    f.Run(100);
    assertTrue(f.HoldIs(HoldReason::Gps));
}

test(CabInterface, holdsOnEveryMissingMessage) {
    // Each of the four goes quiet while the other three go on.
    for (int quiet = 0; quiet < 4; quiet++) {
        PlanterFixture f;
        f.Switch(true);
        f.RunWithGps(200, 5);
        assertTrue(f.ModeIs(ControlMode::Auto));
        for (int i = 0; i < 210; i++) {
            millisValue(millis() + 10);
            if (quiet != 0) f.guidance.NoteGgaFixReceived();
            if (quiet != 1) f.guidance.SetSpeedKnots(3.0f);
            if (quiet != 2) f.guidance.SetXte(5);
            if (quiet != 3) f.guidance.SetQuality(4);
            f.cab->Update();
        }
        assertTrue(f.HoldIs(quiet == 3 ? HoldReason::Quality : HoldReason::Gps));
        assertTrue(f.Closed());
    }
}

test(CabInterface, holdsWithoutRtkAndBelowTheMinimumSpeed) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(200, 5);
    f.Gps(5);
    f.guidance.SetQuality(5);   // RTK float
    f.Run(10);
    assertTrue(f.HoldIs(HoldReason::Quality));
    assertEqual(f.lcd.Row(3)[17], 'Q');
    f.Gps(5);
    f.guidance.SetSpeedKnots(0.13f / GPS_MS_PER_KNOT);
    f.Run(10);
    assertTrue(f.HoldIs(HoldReason::Speed));
    assertEqual(f.lcd.Row(3)[17], 'S');
    assertTrue(f.Closed());
}

test(CabInterface, hold_theKeysStillMoveTheDrawbar) {
    PlanterFixture f;
    f.Switch(true);
    f.Run(100);
    assertTrue(f.HoldIs(HoldReason::Gps));
    f.Minus(true);
    f.Run(100);
    assertTrue(f.Right());
    assertEqual(static_cast<int>(f.settings.offsetCm), 0);
}

test(CabInterface, auto_aPressChangesTheOffsetByOneAndHoldingRepeats) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(200, 0);
    f.Plus(true);
    f.RunWithGps(200, 0);
    assertEqual(static_cast<int>(f.settings.offsetCm), 1);
    f.Plus(false);
    f.RunWithGps(100, 0);
    f.Plus(true);
    f.RunWithGps(200, 0);
    assertEqual(static_cast<int>(f.settings.offsetCm), 2);
    f.RunWithGps(1000, 0);
    assertEqual(static_cast<int>(f.settings.offsetCm), 4);
    f.Plus(false);
    f.Minus(true);
    f.RunWithGps(200, 0);
    assertEqual(static_cast<int>(f.settings.offsetCm), 3);
}

test(CabInterface, auto_theOffsetStopsAtTwenty) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(200, 0);
    f.Plus(true);
    f.RunWithGps(20000, 0);
    assertEqual(static_cast<int>(f.settings.offsetCm), 20);
    f.Plus(false);
    f.Minus(true);
    f.RunWithGps(40000, 0);
    assertEqual(static_cast<int>(f.settings.offsetCm), -20);
}

test(CabInterface, aKeyHeldWhileAutoEnds_doesNotMoveTheDrawbar) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(500, 0);
    f.Plus(true);
    f.RunWithGps(200, 0);
    f.Run(3000);
    assertTrue(f.ModeIs(ControlMode::Hold));
    assertTrue(f.Closed());
    f.Plus(false);
    f.Run(20);
    f.Plus(true);
    f.Run(50);
    assertTrue(f.Left());
}

test(CabInterface, aKeyHeldWhileAutoStarts_doesNotChangeTheOffset) {
    PlanterFixture f;
    f.Switch(true);
    f.Plus(true);
    f.Run(200);
    assertTrue(f.Left());
    f.RunWithGps(3000, 0);
    assertTrue(f.ModeIs(ControlMode::Auto));
    assertEqual(static_cast<int>(f.settings.offsetCm), 0);
}

test(CabInterface, bothKeysHeld_asksForTheCalibrationAndMovesNothing) {
    PlanterFixture f;
    f.Plus(true);
    f.Minus(true);
    bool asked = false;
    for (int i = 0; i < 110; i++) {
        f.Run(10);
        if (f.cab->GetButtons() == 2) asked = true;
        assertTrue(f.Closed());
    }
    assertTrue(asked);
}

test(CabInterface, stop_closesTheValvesAtOnce) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(500, 5);
    assertTrue(f.Left());
    f.cab->RequestStop();
    assertTrue(f.Closed());
    assertTrue(f.ModeIs(ControlMode::Stop));
    f.RunWithGps(20000, 5);        // the message is long gone, the switch is on
    assertTrue(f.ModeIs(ControlMode::Stop));
    assertTrue(f.Closed());
    assertEqual(strncmp(f.lcd.Row(3) + 14, "STOP ", 5), 0);
}

test(CabInterface, stop_isLeftOnlyThroughManual) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(500, 5);
    f.cab->RequestStop();
    f.Switch(false);
    f.RunWithGps(2500, 5);         // switch off, the message still fresh
    assertTrue(f.ModeIs(ControlMode::Stop));
    f.Plus(true);
    f.RunWithGps(2000, 5);         // a key is pressed
    assertTrue(f.ModeIs(ControlMode::Stop));
    assertTrue(f.Closed());
    f.Plus(false);
    f.RunWithGps(600, 5);
    assertTrue(f.ModeIs(ControlMode::Manual));
    f.Switch(true);
    f.RunWithGps(200, 5);
    assertTrue(f.ModeIs(ControlMode::Auto));
}

test(CabInterface, stop_everyNewMessageStartsTheWaitAgain) {
    PlanterFixture f;
    f.cab->RequestStop();
    for (int i = 0; i < 10; i++) {
        f.Run(1000);
        assertTrue(f.ModeIs(ControlMode::Stop));
        f.cab->RequestStop();
    }
    f.Run(3100);
    assertTrue(f.ModeIs(ControlMode::Manual));
}

test(CabInterface, screen_showsTheFourRowsOf2023) {
    PlanterFixture f;
    f.settings.offsetCm = -2;
    f.DrawbarAt(-3);
    f.RunWithGps(1000, 4);
    assertEqual(f.lcd.Row(0), "Offset:           -2");
    assertEqual(f.lcd.Row(1), "Actuele positie:  -3");
    assertEqual(f.lcd.Row(2), "Setpoint:          2");
    assertEqual(f.lcd.Row(3), "XTE:      4   M     ");
    f.Minus(true);
    f.RunWithGps(50, -123);
    assertEqual(f.lcd.Row(3), "XTE:   -123   M  <  ");
    f.Minus(false);
    f.Switch(true);
    f.RunWithGps(50, 0);
    assertEqual(f.lcd.Row(3), "XTE:      0   A     ");
}

test(CabInterface, steersFromHalfAKilometrePerHour) {
    PlanterFixture f;
    f.Switch(true);
    f.Gps(0);
    f.guidance.SetSpeedKnots(0.15f / GPS_MS_PER_KNOT);
    f.Run(10);
    assertTrue(f.ModeIs(ControlMode::Auto));
}

test(CabInterface, aSpeedThatCannotBe_holds) {
    const float odd[] = { INFINITY, NAN, 1.0e9f, -5.0f };
    for (float speed : odd) {
        PlanterFixture f;
        f.Switch(true);
        f.RunWithGps(500, 5);
        assertTrue(f.Left());
        f.Gps(5);
        f.guidance.SetSpeedKnots(speed);
        f.Run(10);
        assertTrue(f.HoldIs(HoldReason::Speed));
        assertTrue(f.Closed());
    }
}

test(CabInterface, auto_oneKeyJustBeforeTheOther_leavesTheOffsetAlone) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(200, 0);
    f.Plus(true);
    f.RunWithGps(60, 0);
    f.Minus(true);
    f.RunWithGps(500, 0);
    assertEqual(static_cast<int>(f.settings.offsetCm), 0);
}

test(CabInterface, stop_aSwitchThatBouncesDoesNotEndIt) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(500, 5);
    f.cab->RequestStop();
    f.RunWithGps(10000, 5);
    f.Switch(false);
    f.RunWithGps(50, 5);
    f.Switch(true);
    f.RunWithGps(1000, 5);
    assertTrue(f.ModeIs(ControlMode::Stop));
    assertTrue(f.Closed());
}

test(CabInterface, auto_theOffsetIsStoredOnceItStands) {
    PlanterFixture f;
    PlanterStorage::Save(f.settings);
    f.Switch(true);
    f.RunWithGps(200, 0);
    EEPROM.changes = 0;
    f.Plus(true);
    f.RunWithGps(2200, 0);
    f.Plus(false);
    const int offset = f.settings.offsetCm;
    assertEqual(offset, 5);
    f.RunWithGps(4000, 0);
    assertEqual(EEPROM.changes, 0);
    f.RunWithGps(1500, 0);
    assertEqual(EEPROM.changes, 1);
    PlanterSettings loaded;
    PlanterStorage::Load(loaded);
    assertEqual(static_cast<int>(loaded.offsetCm), offset);
    const int writes = EEPROM.writes;
    f.RunWithGps(20000, 0);
    assertEqual(EEPROM.writes, writes);
}

test(CabInterface, anOffsetPutBackRightAfterACalibrationIsStoredToo) {
    PlanterFixture f;
    PlanterStorage::Save(f.settings);
    f.session.Begin(SettingsOwner::Cab);
    f.session.Set(SettingsOwner::Cab, PlanterSetting::Offset, 1);
    f.session.Save(SettingsOwner::Cab);
    f.Switch(true);
    f.RunWithGps(200, 0);
    f.Minus(true);
    f.RunWithGps(200, 0);
    f.Minus(false);
    assertEqual(static_cast<int>(f.settings.offsetCm), 0);
    f.RunWithGps(6000, 0);
    PlanterSettings loaded;
    PlanterStorage::Load(loaded);
    assertEqual(static_cast<int>(loaded.offsetCm), 0);
}

test(CabInterface, auto_bothKeysLeaveTheOffsetAlone) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(200, 0);
    f.Plus(true);
    f.Minus(true);
    f.RunWithGps(1500, 0);
    f.Minus(false);
    f.RunWithGps(400, 0);
    assertEqual(static_cast<int>(f.settings.offsetCm), 0);
    f.Plus(false);
    f.RunWithGps(100, 0);
    f.Plus(true);
    f.RunWithGps(150, 0);
    assertEqual(static_cast<int>(f.settings.offsetCm), 1);
}

test(CabInterface, theRtkQualityOfTheSettingsCounts) {
    PlanterFixture f;
    f.settings.rtkQuality = 2;
    f.Switch(true);
    f.RunWithGps(200, 0);
    assertTrue(f.HoldIs(HoldReason::Quality));
    f.Gps(0);
    f.guidance.SetQuality(2);
    f.Run(10);
    assertTrue(f.ModeIs(ControlMode::Auto));
}
