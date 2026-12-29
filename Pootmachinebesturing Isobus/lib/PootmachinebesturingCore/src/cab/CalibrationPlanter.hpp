/*
  CalibrationPlanter - the calibration wizard on the cab's LCD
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
#pragma once

#include "../config/PlanterSettings.hpp"
#include "../config/SettingsSession.hpp"
#include "../implement/ImplementPlanter.hpp"
#include "CabInterface.hpp"
#include "InterfaceI2CLCD.hpp"

namespace triton
{

// Holding both keys for a second opens it, in Manual and Hold; not in Auto,
// where that would stop the steering. The screens and keys are the 2023
// wizard's: on each, + changes the item and - goes on to the next; while
// changing, + and - set the value and both keys finish it. The last screen
// saves everything (+) or drops it (-).
//
// It runs one step per loop pass, so the receiver and the CAN bus go on.
// While it is open the control does not steer; the only movement is the
// drawbar under the keys, in the position calibration. The tractor's stop
// button closes it without saving.
class CalibrationPlanter {
public:
    // How long a key must be down before it counts, so that pressing two keys
    // is not first seen as one; and how fast a held key repeats.
    static constexpr unsigned long kPressMs = 100;
    static constexpr unsigned long kRepeatMs = 250;
    // Both keys this long store a point of the position calibration: the
    // drawbar has come to rest and the reading has settled.
    static constexpr unsigned long kStoreMs = 500;
    // And how long both must be up before a new press counts.
    static constexpr unsigned long kReleaseMs = 50;
    // How long a result stays on the screen.
    static constexpr unsigned long kResultMs = 1000;

    CalibrationPlanter(InterfaceI2CLCD* lcd, ImplementPlanter* implement, CabInterface* cab, SettingsSession* session)
        : lcd(lcd), implement(implement), cab(cab), session(session) {}

    // One loop pass. True while this wizard or the serial console's draft has
    // the control; CabInterface::Update() must not run then.
    bool Update();

    bool IsOpen() const { return screen != kClosed; }

private:
    // The screens: the position, one per line of SettingsTable, the end.
    static constexpr uint8_t kPosition = 0;
    static constexpr uint8_t kFirstSetting = 1;
    static constexpr uint8_t kFinish = kFirstSetting + SettingsTable::kCount;
    static constexpr uint8_t kClosed = 0xFF;

    enum class Phase : uint8_t {
        Release,    // waits for both keys up, then goes to afterRelease
        Ask,        // + changes this item, - goes on
        Edit,       // + and - set the value, both finish
        Point,      // + and - move the drawbar, both store the reading
        Result,     // the result stays on the screen
    };

    void open();
    void close();
    void step();
    void readKeys();
    bool pressed(int which, unsigned long ms) const;

    void enter(uint8_t next);
    void ask();
    void accept();
    void decline();
    void edit();
    int  point();
    void storePoint();
    void showPoint();
    void showValue();
    void waitForRelease(Phase next);
    void showResult(const char* line1, const char* line2, const char* line3, uint8_t next);

    PlanterSetting setting() const { return static_cast<PlanterSetting>(screen - kFirstSetting); }

    InterfaceI2CLCD*  lcd;
    ImplementPlanter* implement;
    CabInterface*     cab;
    SettingsSession*  session;

    bool          holdsForSerial = false;
    uint8_t       screen = kClosed;
    uint8_t       nextScreen = kClosed;     // after the result
    Phase         phase = Phase::Release;
    Phase         afterRelease = Phase::Ask;
    unsigned long resultMs = 0;

    // After both keys, the one that comes up last: no key, but not up either.
    static constexpr int kLastOfBoth = 3;
    int           key = 0;                  // -1 the - key, 1 the + key, 2 both
    bool          bothSeen = false;         // since the keys were last up
    unsigned long keyMs = 0;                // since when
    bool          repeats = false;
    unsigned long lastStepMs = 0;

    uint8_t       pointIndex = 0;
    int16_t       readings[PlanterSettings::kPointCount] = {};
};

}  // namespace triton
