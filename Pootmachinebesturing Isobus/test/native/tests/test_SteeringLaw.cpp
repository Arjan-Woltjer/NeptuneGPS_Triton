/*
  test_SteeringLaw - the 2023 control law on its own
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

#include "implement/SteeringLaw.hpp"

using namespace triton;

namespace
{

// The 2023 firmware's setSetpoint(), as it was, without its reads and
// writes of the hardware. One change: its first call read xte_hist[-1].
class Law2023 {
public:
    short KP = 50, KI = 50, KD = 1;
    float lastD = 0;
    short Step(short _xte_cor, short speed) {
        short _previous_hist_count = hist_count - 1;
        if (hist_count >= hist_time) {
            hist_count = 0;
            _previous_hist_count = hist_time - 1;
        }
        if (_previous_hist_count < 0) _previous_hist_count = hist_time - 1;
        xte_sum = xte_sum - xte_hist[hist_count] + _xte_cor;
        short _xte_avg = xte_sum / hist_time;
        short _dxte = _xte_cor - xte_hist[_previous_hist_count];
        short _dxte_calc = _xte_cor;
        short _D_factor = _dxte - _dxte_calc;
        xte_hist[hist_count] = _xte_cor;
        float P = float(_xte_cor) * KP / 100.0f;
        float I = float(_xte_avg) * KI / 100.0f;
        D = D - (float(_D_factor) * KD / 100.0f) * speed;
        if (D > 15) D = 15;
        else if (D < -15) D = -15;
        lastD = D;
        hist_count++;
        return static_cast<short>(P + I + D);
    }
private:
    short xte_hist[50] = {};
    short xte_sum = 0;
    unsigned char hist_count = 0, hist_time = 25;
    float D = 0;
};

PlanterSettings wideSettings() {
    PlanterSettings settings;
    settings.maxPositionCm = 100;
    return settings;
}

float gap(float a, float b) { return a > b ? a - b : b - a; }

// A row that drifts and swings, in whole cm.
int rowError(int step) {
    static const int swing[] = { 0, 2, 5, 8, 9, 7, 3, -1, -4, -6, -8, -5, -2 };
    return swing[step % 13] + (step / 40) % 3;
}

}  // namespace

test(SteeringLaw, sameAs2023_atFiveHertzAndWholeMetresPerSecond) {
    PlanterSettings settings = wideSettings();
    SteeringLaw law;
    Law2023 old;
    float worst = 0.0f;
    for (int step = 0; step < 500; step++) {
        const int error = rowError(step);
        const float now = law.Follow(error, 2.0f, settings, 1000 + step * 200UL);
        const short then = old.Step(static_cast<short>(error), 2);
        // The first 5 s differ on purpose: the 2023 average starts from 25 zeros.
        if (step >= 25 && gap(now, then) > worst) worst = gap(now, then);
    }
    // 2023 cut the average and the result to whole cm: up to 0.5 + 1.
    assertLess(worst, 1.5f);
}

test(SteeringLaw, driftIsTheSumOf2023) {
    PlanterSettings settings = wideSettings();
    settings.kp = 0;
    settings.ki = 0;
    settings.kd = 2;
    SteeringLaw law;
    Law2023 old;
    old.KD = 2;
    for (int step = 0; step < 60; step++) {
        const int error = rowError(step);
        const float now = law.Follow(error, 1.0f, settings, 1000 + step * 200UL);
        old.Step(static_cast<short>(error), 1);
        assertNear(now, old.lastD, 0.001f);
    }
}

test(SteeringLaw, standardGains_moveTheDrawbarByTheWholeError) {
    PlanterSettings settings;
    settings.kd = 0;
    SteeringLaw law;
    assertNear(law.Follow(4, 1.5f, settings, 1000), 4.0f, 0.001f);
    assertNear(law.Follow(4, 1.5f, settings, 9000), 4.0f, 0.001f);
}

test(SteeringLaw, averageAnswersInHalfTheErrorAtOnceAndTheRestInFiveSeconds) {
    PlanterSettings settings;
    settings.kd = 0;
    SteeringLaw law;
    unsigned long now = 1000;
    for (int step = 0; step < 40; step++) law.Follow(0, 1.5f, settings, now += 200);
    assertNear(law.Follow(4, 1.5f, settings, now + 1), 2.0f, 0.001f);
    float setpoint = 0.0f;
    for (int step = 0; step < 24; step++) setpoint = law.Follow(4, 1.5f, settings, now += 200);
    assertLess(setpoint, 4.0f);
    setpoint = law.Follow(4, 1.5f, settings, now += 200);
    assertNear(setpoint, 4.0f, 0.001f);
}

test(SteeringLaw, receiverAndLoopRateDoNotMatter) {
    PlanterSettings settings = wideSettings();
    settings.kd = 3;
    SteeringLaw fast, slow;
    float a = 0.0f, b = 0.0f;
    // The same error, once with a loop pass every ms and once every 200 ms.
    for (unsigned long ms = 0; ms <= 20000; ms++) {
        a = fast.Follow(3, 1.7f, settings, 1000 + ms);
        if (ms % 200 == 0) b = slow.Follow(3, 1.7f, settings, 1000 + ms);
    }
    assertNear(a, b, 0.001f);
    // 100 steps of 3 cm * 3 % * 1.7 m/s = 15.3, limited to 15.
    assertNear(a, 3.0f + 15.0f, 0.001f);
}

test(SteeringLaw, driftGrowsBelowOneMetrePerSecond) {
    PlanterSettings settings;
    settings.kp = 0;
    settings.ki = 0;
    settings.kd = 4;
    SteeringLaw law;
    float setpoint = 0.0f;
    for (int step = 0; step <= 50; step++) setpoint = law.Follow(2, 0.8f, settings, 1000 + step * 200UL);
    assertNear(setpoint, 50 * 2 * 0.04f * 0.8f, 0.01f);
}

test(SteeringLaw, setpointStaysInsideTheLimit) {
    PlanterSettings settings;
    settings.maxPositionCm = 6;
    SteeringLaw law;
    assertEqual(law.Follow(32000, 1.5f, settings, 1000), 6.0f);
    assertEqual(law.Follow(-32000, 1.5f, settings, 1200), -6.0f);
}

test(SteeringLaw, driftDoesNotGrowWhileTheLimitHoldsItBack) {
    PlanterSettings settings;
    settings.kd = 4;
    SteeringLaw law;
    unsigned long now = 1000;
    // A minute at 20 cm: the drawbar is at its limit all that time.
    for (int step = 0; step < 300; step++) law.Follow(20, 2.0f, settings, now += 200);
    // Back on the line for 5 s: the average is empty and nothing is left over.
    float setpoint = 0.0f;
    for (int step = 0; step < 27; step++) setpoint = law.Follow(0, 2.0f, settings, now += 200);
    assertNear(setpoint, 0.0f, 2.0f);
}

test(SteeringLaw, restart_forgetsTheRowBefore) {
    PlanterSettings settings;
    settings.kd = 4;
    SteeringLaw law;
    unsigned long now = 1000;
    for (int step = 0; step < 100; step++) law.Follow(3, 2.0f, settings, now += 200);
    law.Restart();
    assertNear(law.Follow(0, 2.0f, settings, now += 200), 0.0f, 0.001f);
}

test(SteeringLaw, aLongHold_keepsTheDriftAndTakesOneStep) {
    PlanterSettings settings = wideSettings();
    settings.kd = 4;
    SteeringLaw law;
    unsigned long now = 1000;
    float before = 0.0f;
    for (int step = 0; step < 40; step++) before = law.Follow(3, 1.0f, settings, now += 200);
    now += 60000;
    const float after = law.Follow(3, 1.0f, settings, now);
    // One step further, not 300.
    assertNear(after, before + 3 * 0.04f, 0.001f);
}

test(SteeringLaw, aLateLoopTakesOneStep) {
    PlanterSettings settings = wideSettings();
    settings.kd = 4;
    SteeringLaw law;
    law.Follow(3, 1.0f, settings, 1000);
    const float before = law.Follow(3, 1.0f, settings, 1200);
    const float after = law.Follow(3, 1.0f, settings, 9000);
    assertNear(after, before + 3 * 0.04f, 0.001f);
    assertNear(law.Follow(3, 1.0f, settings, 9001), after, 0.001f);
}

test(SteeringLaw, clockWrapsAround) {
    PlanterSettings settings = wideSettings();
    settings.kd = 4;
    SteeringLaw law;
    const unsigned long start = 0UL - 300UL;
    law.Follow(3, 1.0f, settings, start);
    const float before = law.Follow(3, 1.0f, settings, start + 200);
    assertNear(law.Follow(3, 1.0f, settings, start + 400), before + 3 * 0.04f, 0.001f);
}

test(SteeringLaw, anErrorAboveFiftyCountsAsFifty) {
    PlanterSettings settings;
    settings.maxPositionCm = 100;
    SteeringLaw law;
    assertNear(law.Follow(300, 1.5f, settings, 1000), 50.0f, 0.001f);
    law.Restart();
    assertNear(law.Follow(-300, 1.5f, settings, 1200), -50.0f, 0.001f);
}
