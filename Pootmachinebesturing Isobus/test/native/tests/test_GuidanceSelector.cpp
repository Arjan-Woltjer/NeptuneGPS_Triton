/*
  test_GuidanceSelector - the receiver on the UART or the CAN bus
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
#include <Arduino.h>

#include "state/GuidanceSelector.hpp"

using namespace triton;

test(GuidanceSelector, theUartWinsInManual) {
    resetArduinoStub();
    GuidanceSource out, uart, can;
    GuidanceSelector selector;
    can.SetXte(-7);
    selector.Update(out, uart, can, true, millis());
    assertEqual(out.GetXte(), -7);
    assertTrue(selector.UsesCan(can));
    uart.SetXte(3);
    selector.Update(out, uart, can, true, millis());
    assertEqual(out.GetXte(), 3);
    assertFalse(selector.UsesCan(can));
}

test(GuidanceSelector, neverChangesWhileSteering) {
    resetArduinoStub();
    GuidanceSource out, uart, can;
    GuidanceSelector selector;
    uart.SetXte(3);
    selector.Update(out, uart, can, true, millis());
    const unsigned long lastUart = millis();
    millisValue(millis() + 5000);
    can.SetXte(-7);
    selector.Update(out, uart, can, false, millis());
    assertEqual(out.GetXte(), 3);
    assertEqual(out.GetXteTimestamp(), lastUart);   // old, so the control holds
    selector.Update(out, uart, can, true, millis());
    assertEqual(out.GetXte(), -7);
}

test(GuidanceSelector, takesTheFirstSourceWithTheSwitchAlreadyOn) {
    resetArduinoStub();
    GuidanceSource out, uart, can;
    GuidanceSelector selector;
    selector.Update(out, uart, can, false, millis());
    assertEqual(out.GetXteTimestamp(), 0UL);
    uart.SetXte(3);
    selector.Update(out, uart, can, false, millis());
    assertEqual(out.GetXte(), 3);
}

test(GuidanceSelector, keepsTheRtkQualitySetting) {
    resetArduinoStub();
    GuidanceSource out, uart, can;
    GuidanceSelector selector;
    out.SetRtkQuality(2);
    uart.SetXte(3, 2);
    selector.Update(out, uart, can, true, millis());
    assertTrue(out.IsRtkQuality());
}
