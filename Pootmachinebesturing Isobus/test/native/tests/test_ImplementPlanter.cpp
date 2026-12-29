/*
  test_ImplementPlanter - the valves, the drawbar and the end shutoff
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

#include "PlanterFixture.hpp"
#include "config/SettingsTable.hpp"

using namespace triton;

test(ImplementPlanter, begin_closesEveryValve) {
    resetArduinoStub();
    digitalWrite(OUTPUT_LEFT_3, HIGH);
    PlanterValves::Begin();
    assertEqual(pinOutput(OUTPUT_LEFT_3), 0);
    assertEqual(pinOutput(OUTPUT_RIGHT_3), 0);
    assertEqual(pinOutput(OUTPUT_BYPASS_3), 0);
    assertEqual(pinFrequency(OUTPUT_BYPASS_3), 488.0f);
}

test(ImplementPlanter, auto_steersTowardsTheSetpointAndStopsOnIt) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(500, 4);
    assertTrue(f.ModeIs(ControlMode::Auto));
    assertEqual(f.implement->GetSetpoint(), 4);
    assertTrue(f.Left());
    assertEqual(f.Bypass(), 70);
    analogReadValue(POSITION_SENS_PIN_3, 500 + 175);   // 3.5 cm
    f.RunWithGps(300, 4);
    assertTrue(f.Left());      // under way: it goes on to the setpoint
    f.DrawbarAt(4);
    f.RunWithGps(500, 4);
    assertTrue(f.Closed());
    f.RunWithGps(300, -3);     // the other way
    assertTrue(f.Right());
}

test(ImplementPlanter, auto_leavesASmallErrorAlone) {
    PlanterFixture f;
    f.Switch(true);
    analogReadValue(POSITION_SENS_PIN_3, 500 + 90);   // 1.8 cm
    f.RunWithGps(1000, 0);
    assertTrue(f.ModeIs(ControlMode::Auto));
    assertTrue(f.Closed());
    analogReadValue(POSITION_SENS_PIN_3, 500 + 105);  // 2.1 cm
    f.RunWithGps(500, 0);
    assertTrue(f.Right());
}

test(ImplementPlanter, auto_noiseAroundTheSetpointDoesNotSwitchTheValves) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(500, 0);
    int opened = 0;
    for (int i = 0; i < 200; i++) {
        analogReadValue(POSITION_SENS_PIN_3, 500 + (i % 2 ? 80 : -80));
        f.RunWithGps(10, 0);
        if (!f.Closed()) opened++;
    }
    assertEqual(opened, 0);
}

test(ImplementPlanter, auto_startErrorIsASetting) {
    PlanterFixture f;
    f.settings.startErrorCm = 4;
    f.Switch(true);
    f.RunWithGps(500, 3);
    assertTrue(f.Closed());
    f.RunWithGps(6000, 4);
    assertTrue(f.Left());
}

test(ImplementPlanter, auto_neverAsksForMoreThanTheLimit) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(6000, 300);
    assertEqual(f.implement->GetSetpoint(), 6);
    f.DrawbarAt(6);
    f.RunWithGps(500, 300);
    assertTrue(f.Closed());
}

// The calibration points are not the end of the travel: the position goes on
// past them along the same line, on either side and with either sensor.
test(ImplementPlanter, positionGoesOnPastTheCalibrationPoints) {
    PlanterFixture f;
    f.settings.positionReadings[0] = 260;   // 40 per cm to the right
    f.settings.positionReadings[2] = 800;   // 50 per cm to the left
    analogReadValue(POSITION_SENS_PIN_3, 950);
    f.Run(500);
    assertEqual(f.implement->GetPosition(), 9);
    analogReadValue(POSITION_SENS_PIN_3, 140);
    f.Run(500);
    assertEqual(f.implement->GetPosition(), -9);

    f.settings.positionReadings[0] = 740;
    f.settings.positionReadings[2] = 200;
    analogReadValue(POSITION_SENS_PIN_3, 50);
    f.Run(500);
    assertEqual(f.implement->GetPosition(), 9);
    analogReadValue(POSITION_SENS_PIN_3, 860);
    f.Run(500);
    assertEqual(f.implement->GetPosition(), -9);
}

test(ImplementPlanter, auto_steersPastTheCalibrationPointsWhenAllowed) {
    PlanterFixture f;
    assertTrue(SettingsTable::Set(f.settings, PlanterSetting::MaxPosition, 9));
    f.Switch(true);
    f.RunWithGps(6000, 300);
    assertEqual(f.implement->GetSetpoint(), 9);
    f.DrawbarAt(7);
    f.RunWithGps(500, 300);
    assertTrue(f.Left());
    f.DrawbarAt(9);
    f.RunWithGps(500, 300);
    assertTrue(f.Closed());
    f.RunWithGps(12000, -300);
    assertEqual(f.implement->GetSetpoint(), -9);
    f.DrawbarAt(-7);
    f.RunWithGps(500, -300);
    assertTrue(f.Right());
    f.DrawbarAt(-9);
    f.RunWithGps(500, -300);
    assertTrue(f.Closed());
}

test(ImplementPlanter, offsetMovesTheSetpoint) {
    PlanterFixture f;
    f.settings.offsetCm = -3;
    f.Switch(true);
    f.RunWithGps(500, 0);
    assertEqual(f.implement->GetSetpoint(), -3);
    assertTrue(f.Right());
}

test(ImplementPlanter, manual_keysDriveTheValvesAtTheManualSpeed) {
    PlanterFixture f;
    f.Plus(true);
    f.Run(100);
    assertTrue(f.Left());
    assertEqual(f.Bypass(), 90);
    f.Plus(false);
    f.Run(20);
    assertTrue(f.Closed());
    f.Minus(true);
    f.Run(100);
    assertTrue(f.Right());
}

test(ImplementPlanter, manual_worksWithoutGpsOrCalibrationOrSensor) {
    PlanterFixture f;
    f.settings.positionCalibrated = false;
    analogReadValue(POSITION_SENS_PIN_3, 0);
    f.Plus(true);
    f.Run(200);
    assertTrue(f.ModeIs(ControlMode::Manual));
    assertTrue(f.Left());
}

test(ImplementPlanter, invertedHydraulics_swapTheValves) {
    PlanterFixture f;
    f.settings.invertHydraulics = true;
    f.Plus(true);
    f.Run(100);
    assertTrue(f.Right());
    f.Plus(false);
    f.Run(20);
    assertTrue(f.Closed());
}

test(ImplementPlanter, withoutPwm_theBypassIsFullyOnWhileAValveIsOpen) {
    PlanterFixture f;
    f.settings.pwmBypass = false;
    f.Plus(true);
    f.Run(100);
    assertEqual(f.Bypass(), 255);
    f.Plus(false);
    f.Run(20);
    assertEqual(f.Bypass(), 0);
}

test(ImplementPlanter, everyWriteReachesItsPin) {
    PlanterFixture f;
    f.Plus(true);
    f.Run(100);
    f.Plus(false);
    f.Minus(true);
    f.Run(100);
    f.Minus(false);
    f.settings.pwmBypass = false;
    f.Switch(true);
    f.RunWithGps(500, 5);
    f.RunWithGps(500, -5);
    f.Switch(false);
    f.Run(100);
    assertTrue(f.Closed());
    assertEqual(ignoredWrites(), 0);
    assertEqual(bothValvesOn(), 0);
}

test(ImplementPlanter, fallingSensorWorksTheSame) {
    PlanterFixture f;
    f.settings.positionReadings[0] = 800;
    f.settings.positionReadings[2] = 200;
    analogReadValue(POSITION_SENS_PIN_3, 300);
    f.Run(500);
    assertEqual(f.implement->GetPosition(), 4);
    analogReadValue(POSITION_SENS_PIN_3, 700);
    f.Run(500);
    assertEqual(f.implement->GetPosition(), -4);
}

test(ImplementPlanter, sensorAtItsVeryEnd_holds) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(500, 4);
    assertTrue(f.Left());
    analogReadValue(POSITION_SENS_PIN_3, 0);
    f.RunWithGps(300, 4);
    assertTrue(f.HoldIs(HoldReason::Sensor));
    assertTrue(f.Closed());
    analogReadValue(POSITION_SENS_PIN_3, 1023);
    f.RunWithGps(300, 4);
    assertTrue(f.HoldIs(HoldReason::Sensor));
}

test(ImplementPlanter, endStop_closesTheValveAndTheOtherWayFreesIt) {
    PlanterFixture f;
    f.Switch(true);
    f.RunWithGps(19000, 5);
    assertTrue(f.Left());
    f.RunWithGps(2000, 5);
    assertTrue(f.Closed());
    assertTrue(f.implement->AtEndStop());
    assertEqual(f.lcd.Row(3)[17], 'E');
    f.RunWithGps(10000, 5);
    assertTrue(f.Closed());
    f.RunWithGps(3000, -5);
    assertTrue(f.Right());
    f.RunWithGps(6000, 5);
    assertTrue(f.Left());
}

test(ImplementPlanter, endStop_aMovingDrawbarIsNotClosed) {
    PlanterFixture f;
    f.Plus(true);
    for (int cm = -6; cm <= 6; cm++) {
        f.DrawbarAt(cm);
        f.Run(5000);
        assertTrue(f.Left());
    }
}

test(ImplementPlanter, liftingThePlanter_startsTheNextRowFresh) {
    PlanterFixture f;
    f.settings.kd = 4;
    f.settings.maxPositionCm = 20;
    f.Switch(true);
    f.RunWithGps(10000, 3);
    assertMore(f.implement->GetSetpoint(), 4);
    f.InWork(false);
    f.RunWithGps(5000, 300);       // the headland
    f.InWork(true);
    f.RunWithGps(100, 0);
    assertTrue(f.ModeIs(ControlMode::Auto));
    assertEqual(f.implement->GetSetpoint(), 0);
}

test(ImplementPlanter, shortGpsLoss_goesOnFromWhereItWas) {
    PlanterFixture f;
    f.settings.kd = 4;
    f.settings.maxPositionCm = 20;
    f.Switch(true);
    f.RunWithGps(10000, 3);
    f.Run(2100);                   // the last fix counts for 2 s
    assertTrue(f.HoldIs(HoldReason::Gps));
    const int before = f.implement->GetSetpoint();
    assertMore(before, 6);
    f.Run(5000);
    assertTrue(f.HoldIs(HoldReason::Gps));
    assertTrue(f.Closed());
    f.RunWithGps(50, 3);
    assertTrue(f.ModeIs(ControlMode::Auto));
    assertNear(f.implement->GetSetpoint(), before, 1);
}

test(ImplementPlanter, plantingElement_openInputCountsAsDown) {
    PlanterFixture f;
    assertEqual(pinModeValue(PLANTINGELEMENT_PIN_3), INPUT_PULLUP);
}

test(ImplementPlanter, looseSensorWire_holdsAndDoesNotSteerOnIt) {
    // The wire is off for less time than the position filter needs to notice.
    const int offReadings[] = { 0, 1023 };
    for (int off : offReadings) {
        PlanterFixture f;
        f.Switch(true);
        f.RunWithGps(1000, 0);
        assertTrue(f.ModeIs(ControlMode::Auto));
        for (int i = 0; i < 50; i++) {
            analogReadValue(POSITION_SENS_PIN_3, off);
            f.RunWithGps(50, 0);
            assertTrue(f.HoldIs(HoldReason::Sensor));
            assertTrue(f.Closed());
            assertEqual(f.implement->GetPosition(), 0);   // the last good one
            analogReadValue(POSITION_SENS_PIN_3, 500);
            f.RunWithGps(50, 0);
            assertTrue(f.Closed());
        }
        assertTrue(f.HoldIs(HoldReason::Sensor));
        assertEqual(f.implement->GetPosition(), 0);
        f.RunWithGps(600, 0);          // good again for long enough
        assertTrue(f.ModeIs(ControlMode::Auto));
    }
}

test(ImplementPlanter, oneOddReadingHardlyMovesThePosition) {
    PlanterFixture f;
    f.DrawbarAt(4);
    f.Run(10);
    assertLess(f.implement->GetPosition(), 2);
}

test(ImplementPlanter, endStop_changingSidesStartsTheTimeAgain) {
    PlanterFixture f;
    f.settings.maxPositionCm = 20;
    f.Switch(true);
    f.DrawbarAt(5);
    f.RunWithGps(19500, 20);
    assertTrue(f.Left());
    f.RunWithGps(15000, -20);          // the drawbar needs a while to come loose
    assertTrue(f.Right());
}

test(ImplementPlanter, endStop_worksInManualToo) {
    PlanterFixture f;
    f.Plus(true);
    f.Run(19000);
    assertTrue(f.Left());
    f.Run(2000);
    assertTrue(f.Closed());
    assertEqual(f.lcd.Row(3), "XTE:      0   M  E! ");
    f.Plus(false);
    f.Minus(true);
    f.Run(100);
    assertTrue(f.Right());
}

test(ImplementPlanter, aContactThatBouncesDoesNotStartANewRow) {
    PlanterFixture f;
    f.settings.kd = 4;
    f.settings.maxPositionCm = 20;
    f.Switch(true);
    f.RunWithGps(10000, 3);
    const int before = f.implement->GetSetpoint();
    assertMore(before, 6);
    f.InWork(false);
    f.RunWithGps(10, 3);
    assertTrue(f.Closed());
    f.InWork(true);
    f.RunWithGps(10, 3);
    assertNear(f.implement->GetSetpoint(), before, 1);
    // Again and again: the short times do not add up to a new row.
    for (int i = 0; i < 6; i++) {
        f.Switch(false);
        f.RunWithGps(500, 3);
        f.Switch(true);
        f.RunWithGps(500, 3);
        assertMoreOrEqual(f.implement->GetSetpoint(), before);
    }
}

test(ImplementPlanter, aHoldOnEveryOtherFix_doesNotSpeedUpTheDrift) {
    PlanterFixture steady, stuttering;
    steady.settings.maxPositionCm = 100;
    stuttering.settings.maxPositionCm = 100;
    steady.settings.kd = 4;
    stuttering.settings.kd = 4;
    // Both planters share the pins and the clock; only the speed differs.
    digitalReadValue(MODE_PIN_3, true);
    for (int i = 0; i < 1000; i++) {
        millisValue(millis() + 10);
        steady.Gps(3);
        steady.cab->Update();
        stuttering.Gps(3);
        if ((i / 5) % 2) stuttering.guidance.SetSpeedKnots(0.0f);
        stuttering.cab->Update();
    }
    assertLessOrEqual(stuttering.implement->GetSetpoint(), steady.implement->GetSetpoint());
}
