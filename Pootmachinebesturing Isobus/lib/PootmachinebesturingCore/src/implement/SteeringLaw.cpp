/*
  SteeringLaw - from cross-track error to a drawbar position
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
#include "SteeringLaw.hpp"

namespace triton
{

static float GLimit(float value, float limit) {
    if (value > limit) return limit;
    if (value < -limit) return -limit;
    return value;
}

void SteeringLaw::Restart() {
    next = 0;
    count = 0;
    sum = 0;
    drift = 0.0f;
    running = false;
}

float SteeringLaw::Follow(int errorCm, float speedMs, const PlanterSettings& settings, unsigned long nowMs) {
    if (errorCm > kMaxErrorCm) {
        errorCm = kMaxErrorCm;
    }
    else if (errorCm < -kMaxErrorCm) {
        errorCm = -kMaxErrorCm;
    }

    if (!running) {
        running = true;
        lastStepMs = nowMs;
        step(errorCm, speedMs, settings);
    }
    else if (nowMs - lastStepMs >= kStepMs) {
        // One step a pass, however late: a loop that was held up does not
        // make up for it.
        lastStepMs = nowMs - lastStepMs < 2 * kStepMs ? lastStepMs + kStepMs : nowMs;
        step(errorCm, speedMs, settings);
    }

    return GLimit(unlimited(errorCm, settings), settings.maxPositionCm);
}

float SteeringLaw::unlimited(int errorCm, const PlanterSettings& settings) const {
    const float average = count > 0 ? static_cast<float>(sum) / count : 0.0f;
    return errorCm * settings.kp / 100.0f + average * settings.ki / 100.0f + drift;
}

void SteeringLaw::step(int errorCm, float speedMs, const PlanterSettings& settings) {
    // D sums the previous error, as the 2023 code did.
    if (count > 0 && speedMs > 0.0f) {
        const int16_t previous = history[next == 0 ? kSamples - 1 : next - 1];
        const float growth = previous * (settings.kd / 100.0f) * speedMs;
        const float wanted = unlimited(errorCm, settings);
        const bool  heldBack = (wanted > settings.maxPositionCm && growth > 0.0f) ||
                               (wanted < -settings.maxPositionCm && growth < 0.0f);
        if (!heldBack) {
            drift = GLimit(drift + growth, kMaxDriftCm);
        }
    }

    if (count == kSamples) {
        sum -= history[next];
    }
    else {
        count++;
    }
    history[next] = static_cast<int16_t>(errorCm);
    sum += errorCm;
    next = next + 1 == kSamples ? 0 : next + 1;
}

}  // namespace triton
