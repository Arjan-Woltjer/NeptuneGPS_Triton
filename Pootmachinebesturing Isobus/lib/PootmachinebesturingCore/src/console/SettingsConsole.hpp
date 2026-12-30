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
#pragma once

#include <Arduino.h>

#include "../cab/CabInterface.hpp"
#include "../config/SettingsSession.hpp"

namespace triton
{

// The same commands as the plough's console (Ploegbesturing Isobus,
// Documentation/SERIAL_CONSOLE.md): a line that starts with ':'. ":list"
// prints every setting as a ":set" line, so pasting them into another box and
// ":save" copies a planter.
//
//   :help, :list, :get <key>
//   :set <key> <value>           changes a value in a draft
//   :set position <a> <b> <c>    the position sensor at -6, 0 and +6 cm
//   :save, :cancel
//
// Every command is answered with OK, BUSY or ERR:<reason>. It never moves the
// valves (owner's rule); while its draft is open the control does not steer,
// and it cannot open one in Auto or while a key moves the drawbar. A draft without a command for
// kIdleTimeoutMs is dropped.
class SettingsConsole {
public:
    static constexpr unsigned long kIdleTimeoutMs = 5UL * 60UL * 1000UL;
    static constexpr uint8_t kMaxLine = 48;     // after the ':'

    SettingsConsole(Stream* out, SettingsSession* session, const CabInterface* cab)
        : out(out), session(session), cab(cab) {}

    // One byte from the port. False when it is not the console's: outside a
    // ':' line, unless its draft is open.
    bool Feed(char c, unsigned long nowMs);

    // Every loop pass: drops a forgotten draft.
    void Update(unsigned long nowMs);

private:
    void handleLine(char* text);
    void help();
    void list();
    void print(const PlanterSettingLine& setting);
    void printPosition();
    void get(char* rest);
    void set(char* rest);
    void save();
    void cancel();
    // True when the draft is open; else it has answered BUSY.
    bool openDraft();

    Stream*             out;
    SettingsSession*    session;
    const CabInterface* cab;

    char          line[kMaxLine + 1] = {};
    uint8_t       length = 0;
    bool          collecting = false;
    bool          tooLong = false;
    unsigned long lastCommandMs = 0;
};

}  // namespace triton
