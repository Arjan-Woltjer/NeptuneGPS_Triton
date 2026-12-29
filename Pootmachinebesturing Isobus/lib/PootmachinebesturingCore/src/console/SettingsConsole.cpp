/*
  SettingsConsole - the planter's settings over USB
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
#include "SettingsConsole.hpp"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

namespace triton
{

namespace {

const char kPositionKey[] = "position";

// The next word of text, cut off in place; text moves past it.
char* GNextWord(char*& text) {
    while (*text == ' ') {
        text++;
    }
    if (*text == '\0') {
        return nullptr;
    }
    char* word = text;
    while (*text != '\0' && *text != ' ') {
        text++;
    }
    if (*text == ' ') {
        *text++ = '\0';
    }
    return word;
}

// A whole decimal number and nothing after it.
bool GParseNumber(const char* text, int16_t& value) {
    if (text == nullptr) {
        return false;
    }
    char* end = nullptr;
    const long parsed = strtol(text, &end, 10);
    if (end == text || *end != '\0' || parsed < -32768L || parsed > 32767L) {
        return false;
    }
    value = static_cast<int16_t>(parsed);
    return true;
}

}  // namespace

bool SettingsConsole::Feed(char c, unsigned long nowMs) {
    if (!collecting) {
        if (c != ':') {
            // The "OK" in a pasted ":list" must not open the debug menu: that
            // would take the ":save" that follows.
            return session->GetOwner() == SettingsOwner::Serial;
        }
        collecting = true;
        tooLong = false;
        length = 0;
        return true;
    }
    if (c == '\r' || c == '\n') {
        collecting = false;
        line[length] = '\0';
        lastCommandMs = nowMs;
        if (tooLong) {
            out->println("ERR:long");
        }
        else {
            handleLine(line);
        }
    }
    else if (length < kMaxLine) {
        line[length++] = c;
    }
    else {
        tooLong = true;     // dropped whole at the line end, never cut
    }
    return true;
}

void SettingsConsole::Update(unsigned long nowMs) {
    if (session->GetOwner() == SettingsOwner::Serial && nowMs - lastCommandMs >= kIdleTimeoutMs) {
        session->Cancel(SettingsOwner::Serial);
        out->println("I:draft dropped after 5 minutes without a command; nothing was saved");
    }
}

void SettingsConsole::handleLine(char* text) {
    for (char* c = text; *c != '\0'; c++) {
        *c = static_cast<char>(tolower(static_cast<unsigned char>(*c)));
    }
    char* rest = text;
    const char* command = GNextWord(rest);
    if (command == nullptr) {
        out->println("ERR:unknown");
    }
    else if (strcmp(command, "help") == 0) {
        help();
    }
    else if (strcmp(command, "list") == 0) {
        list();
    }
    else if (strcmp(command, "get") == 0) {
        get(rest);
    }
    else if (strcmp(command, "set") == 0) {
        set(rest);
    }
    else if (strcmp(command, "save") == 0) {
        save();
    }
    else if (strcmp(command, "cancel") == 0) {
        cancel();
    }
    else {
        out->println("ERR:unknown");
    }
}

void SettingsConsole::help() {
    out->println("I:planter settings; every line starts with ':'");
    out->println("I: :list                      every setting as a :set line; paste them into another box, then :save");
    out->println("I: :get <key>                 one setting");
    out->println("I: :set <key> <value>         change a value; the planter does not steer until :save or :cancel");
    out->println("I: :set position <a> <b> <c>  the position sensor's readings at -6, 0 and +6 cm");
    out->println("I: :save                      use and store the changes");
    out->println("I: :cancel                    drop the changes");
    out->println("I:keys:");
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        const PlanterSettingLine& setting = SettingsTable::Line(static_cast<PlanterSetting>(i));
        out->print("I: ");
        out->print(setting.key);
        out->print(' ');
        out->print(static_cast<int>(setting.lowest));
        out->print(setting.kind == SettingKind::RtkQuality ? " or " : "..");
        out->print(static_cast<int>(setting.highest));
        out->println(setting.kind == SettingKind::Hundredths ? " (hundredths)" : "");
    }
    out->println("OK");
}

void SettingsConsole::list() {
    for (uint8_t i = 0; i < SettingsTable::kCount; i++) {
        print(SettingsTable::Line(static_cast<PlanterSetting>(i)));
    }
    printPosition();
    out->println("OK");
}

void SettingsConsole::print(const PlanterSettingLine& setting) {
    out->print(":set ");
    out->print(setting.key);
    out->print(' ');
    out->println(static_cast<int>(session->Get(setting.id)));
}

void SettingsConsole::printPosition() {
    const PlanterSettings& settings = session->Current();
    if (!settings.positionCalibrated) {
        // Not as a ":set" line: the defaults are not a calibration. And
        // without a ':', which would be a command when it is pasted.
        out->println("(position not calibrated)");
        return;
    }
    out->print(":set ");
    out->print(kPositionKey);
    for (int16_t reading : settings.positionReadings) {
        out->print(' ');
        out->print(static_cast<int>(reading));
    }
    out->println();
}

void SettingsConsole::get(char* rest) {
    const char* key = GNextWord(rest);
    if (key == nullptr || GNextWord(rest) != nullptr) {
        out->println("ERR:args");
        return;
    }
    if (strcmp(key, kPositionKey) == 0) {
        printPosition();
    }
    else if (const PlanterSettingLine* setting = SettingsTable::Find(key)) {
        print(*setting);
    }
    else {
        out->println("ERR:key");
        return;
    }
    out->println("OK");
}

// A draft is only opened for a line that is right, so a typing error never
// stops the steering.
void SettingsConsole::set(char* rest) {
    const char* key = GNextWord(rest);
    if (key == nullptr) {
        out->println("ERR:args");
        return;
    }
    const bool isPosition = strcmp(key, kPositionKey) == 0;
    const PlanterSettingLine* setting = isPosition ? nullptr : SettingsTable::Find(key);
    if (!isPosition && setting == nullptr) {
        out->println("ERR:key");
        return;
    }

    int16_t values[PlanterSettings::kPointCount] = {};
    const uint8_t count = isPosition ? PlanterSettings::kPointCount : 1;
    for (uint8_t i = 0; i < count; i++) {
        if (!GParseNumber(GNextWord(rest), values[i])) {
            out->println("ERR:args");
            return;
        }
    }
    if (GNextWord(rest) != nullptr) {
        out->println("ERR:args");
        return;
    }
    if (isPosition ? !PlanterSettings::IsUsable(values) : !SettingsTable::IsValid(setting->id, values[0])) {
        out->println("ERR:range");
        return;
    }
    if (!openDraft()) {
        return;
    }
    if (isPosition) {
        session->SetPosition(SettingsOwner::Serial, values);
    }
    else {
        session->Set(SettingsOwner::Serial, setting->id, values[0]);
    }
    out->println("OK");
}

bool SettingsConsole::openDraft() {
    if (session->GetOwner() == SettingsOwner::Serial) {
        return true;
    }
    if (session->GetOwner() == SettingsOwner::Cab) {
        out->println("I:the calibration is open on the LCD");
        out->println("BUSY");
        return false;
    }
    if (cab->GetState().mode == ControlMode::Auto || cab->GetButtons() != 0) {
        out->println("I:not while it steers or a key is pressed; switch off first");
        out->println("BUSY");
        return false;
    }
    session->Begin(SettingsOwner::Serial);
    out->println("I:draft open; the planter does not steer until :save or :cancel");
    return true;
}

void SettingsConsole::save() {
    if (session->Save(SettingsOwner::Serial)) {
        out->println("I:saved");
        out->println("OK");
    }
    else {
        out->println(session->GetOwner() == SettingsOwner::None ? "ERR:nodraft" : "BUSY");
    }
}

void SettingsConsole::cancel() {
    if (session->GetOwner() == SettingsOwner::Cab) {
        out->println("BUSY");
        return;
    }
    if (session->GetOwner() == SettingsOwner::Serial) {
        session->Cancel(SettingsOwner::Serial);
        out->println("I:draft dropped; nothing was saved");
    }
    out->println("OK");
}

}  // namespace triton
