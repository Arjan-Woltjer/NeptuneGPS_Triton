/*
  SettingsSession - changing the settings, one front end at a time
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

#include "PlanterSettings.hpp"
#include "SettingsTable.hpp"

namespace triton
{

// Who is changing the settings.
enum class SettingsOwner : uint8_t {
    None,
    Cab,
    Serial,
};

// The cab wizard and the serial console change a draft. Nothing reaches the
// control or EEPROM before Save(). While one of them has the draft open the
// other one cannot open it.
class SettingsSession {
public:
    explicit SettingsSession(PlanterSettings* settings) : settings(settings) {}

    // Starts a draft of the settings in use. False while another owner has
    // one; true, keeping the draft, when who already has it.
    bool Begin(SettingsOwner who);
    SettingsOwner GetOwner() const { return owner; }

    // The draft while there is one, else the settings in use.
    const PlanterSettings& Current() const { return owner != SettingsOwner::None ? draft : *settings; }
    int16_t Get(PlanterSetting id) const   { return SettingsTable::Get(Current(), id); }

    // False, changing nothing, when who has no draft or the value is out of
    // range.
    bool Set(SettingsOwner who, PlanterSetting id, int16_t value);
    // The same for the three readings of the position sensor.
    bool SetPosition(SettingsOwner who, const int16_t* readings);

    // Puts the draft in use, stores it and closes it.
    bool Save(SettingsOwner who);
    // Closes the draft; nothing changes.
    void Cancel(SettingsOwner who);

private:
    PlanterSettings* settings;
    PlanterSettings  draft;
    SettingsOwner    owner = SettingsOwner::None;

    bool holds(SettingsOwner who) const { return who != SettingsOwner::None && who == owner; }
};

}  // namespace triton
