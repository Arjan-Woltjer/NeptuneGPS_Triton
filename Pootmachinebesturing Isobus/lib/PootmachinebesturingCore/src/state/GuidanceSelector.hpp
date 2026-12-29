/*
  GuidanceSelector - which guidance source the planter steers on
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

#include "GuidanceSource.hpp"
#include "SteerGates.hpp"

namespace triton
{

// The receiver on the UART and the CAN bus each feed their own
// GuidanceSource; the control reads one of them whole. The UART wins while it
// has a fresh cross-track error. Two sources may count the error from another
// line or with the other sign, so the choice is only changed in Manual: when
// the source in use goes quiet in Auto, the control holds.
class GuidanceSelector {
public:
    // Copies the chosen source into out, which keeps its own RTK quality
    // setting. mayChange: the control is in Manual.
    void Update(GuidanceSource& out, GuidanceSource& uart, GuidanceSource& can, bool mayChange, unsigned long nowMs) {
        if (chosen == nullptr || mayChange) {
            if (SteerFresh(uart.GetXteTimestamp(), nowMs)) {
                chosen = &uart;
            }
            else if (SteerFresh(can.GetXteTimestamp(), nowMs)) {
                chosen = &can;
            }
        }
        const byte rtkQuality = out.GetRtkQuality();
        out = chosen != nullptr ? *chosen : uart;
        out.SetRtkQuality(rtkQuality);
    }

    bool UsesCan(const GuidanceSource& can) const { return chosen == &can; }

private:
    GuidanceSource* chosen = nullptr;
};

}  // namespace triton
