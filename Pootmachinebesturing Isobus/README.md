# Pootmachinebesturing Isobus

Steers a potato planter along the guidance line with its drawbar
([#339](https://github.com/Arjan-Woltjer/NeptuneGPS_Triton/issues/339)). It is the
successor of [Pootmachinebesturing](../Pootmachinebesturing), which stays as it is,
and uses the control law of the 2023 firmware.

**State:** steering, safety checks, valves, cab buttons, calibration and stored settings
work in the native tests; nothing has run on hardware. There is no work screen on the VT
yet. A new box must be calibrated first: until then the control does not go to Auto (`C!`
on the LCD) and only Manual works.

## Boards

| Env | Board | Guidance |
|---|---|---|
| `teensy32` | Teensy 3.2, the first box | receiver on the UART, or plain CAN (it only acknowledges, sends nothing) |
| `teensy40_isobus` (default) | Teensy 4.0 | receiver on the UART, or ISOBUS |
| `teensy41_isobus` | Teensy 4.1, besturing 0.1 | the same |
| `teensy40` | Teensy 4.0 | as `teensy32` |
| `teensy41_serial` | Teensy 4.1 | as `teensy32` |

The UART reads NMEA and a Trimble display's own cross-track message. When both the
UART and the bus give a cross-track error the UART is used; the choice only changes in
Manual.

The `_isobus` builds open the UART at the rate in the settings (38400 baud) and do not look
for another one; the other three find the rate at start-up and store it.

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
| no limit on the position | at most 6 cm either way, the calibrated range; `maxpos` can set it to 10 |
| `D` was never reset | every row starts fresh, after 2 s in Manual; a short GPS loss or a contact that bounces keeps `D` |
| reacted at 1 cm | reacts at 2 cm, as the user manual says; at 1 cm a fast drawbar goes back and forth |
| an error of any size counted | an error above 50 cm counts as 50, and `D` does not grow while the position is at its limit |
| no check on the position sensor | `P!`, see below |
| did not ask for RTK | Auto needs RTK fixed |
| offset only in the calibration menu | the keys change it in Auto too, 1 cm at a time; it is stored after 5 s |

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
no stop message for 3 s. It needs an `_isobus` build; the other three do not listen to the
tractor's stop button.

## Calibration

Hold both keys for a second, in Manual or Hold. In Auto this does nothing: switch off
first. If `+` moves the drawbar to the right in Manual, set `Kleppen omwisselen` and save
before calibrating the drawbar. On every screen `+` changes the item and `-` goes on to the next. While changing,
`+` and `-` set the value and both keys together finish it.

| Screen | Range | Default | Console key |
|---|---|---|---|
| Dissel calibratie | drive the drawbar to -6 cm (right), 0 and +6 cm (left), measured with a tape; both keys for half a second store each | none | `position` |
| PID wijzig KP | 0.00-1.00 | 0.50 | `kp` |
| PID wijzig KI | 0.00-1.00 | 0.50 | `ki` |
| PID wijzig KD | 0.00-0.10; above 0.04 the control can start to swing | 0.01 | `kd` |
| Wijzig PWM handmatig | 20-255 | 90 | `pwmman` |
| Wijzig PWM automaat | 20-255 | 70 | `pwmauto` |
| Wijzig foutmarge | 1-5 cm | 2 | `margin` |
| Wijzig max. uitslag | 1-10 cm; above 6 the position is extrapolated, so check it with a tape | 6 | `maxpos` |
| Wijzig offset | -20 to 20 cm | 0 | `offset` |
| Snelheid met PWM | on: the bypass sets the speed; off: always full speed | on | `bypass` |
| Kleppen omwisselen | when `+` moves the drawbar to the right | off | `valveinv` |
| Pootelement omkeren | shows what the sensor says now; if that is wrong, press the other key (`+` reverses it, `-` does not) | off | `workinv` |
| Wijzig GPS baudrate | 4800-115200 | 38400 | `baud`, 0-7 |
| Corrigeer RTK ident. | 4, or 2 for a receiver that reports RTK as 2 | 4 | `rtkq` |
| Calibratie afronden | `+` saves everything, `-` keeps the old settings | | |

Nothing changes before the last screen. The control does not steer while the calibration is
open, and the tractor's stop button closes it without saving.

The three drawbar readings must all rise or all fall, at least 30 (of 1023) apart. If they
do not, or if the sensor is loose (`P!`), the LCD says `Meting onbruikbaar` and that screen
starts again; `-` goes on without a new calibration.

## Settings over USB

Any serial terminal at 115200 baud. The commands are the plough's
([SERIAL_CONSOLE.md](../Ploegbesturing%20Isobus/Documentation/SERIAL_CONSOLE.md)), with the
keys above: `:help`, `:list`, `:get <key>`, `:set <key> <value>`, `:save`, `:cancel`. To
copy a box, paste the output of `:list` into the other one and type `:save`.

The console takes whole numbers: KP, KI and KD in hundredths (50 is 0.50), on and off as 1
and 0, and `baud` as 0-7 for 4800, 9600, 14400, 19200, 28800, 38400, 57600 and 115200. In
the `_isobus` builds any other key opens the debug menu; `q` closes it again.

No command moves the valves. From the first `:set` until `:save` or `:cancel` the control
does not steer and the cab keys do nothing. **Switch off first:** with the switch on the
control steers again as soon as the draft is closed, with the new settings after `:save`.
Five minutes without a command close it too. The console answers `BUSY` in Auto, while a
key is pressed and while the calibration is open on the LCD.

The settings are in bytes 60-89 of the EEPROM, with version byte 4, and the receiver's in
10 and 11. The addresses are in the memory map of NeptuneGPS Documentation. After another
firmware has run on the box, calibrate again.

## Pins

| What | Teensy 3.2 | Teensy 4.0 |
|---|---|---|
| left valve / right valve | 21 / 20 | 21 / 20 |
| bypass (PWM, 488 Hz) | 22 | 3 |
| drawbar position sensor; **3.3 V at most** | A0 | A0 |
| planting element sensor, pulled up: an open input counts as down | 2 | 2 |
| switch / - key / + key | 8 / 9 / 10 | 8 / 9 / 10 |
| receiver (Serial1) | 0 | 0 |
| CAN TX / RX | 3 / 4 | 22 / 23 |

The Teensy 3.2 has the pins of the 2023 firmware.

## Build and test

```
pio run -e teensy32
pio run -e native && .pio/build/native/program
```

Without a host GCC on Windows: `test\native\run_tests_msvc.ps1`, after
`pio pkg install -e native`.
