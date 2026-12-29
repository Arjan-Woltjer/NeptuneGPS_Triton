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
#include "CabInterface.hpp"

#include "../config/LanguagePlanter.hpp"
#include "../config/PlanterStorage.hpp"
#include "../state/SteerGates.hpp"
#include "LcdNumber.hpp"

namespace triton
{

CabInterface::CabInterface(InterfaceI2CLCD* lcd, ImplementPlanter* implement, GuidanceSource* guidance,
                           PlanterSettings* settings)
    : lcd(lcd), implement(implement), guidance(guidance), settings(settings), lastOffset(settings->offsetCm) {
    pinMode(LEFT_BUTTON_3, INPUT);
    pinMode(RIGHT_BUTTON_3, INPUT);
    pinMode(MODE_PIN_3, INPUT);
    buttonPair.Begin(millis());
}

void CabInterface::Update() {
    readButtons();

    // In Auto the keys change the offset, otherwise they move the drawbar. A
    // key that is held while that changes does nothing until it is released.
    const bool wasAuto = state.mode == ControlMode::Auto;
    state = nextState();
    if (anyPressed && wasAuto != (state.mode == ControlMode::Auto)) {
        waitForRelease = true;
    }
    if (bothPressed && state.mode == ControlMode::Auto) {
        // Meant for the calibration, which does not open in Auto. The key
        // that comes up last must not change the offset.
        waitForRelease = true;
    }
    if (!anyPressed) {
        waitForRelease = false;
    }
    if (waitForRelease) {
        buttons = 0;
    }
    changeOffset();
    saveOffset();

    implement->Update(state.mode);
    implement->Adjust(state.mode, buttons);

    updateValues();
    lcd->WriteScreen(1);
}

void CabInterface::RequestStop() {
    stopLatched = true;
    lastStopMs = millis();
    notReleasedMs = lastStopMs;
    state.mode = ControlMode::Stop;
    implement->Stop();
}

ControlState CabInterface::nextState() {
    const bool switchOn = digitalRead(MODE_PIN_3) != 0;
    ControlState next;
    guidance->SetRtkQuality(settings->rtkQuality);
    next.hold = SteerHoldReason(*guidance, settings->positionCalibrated, implement->PositionSensorOk(), millis());

    if (stopLatched && stopEnds(switchOn)) {
        stopLatched = false;
    }

    if (stopLatched) {
        next.mode = ControlMode::Stop;
    }
    else if (!switchOn || !implement->InWork()) {
        next.mode = ControlMode::Manual;
    }
    else if (next.hold != HoldReason::None) {
        next.mode = ControlMode::Hold;
    }
    else {
        next.mode = ControlMode::Auto;
    }
    return next;
}

bool CabInterface::stopEnds(bool switchOn) {
    if (switchOn || anyPressed) {
        notReleasedMs = millis();
    }
    return millis() - notReleasedMs >= kStopReleaseMs && millis() - lastStopMs > kStopGoneMs;
}

void CabInterface::readButtons() {
    const bool minus = digitalRead(LEFT_BUTTON_3) != 0;
    const bool plus = digitalRead(RIGHT_BUTTON_3) != 0;
    anyPressed = minus || plus;
    bothPressed = minus && plus;
    if (!bothPressed) {
        // Check() lets the time for both keys run on under one held key; the
        // calibration would open as soon as the other one is touched.
        buttonPair.Begin(millis());
    }
    buttons = buttonPair.Check(minus, plus, 255, 0, millis());
}

void CabInterface::changeOffset() {
    const int key = state.mode == ControlMode::Auto && (buttons == 1 || buttons == -1) ? buttons : 0;
    if (key != offsetKey) {
        offsetKey = key;
        offsetRepeats = false;
        offsetKeyMs = millis();
        return;
    }
    if (key == 0 || millis() - offsetKeyMs < (offsetRepeats ? kOffsetRepeatMs : kOffsetPressMs)) {
        return;
    }
    offsetRepeats = true;
    offsetKeyMs = millis();
    const int offset = settings->offsetCm + key;
    if (offset >= -PlanterSettings::kMaxOffsetCm && offset <= PlanterSettings::kMaxOffsetCm) {
        settings->offsetCm = static_cast<int8_t>(offset);
    }
}

// Not at once: a held key would store every centimetre it passes.
void CabInterface::saveOffset() {
    if (settings->offsetCm != lastOffset) {
        lastOffset = settings->offsetCm;
        lastOffsetMs = millis();
        offsetPending = true;
    }
    if (offsetPending && millis() - lastOffsetMs >= kOffsetSaveMs) {
        offsetPending = false;
        PlanterStorage::SaveOffset(lastOffset);
    }
}

void CabInterface::DrawScreen() {
    drawLabels();
    updateValues();
    lcd->WriteScreen(-1);
}

void CabInterface::Resume() {
    waitForRelease = true;
    drawLabels();
    updateValues();
}

void CabInterface::drawLabels() {
    lcd->WriteBuffer(L_OFFSET, 0);
    lcd->WriteBuffer(L_A_POS, 1);
    lcd->WriteBuffer(L_SETPOINT, 2);
    lcd->WriteBuffer(L_XTE, 3);
}

void CabInterface::updateValues() {
    LcdWriteNumber(lcd, settings->offsetCm, 0, 16, 4);
    LcdWriteNumber(lcd, implement->GetPosition(), 1, 16, 4);
    LcdWriteNumber(lcd, implement->GetSetpoint(), 2, 16, 4);
    LcdWriteNumber(lcd, implement->GetXte(), 3, 5, 6);

    // The mode in columns 14 to 18, as the 2023 screen had it.
    char text[6] = "     ";
    switch (state.mode) {
        case ControlMode::Auto:
            text[0] = 'A';
            break;
        case ControlMode::Hold:
            text[0] = 'H';
            switch (state.hold) {
                case HoldReason::Calibration: text[3] = 'C'; break;
                case HoldReason::Sensor:      text[3] = 'P'; break;
                case HoldReason::Quality:     text[3] = 'Q'; break;
                case HoldReason::Speed:       text[3] = 'S'; break;
                default:                      text[3] = 'G'; break;
            }
            text[4] = '!';
            break;
        case ControlMode::Manual:
            text[0] = 'M';
            // Which button is pressed, as in 2023; the left one is the - key.
            if (buttons == -1) {
                text[3] = '<';
            }
            else if (buttons == 1) {
                text[4] = '>';
            }
            break;
        case ControlMode::Stop:
            text[0] = 'S';
            text[1] = 'T';
            text[2] = 'O';
            text[3] = 'P';
            break;
    }
    if (implement->AtEndStop()) {
        text[3] = 'E';
        text[4] = '!';
    }
    for (uint8_t i = 0; i < 5; i++) {
        lcd->WriteBuffer(text[i], 3, 14 + i);
    }
}

}  // namespace triton
