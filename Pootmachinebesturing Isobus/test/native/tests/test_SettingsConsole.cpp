/*
  test_SettingsConsole - the planter's settings over USB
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
#include <string>

#include <AUnit.h>
#include <string.h>

#include "PlanterFixture.hpp"
#include "config/LanguagePlanter.hpp"
#include "config/PlanterStorage.hpp"
#include "console/SettingsConsole.hpp"

using namespace triton;

namespace {

struct ConsoleOutput : public Stream {
    std::string text;
    size_t write(uint8_t c) override { text.push_back(static_cast<char>(c)); return 1; }
};

struct ConsoleFixture : PlanterFixture {
    ConsoleOutput   out;
    SettingsConsole console{ &out, &session, cab };

    // The answer to one line.
    std::string Type(const char* line) {
        out.text.clear();
        for (const char* c = line; *c != '\0'; c++) {
            console.Feed(*c, millis());
        }
        console.Feed('\n', millis());
        return out.text;
    }
    bool Answers(const char* line, const char* answer) { return Type(line).find(answer) != std::string::npos; }
    void RunConsole(unsigned long ms) {
        for (unsigned long t = 0; t < ms; t += 10) {
            Run(10);
            console.Update(millis());
        }
    }
};

}  // namespace

test(SettingsConsole, listPrintsEverySettingAsASetLine) {
    ConsoleFixture f;
    f.settings.kd = 1;
    const std::string expected =
        ":set kp 50\n:set ki 50\n:set kd 1\n:set pwmman 90\n:set pwmauto 70\n:set margin 2\n:set maxpos 6\n"
        ":set offset 0\n:set bypass 1\n:set valveinv 0\n:set workinv 0\n:set baud 5\n:set rtkq 4\n"
        ":set position 200 500 800\nOK\n";
    assertTrue(f.Type(":list") == expected);
    assertTrue(f.session.GetOwner() == SettingsOwner::None);
}

test(SettingsConsole, aListPastedIntoAnotherBoxCopiesThePlanter) {
    std::string listed;
    {
        ConsoleFixture from;
        from.settings.kp = 63;
        from.settings.offsetCm = -4;
        from.settings.invertHydraulics = true;
        listed = from.Type(":list");
    }
    ConsoleFixture to;
    to.settings = PlanterSettings();
    // The whole output, "OK" too. What the console does not take opens the
    // debug menu, and that would take the ":save".
    for (char c : listed) {
        assertTrue(to.console.Feed(c, 0));
    }
    assertTrue(to.out.text.find("ERR") == std::string::npos);
    assertFalse(to.settings.positionCalibrated);
    assertTrue(to.Answers(":save", "OK"));
    assertEqual(static_cast<int>(to.settings.kp), 63);
    assertEqual(static_cast<int>(to.settings.offsetCm), -4);
    assertTrue(to.settings.invertHydraulics);
    assertTrue(to.settings.positionCalibrated);
    assertTrue(to.Type(":list") == listed);
    PlanterSettings loaded;
    PlanterStorage::Load(loaded);
    assertEqual(static_cast<int>(loaded.kp), 63);
}

test(SettingsConsole, anUncalibratedPositionIsNotPrintedAsOne) {
    ConsoleFixture f;
    f.settings.positionCalibrated = false;
    const std::string listed = f.Type(":list");
    assertTrue(listed.find(":set position") == std::string::npos);
    assertTrue(listed.find("(position not calibrated)") != std::string::npos);
    // Pasted as it is, it gives no error.
    ConsoleFixture to;
    for (char c : listed) {
        to.console.Feed(c, 0);
    }
    assertTrue(to.out.text.find("ERR") == std::string::npos);
}

test(SettingsConsole, wrongLinesChangeNothingAndOpenNothing) {
    ConsoleFixture f;
    assertTrue(f.Type(":set kp 101") == "ERR:range\n");
    assertTrue(f.Type(":set kp") == "ERR:args\n");
    assertTrue(f.Type(":set kp 5 5") == "ERR:args\n");
    assertTrue(f.Type(":set kp 5x") == "ERR:args\n");
    assertTrue(f.Type(":set kp 99999999999") == "ERR:args\n");
    assertTrue(f.Type(":set") == "ERR:args\n");
    assertTrue(f.Type(":set speed 5") == "ERR:key\n");
    assertTrue(f.Type(":set position 1 2") == "ERR:args\n");
    assertTrue(f.Type(":set position 200 500 800 900") == "ERR:args\n");
    assertTrue(f.Type(":set position 500 500 500") == "ERR:range\n");
    assertTrue(f.Type(":set rtkq 3") == "ERR:range\n");
    assertTrue(f.Type(":get") == "ERR:args\n");
    assertTrue(f.Type(":get speed") == "ERR:key\n");
    assertTrue(f.Type(":") == "ERR:unknown\n");
    assertTrue(f.Type(":left") == "ERR:unknown\n");
    assertTrue(f.Type(":save") == "ERR:nodraft\n");
    assertTrue(f.Type(":set kp 60                                                    ") == "ERR:long\n");
    assertTrue(f.session.GetOwner() == SettingsOwner::None);
    assertEqual(EEPROM.changes, 0);
}

test(SettingsConsole, readsOnlyItsOwnLines) {
    ConsoleFixture f;
    assertFalse(f.console.Feed('1', 0));
    assertFalse(f.console.Feed('\n', 0));
    assertTrue(f.console.Feed(':', 0));
    for (char c : { 'G', 'E', 'T', ' ', ' ', 'K', 'P' }) {
        assertTrue(f.console.Feed(c, 0));
    }
    assertTrue(f.console.Feed('\r', 0));
    assertTrue(f.out.text == ":set kp 50\nOK\n");
    assertFalse(f.console.Feed('\n', 0));       // of a CR LF
    f.Type(":set kp 60");
    assertTrue(f.console.Feed('1', 0));
    f.Type(":cancel");
    assertFalse(f.console.Feed('1', 0));
}

test(SettingsConsole, aDraftHoldsTheControl) {
    ConsoleFixture f;
    assertTrue(f.Answers(":set kp 70", "I:draft open"));
    assertFalse(f.Answers(":set ki 30", "I:draft open"));
    f.Run(500);
    assertEqual(f.lcd.Row(0), L_CAL_ON_USB);
    assertEqual(static_cast<int>(f.settings.kp), 50);
    // The keys, the switch and both keys do nothing.
    f.Plus(true);
    f.Switch(true);
    f.RunWithGps(2000, 10);
    assertTrue(f.Closed());
    f.Minus(true);
    f.RunWithGps(2000, 10);
    assertFalse(f.calibration->IsOpen());
    f.Plus(false);
    f.Minus(false);
    f.Switch(false);

    assertTrue(f.Answers(":save", "I:saved"));
    f.Run(100);
    assertTrue(strncmp(f.lcd.Row(0), "Offset:", 7) == 0);
    assertEqual(static_cast<int>(f.settings.kp), 70);
    assertEqual(static_cast<int>(f.settings.ki), 30);
    f.Plus(true);
    f.Run(100);
    assertTrue(f.Left());
}

test(SettingsConsole, busyWhileItSteersOrWhileTheWizardIsOpen) {
    ConsoleFixture f;
    f.Switch(true);
    f.RunWithGps(200, 5);
    assertTrue(f.ModeIs(ControlMode::Auto));
    assertTrue(f.Answers(":set kp 70", "BUSY\n"));
    assertTrue(f.Answers(":get kp", ":set kp 50\n"));
    f.RunWithGps(200, 5);
    assertTrue(f.ModeIs(ControlMode::Auto));

    f.Switch(false);
    f.Run(100);
    f.Plus(true);
    f.Minus(true);
    f.Run(1100);
    assertTrue(f.calibration->IsOpen());
    assertTrue(f.Answers(":set kp 70", "BUSY\n"));
    assertTrue(f.Type(":save") == "BUSY\n");
    assertTrue(f.Type(":cancel") == "BUSY\n");
    assertTrue(f.calibration->IsOpen());
}

test(SettingsConsole, swappingTheValvesInOnePasteFreesTheEndStop) {
    ConsoleFixture f;
    f.DrawbarAt(-6);
    f.Plus(true);
    f.Run(21000);
    f.Plus(false);
    f.Run(100);
    f.Type(":set valveinv 1\n:save");
    f.Plus(true);
    f.Run(100);
    assertFalse(f.implement->AtEndStop());
    assertFalse(f.Closed());
}

test(SettingsConsole, busyWhileAKeyMovesTheDrawbar) {
    ConsoleFixture f;
    f.Plus(true);
    f.Run(100);
    assertTrue(f.Left());
    // Pasted together, within one loop pass.
    assertTrue(f.Answers(":set valveinv 1\n:save", "BUSY\n"));
    f.Run(100);
    assertTrue(f.Left());
    assertFalse(f.settings.invertHydraulics);
    f.Plus(false);
    f.Run(10);
    assertTrue(f.Answers(":set valveinv 1", "OK"));
}

test(SettingsConsole, cancelAndFiveIdleMinutesDropTheDraft) {
    ConsoleFixture f;
    f.Type(":set kp 70");
    assertTrue(f.Answers(":cancel", "OK"));
    assertTrue(f.Type(":cancel") == "OK\n");
    assertTrue(f.session.GetOwner() == SettingsOwner::None);

    f.Type(":set kp 70");
    f.RunConsole(SettingsConsole::kIdleTimeoutMs - 1000);
    assertTrue(f.session.GetOwner() == SettingsOwner::Serial);
    f.Type(":list");        // any command keeps it
    f.RunConsole(SettingsConsole::kIdleTimeoutMs - 1000);
    assertTrue(f.session.GetOwner() == SettingsOwner::Serial);
    f.out.text.clear();
    f.RunConsole(2000);
    assertTrue(f.session.GetOwner() == SettingsOwner::None);
    assertTrue(f.out.text.find("I:draft dropped") == 0);
    assertEqual(static_cast<int>(f.settings.kp), 50);
    assertEqual(EEPROM.changes, 0);
}

test(SettingsConsole, theStopButtonGoesBeforeADraft) {
    ConsoleFixture f;
    f.Type(":set kp 70");
    f.Run(100);
    f.cab->RequestStop();
    f.Run(100);
    assertTrue(strncmp(f.lcd.Row(3) + 14, "STOP", 4) == 0);
    f.Run(5000);
    // The stop has ended; the draft is still there.
    assertTrue(f.ModeIs(ControlMode::Manual));
    assertEqual(f.lcd.Row(0), L_CAL_ON_USB);
    f.Type(":save");
    f.Run(100);
    assertEqual(static_cast<int>(f.settings.kp), 70);
}

test(SettingsConsole, noCommandEverOpensAValve) {
    ConsoleFixture f;
    f.settings.positionReadings[0] = 700;   // what is there is far from the setpoint
    for (const char* line : { ":help", ":list", ":get position", ":set position 200 500 800", ":set pwmman 255",
                              ":set valveinv 1", ":save", ":set offset 20", ":save", ":cancel" }) {
        f.Type(line);
        assertTrue(f.Closed());
        f.Run(200);
        assertTrue(f.Closed());
    }
}
