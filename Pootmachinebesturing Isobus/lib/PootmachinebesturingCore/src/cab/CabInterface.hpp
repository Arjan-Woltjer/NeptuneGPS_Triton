/*
  CabInterface - the planter control box: buttons, switch and LCD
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

#include "../config/ConfigCabInterface.hpp"
#include "../config/PlanterSettings.hpp"
#include "../implement/ImplementPlanter.hpp"
#include "../state/ControlState.hpp"
#include "ButtonPair.hpp"
#include "GuidanceSource.hpp"
#include "InterfaceI2CLCD.hpp"

namespace triton
{

class CabInterface {
public:
    // The offset key: a press counts after kOffsetPressMs, so that pressing
    // both keys for the calibration does not change it, and then repeats.
    static constexpr unsigned long kOffsetPressMs = 100;
    static constexpr unsigned long kOffsetRepeatMs = 500;

    // An offset changed with the keys is stored once it stands this long.
    static constexpr unsigned long kOffsetSaveMs = 5000;

    // How long the tractor's stop message must stay away before the stop can
    // be left; tractors send it every second.
    static constexpr unsigned long kStopGoneMs = 3000;
    // And how long the switch must be off with no key pressed, without a
    // break, so that a contact that bounces does not end the stop.
    static constexpr unsigned long kStopReleaseMs = 500;

    CabInterface(InterfaceI2CLCD* lcd, ImplementPlanter* implement, GuidanceSource* guidance, PlanterSettings* settings);

    // One loop pass: buttons, mode, valves, one character of the LCD.
    void Update();

    // The whole LCD at once.
    void DrawScreen();

    // Takes the LCD and the keys back after a calibration. A key that is
    // still held does nothing until it is released.
    void Resume();

    // The tractor's ISOBUS stop button (All Implement Stop). The valves close
    // at once and stay closed until the switch is off, no button is pressed
    // and the message has stayed away (owner's rule, NeptuneGPS_Triton#321).
    void RequestStop();

    ControlState GetState() const { return state; }

    // 2 when both buttons are held: CalibrationPlanter opens.
    int GetButtons() const { return buttons; }

private:
    ControlState nextState();
    bool stopEnds(bool switchOn);
    void readButtons();
    void changeOffset();
    void saveOffset();
    void drawLabels();
    void updateValues();

    InterfaceI2CLCD*  lcd;
    ImplementPlanter* implement;
    GuidanceSource*   guidance;
    PlanterSettings*  settings;

    ControlState state;
    ButtonPair   buttonPair;
    int          buttons = 0;       // -1 the - key, 1 the + key, 2 both held
    bool         anyPressed = false;
    bool         bothPressed = false;
    bool         waitForRelease = false;

    int           offsetKey = 0;    // the key the offset timer runs for
    bool          offsetRepeats = false;
    unsigned long offsetKeyMs = 0;
    int8_t        lastOffset;           // since lastOffsetMs
    unsigned long lastOffsetMs = 0;
    bool          offsetPending = false;    // to be stored

    bool          stopLatched = false;
    unsigned long lastStopMs = 0;
    unsigned long notReleasedMs = 0;    // the switch was last on, or a key last pressed
};

}  // namespace triton
