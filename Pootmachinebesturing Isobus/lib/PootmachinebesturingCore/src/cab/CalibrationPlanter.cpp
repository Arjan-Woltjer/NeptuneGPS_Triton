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
#include "CalibrationPlanter.hpp"

#include "../config/LanguagePlanter.hpp"
#include "InterfaceGuidance.hpp"
#include "LcdNumber.hpp"

namespace triton
{

// The title and the text beside the value, in SettingsTable's order. No text:
// the value fills the row.
static const char* const kTitles[SettingsTable::kCount] = {
    L_CAL_KP, L_CAL_KI, L_CAL_KD, L_CAL_PWM_M, L_CAL_PWM_A, L_CAL_MARGIN, L_CAL_MAXPOS, L_CAL_OFFSET,
    L_CAL_BYPASS, L_CAL_SWAP, L_CAL_ELEMENT, L_CAL_BAUD, L_CAL_QUAL,
};
static const char* const kValueTexts[SettingsTable::kCount] = {
    L_CAL_KP_AD, L_CAL_KI_AD, L_CAL_KD_AD, L_CAL_PWM_M_AD, L_CAL_PWM_A_AD, L_CAL_MARGIN_AD, L_CAL_MAXPOS_AD, L_CAL_OFFSET_AD,
    nullptr, nullptr, nullptr, L_CAL_BAUD_AD, L_CAL_QUAL_AD,
};

bool CalibrationPlanter::Update() {
    // The tractor's stop button goes before everything. CabInterface shows
    // STOP and ends it; a draft of the console waits.
    if (cab->GetState().mode == ControlMode::Stop) {
        if (IsOpen() || holdsForSerial) {
            session->Cancel(SettingsOwner::Cab);
            close();
        }
        return false;
    }

    if (IsOpen()) {
        step();
        return IsOpen();
    }

    if (session->GetOwner() == SettingsOwner::Serial) {
        if (!holdsForSerial) {
            holdsForSerial = true;
            lcd->WriteBuffer(L_CAL_ON_USB, 0);
            lcd->WriteBuffer(L_CAL_ON_USB_2, 1);
            lcd->WriteBuffer(L_BLANK, 2);
            lcd->WriteBuffer(L_BLANK, 3);
        }
        implement->Update(ControlMode::Manual);
        implement->Adjust(ControlMode::Manual, 0);
        lcd->WriteScreen(1);
        return true;
    }
    if (holdsForSerial) {
        close();
        return false;
    }

    if (cab->GetButtons() == 2 && cab->GetState().mode != ControlMode::Auto && session->Begin(SettingsOwner::Cab)) {
        open();
        return true;
    }
    return false;
}

void CalibrationPlanter::open() {
    implement->Stop();
    key = 2;
    keyMs = millis();
    enter(kPosition);
}

void CalibrationPlanter::close() {
    implement->Stop();
    screen = kClosed;
    holdsForSerial = false;
    cab->Resume();
}

void CalibrationPlanter::step() {
    readKeys();
    implement->Update(ControlMode::Manual);

    int direction = 0;
    switch (phase) {
        case Phase::Release:
            if (pressed(0, kReleaseMs)) {
                phase = afterRelease;
            }
            break;
        case Phase::Ask:
            ask();
            break;
        case Phase::Edit:
            edit();
            break;
        case Phase::Point:
            direction = point();
            break;
        case Phase::Result:
            if (millis() - resultMs >= kResultMs) {
                enter(nextScreen);
            }
            break;
    }

    implement->Adjust(ControlMode::Manual, direction);
    if (IsOpen()) {
        lcd->WriteScreen(1);
    }
}

void CalibrationPlanter::readKeys() {
    const bool minus = digitalRead(LEFT_BUTTON_3) != 0;
    const bool plus = digitalRead(RIGHT_BUTTON_3) != 0;
    if (minus == plus) {
        bothSeen = plus;
    }
    // After both, the key that comes up last does not count.
    const int now = minus && plus ? 2 : bothSeen ? 0 : plus ? 1 : minus ? -1 : 0;
    if (now != key) {
        key = now;
        keyMs = millis();
        repeats = false;
    }
}

bool CalibrationPlanter::pressed(int which, unsigned long ms) const {
    return key == which && millis() - keyMs >= ms;
}

void CalibrationPlanter::enter(uint8_t next) {
    screen = next;
    if (screen > kFinish) {
        close();
        return;
    }
    lcd->WriteBuffer(screen == kPosition ? L_CAL_POS : screen == kFinish ? L_CAL_COMPLETE : kTitles[screen - kFirstSetting], 0);
    lcd->WriteBuffer(L_CAL_ACCEPT, 1);
    lcd->WriteBuffer(L_CAL_DECLINE, 2);
    lcd->WriteBuffer(L_BLANK, 3);
    waitForRelease(Phase::Ask);
}

void CalibrationPlanter::ask() {
    if (pressed(1, kPressMs)) {
        accept();
    }
    else if (pressed(-1, kPressMs)) {
        decline();
    }
}

void CalibrationPlanter::accept() {
    if (screen == kFinish) {
        session->Save(SettingsOwner::Cab);
        showResult(L_CAL_DDONE, L_CAL_SAVE, L_BLANK, kClosed);
        return;
    }
    lcd->WriteBuffer(L_CAL_ADJUST, 1);
    lcd->WriteBuffer(L_CAL_ENTER, 2);
    if (screen == kPosition) {
        pointIndex = 0;
        showPoint();
        waitForRelease(Phase::Point);
        return;
    }
    const char* text = kValueTexts[screen - kFirstSetting];
    lcd->WriteBuffer(text != nullptr ? text : L_BLANK, 3);
    showValue();
    waitForRelease(Phase::Edit);
}

void CalibrationPlanter::decline() {
    if (screen == kFinish) {
        session->Cancel(SettingsOwner::Cab);
        showResult(L_CAL_DECLINED, L_CAL_NOSAVE, L_BLANK, kClosed);
        return;
    }
    showResult(L_CAL_DECLINED, L_BLANK, L_BLANK, screen + 1);
}

void CalibrationPlanter::edit() {
    if (pressed(2, kPressMs)) {
        showResult(L_CAL_DONE, L_BLANK, nullptr, screen + 1);
        return;
    }
    if ((key == 1 || key == -1) && (repeats ? millis() - lastStepMs >= kRepeatMs : pressed(key, kPressMs))) {
        repeats = true;
        lastStepMs = millis();
        session->Set(SettingsOwner::Cab, setting(), SettingsTable::Step(setting(), session->Get(setting()), key));
    }
    showValue();
}

// Returns the way the drawbar must move.
int CalibrationPlanter::point() {
    if (pressed(2, kStoreMs)) {
        storePoint();
        return 0;
    }
    const int direction = pressed(1, kPressMs) ? 1 : pressed(-1, kPressMs) ? -1 : 0;

    // The sensor and the end stop as on the main screen, else the key.
    char first = ' ';
    char second = ' ';
    if (!implement->PositionSensorOk()) {
        first = 'P';
        second = '!';
    }
    else if (implement->AtEndStop()) {
        first = 'E';
        second = '!';
    }
    else if (direction < 0) {
        first = '<';
    }
    else if (direction > 0) {
        second = '>';
    }
    lcd->WriteBuffer(first, 3, 18);
    lcd->WriteBuffer(second, 3, 19);
    return direction;
}

void CalibrationPlanter::storePoint() {
    bool usable = implement->PositionSensorOk();
    if (usable) {
        readings[pointIndex] = static_cast<int16_t>(implement->GetSensorReading());
        pointIndex++;
        if (pointIndex < PlanterSettings::kPointCount) {
            showPoint();
            waitForRelease(Phase::Point);
            return;
        }
        usable = session->SetPosition(SettingsOwner::Cab, readings);
    }
    if (usable) {
        showResult(L_CAL_DONE, L_BLANK, L_BLANK, screen + 1);
    }
    else {
        // A loose sensor, or three readings that make no position. Back to
        // the question, where - goes on; the text stays until a key is chosen.
        enter(kPosition);
        lcd->WriteBuffer(L_CAL_POS_BAD, 3);
    }
}

void CalibrationPlanter::showPoint() {
    static_assert(PlanterSettings::kCalibrationCm == 6, "the texts say 6 cm");
    static const char* const kPoints[PlanterSettings::kPointCount] = { L_CAL_POS_RIGHT, L_CAL_POS_MIDDLE, L_CAL_POS_LEFT };
    lcd->WriteBuffer(kPoints[pointIndex], 3);
}

void CalibrationPlanter::showValue() {
    const int16_t value = session->Get(setting());
    switch (SettingsTable::Line(setting()).kind) {
        case SettingKind::Number:
        case SettingKind::RtkQuality:
            LcdWriteNumber(lcd, value, 3, 14, 3);
            break;
        case SettingKind::Hundredths:
            LcdWriteNumber(lcd, value, 3, 13, 4, 2);
            break;
        case SettingKind::Baudrate:
            LcdWriteNumber(lcd, InterfaceGuidance::BaudFromIndex(static_cast<uint8_t>(value)), 3, 14, 6);
            break;
        case SettingKind::YesNo:
            if (setting() == PlanterSetting::InvertPlantingElement) {
                // What the control would make of the sensor right now.
                lcd->WriteBuffer(implement->ElementInput() != (value != 0) ? L_CAL_IN_WORK : L_CAL_LIFTED, 3);
            }
            else {
                lcd->WriteBuffer(value != 0 ? L_CAL_ON : L_CAL_OFF, 3);
            }
            break;
    }
}

void CalibrationPlanter::waitForRelease(Phase next) {
    phase = Phase::Release;
    afterRelease = next;
}

// line3 nullptr: the row stays, with the value that was set.
void CalibrationPlanter::showResult(const char* line1, const char* line2, const char* line3, uint8_t next) {
    lcd->WriteBuffer(line1, 1);
    lcd->WriteBuffer(line2, 2);
    if (line3 != nullptr) {
        lcd->WriteBuffer(line3, 3);
    }
    phase = Phase::Result;
    resultMs = millis();
    nextScreen = next;
}

}  // namespace triton
