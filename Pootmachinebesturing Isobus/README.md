# Pootmachinebesturing Isobus

Steers a potato planter along the guidance line with its drawbar
([#339](https://github.com/Arjan-Woltjer/NeptuneGPS_Triton/issues/339)). It is the
successor of [Pootmachinebesturing](../Pootmachinebesturing), which stays as it is,
and uses the control law of the 2023 firmware.

**State:** first step. Steering, safety checks, valves, cab buttons and LCD work in the
native tests; nothing has run on hardware. The calibration wizard and the storage of
settings are not in yet. Until they are, the drawbar position counts as not
calibrated and the control does not go to Auto (`C!` on the LCD). Manual works.

## Boards

| Env | Board | Guidance |
|---|---|---|
| `teensy40_isobus` (default) | Teensy 4.0 | receiver on the UART, or ISOBUS |
| `teensy41_isobus` | Teensy 4.1, besturing 0.1 | the same |
| `teensy40` | Teensy 4.0 | receiver on the UART, or plain CAN (listen only) |
| `teensy41_serial` | Teensy 4.1 | the same |

The UART reads NMEA and a Trimble display's own cross-track message. When both the
UART and the bus give a cross-track error the UART is used; the choice only changes in
Manual.

The `_isobus` builds open the UART at 38400 baud and do not look for another rate; the
other two find it at start-up. The rate becomes a setting with the calibration.

## How it steers

The drawbar goes to the position `P + I + D` in cm, positive to the left:

- `P`: cross-track error plus offset, times KP (50 %)
- `I`: its average over the last 5 seconds, times KI (50 %)
- `D`: a slow sum of the error against the distance driven, times KD (1 %), at most
  15 cm. It takes up a constant pull, such as planting along a ditch slope.

Auto starts moving the drawbar at 2 cm from that position and stops on it.

What differs from the 2023 code, on purpose:

| 2023 | Now |
|---|---|
| a step on every fix, right only at 5 Hz | a step every 200 ms, at any receiver rate |
| speed cut to whole m/s: no `D` below 1 m/s, too little above | the speed counts in full |
| no limit on the position | at most 6 cm either way (the calibrated range) |
| `D` was never reset | every row starts fresh, after 2 s in Manual; a short GPS loss or a contact that bounces keeps `D` |
| reacted at 1 cm | reacts at 2 cm, as the user manual says; at 1 cm a fast drawbar goes back and forth |
| an error of any size counted | an error above 50 cm counts as 50, and `D` does not grow while the position is at its limit |
| no check on the position sensor | `P!`, see below |
| did not ask for RTK | Auto needs RTK fixed |
| offset only in the calibration menu | the keys change it in Auto, 1 cm at a time |

## Modes

| LCD | Mode | When | The + and - keys |
|---|---|---|---|
| `A` | Auto | switch on, planting element down, everything below in order | change the offset |
| `H` | Hold | one of the reasons below | move the drawbar |
| `M` | Manual | switch off, or planting element up | move the drawbar |
| `STOP` | Stop | the tractor's ISOBUS stop button | nothing |

Hold shows why: `C!` not calibrated, `P!` position sensor loose or shorted, `G!` no
position, speed or cross-track error for 2 s, `Q!` not RTK fixed, `S!` slower than
0.5 km/h. After `P!` the sensor must read well for half a second.

`E!`, in any mode: the drawbar has not moved for 20 s with the valve open, so it is at
its end stop and the valve is closed. Driving the other way frees it. Without a working
position sensor this also ends every key press after 20 s.

Stop is left only through Manual: switch off and no key pressed for half a second, and
no stop message for 3 s. It needs an `_isobus` build; the other two do not listen to the
tractor's stop button.

## Pins, Teensy 4.0

| Pin | What |
|---|---|
| 21 / 20 / 3 | left valve / right valve / bypass (PWM, 488 Hz) |
| A0 | drawbar position sensor; **3.3 V at most** |
| 2 | planting element sensor, pulled up: an open input counts as down |
| 8 / 9 / 10 | switch / - key / + key |
| 0 | receiver (Serial1) |
| 22 / 23 | CAN TX / RX |

## Build and test

```
pio run -e teensy40_isobus
pio run -e native && .pio/build/native/program
```

Without a host GCC on Windows: `test\native\run_tests_msvc.ps1`, after
`pio pkg install -e native`.
