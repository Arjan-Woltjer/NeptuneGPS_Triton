# NeptuneGPS Triton

Implement control firmware for the Neptune GPS family. Triton boards consume the
guidance stream that Salacia emits and drive an implement's own axis — they are
not a second source of truth for the guidance protocol.

Part of [Neptune-GPS](https://github.com/Arjan-Woltjer/Neptune-GPS), where this
repository is a submodule.

## Sub-projects

| Directory | Board | What it does |
|---|---|---|
| `Ploegbesturing` | Teensy 4.1 | Plough control. Guidance over serial NMEA/Trimble and raw CAN frames (`CanFrameGuidanceChannel`). |
| `Ploegbesturing Isobus` | Teensy 4.1 | The same controller with an ISOBUS guidance path, selectable at build time. |
| `Kilverbakbesturing Isobus` | Teensy 4.0 / 4.1 | Leveling bucket (kilverbak) control on the `Ploegbesturing Isobus` layout (#286): ISOBUS through `IsobusImplement` (address claim, guidance over CAN, AISO; the VT follows in #291), or the serial build `Kilverbakbesturing` has. `Kilverbakbesturing` itself stays as it is. |
| `Spuitcomputer LD` | ESP32 | Haulm sprayer computer: dose calculation and pump PWM. |
| `Spuitcomputer SP` | Teensy 4.1 | Hose-pump sprayer: dose from the tractor's wheel speed, no GPS. |
| `Pootmachinebesturing` | Teensy 4.1 | Potato planter offset control, guidance over serial and raw CAN. **Not usable on a machine:** the left/right valve outputs do not switch properly on a Teensy 4.1 (`analogWrite` on pins 20/21, which have no PWM). #339 rebuilds it on ISOBUS. |
| `Pootmachinebesturing Isobus` | Teensy 3.2 / 4.0 / 4.1 | Planter control on the `Kilverbakbesturing Isobus` layout (#339), with the 2023 control law: a receiver on the UART (NMEA, Trimble), plain CAN or ISOBUS. In progress, not on hardware yet. `Pootmachinebesturing` itself stays as it is. |
| `Kilverbakbesturing` | Teensy 4.1 | Leveling bucket control, guidance over serial and raw CAN. **Not usable on a machine** until #312 is fixed: the same valve fault. |
| `Kipperbesturing` | Teensy 4.1 | Trailer steering axle, proportional to the hitch/drawbar angle. |
| `Rooierbesturing` | Teensy 4.1 | Left/right height of a windrower. |
| `Motorcontroller` | Seeed XIAO SAMD21 | Stand-alone steering motor board that speaks the Roboteq serial protocol. |
| `Vlakstelling` | — | One old Arduino sketch (MPU6050 level), kept in `legacy/`. Not a PlatformIO project, not built. |
| `MeijWorks Libs` | — | Shared libraries (`VehicleGuidance`, `IsobusImplement`, `VehicleSensors`, `InterfaceI2CLCD`, `TritonIo`), consumed via `lib_extra_dirs`. `IsobusImplement` is the machine-independent half of the ISOBUS stack (#287): `IsobusGuidanceChannel` (NAME and address claim, guidance PGNs, AISO), `IsobusVtInterface` (the VT connection, failover, reconnect watchdog, preferred VT, diagnostics), `IsobusDebugMenu` (the serial status menu), `VtFailoverPolicy`, `PreferredVt` and `CanErrorMonitor`. Each machine passes in its own NAME and stop action, implements `VtWorkingSet` for its object pool, working screen, keys and calibration page, and `DebugMenuSections` for its own lines in the debug menu (the plough: `PloughVtWorkingSet`, `PloughDebugMenuSections`). Its tests run in `Ploegbesturing Isobus`' native build. `VehicleGuidance` is the split successor to the former `VehicleGps` (a `GuidanceSource` data model, the `GpsParser` family and `SerialGuidanceChannel`), plus `CanFrameGuidanceChannel` for a directly attached CAN bus, the `IsobusPgnDecode` byte decoders, `InterfaceGuidance`, the LCD baudrate autodetect, and `GuidanceGeometry`'s `DistanceBetween()`), used by every GPS-consuming project: `Ploegbesturing Isobus`, `Ploegbesturing`, `Pootmachinebesturing`, `Kilverbakbesturing` and `Spuitcomputer LD`. The former `VehicleGps` and `InterfaceGps` were removed once nothing used them (#177). |

`Ploegbesturing` and `Ploegbesturing Isobus` started from the same code but have
diverged: `lib/PloegbesturingCore` differs in most files. New work goes into
`Ploegbesturing Isobus`, which also builds without ISOBUS and for more boards
(Teensy 4.0, Teensy 3.2, Arduino Micro and the ESP32-S3 Triton01; the list is at the
top of its `platformio.ini`). When you fix a bug in one, check whether the other has it.

## Building

Requires [PlatformIO](https://platformio.org/) (`pip install platformio`).

```sh
pio run -d "Spuitcomputer LD"  -e esp32dev
pio run -d "Ploegbesturing"          -e teensy41
pio run -d "Ploegbesturing Isobus"   -e teensy41_isobus   # or -e teensy41_serial, -e teensy40_isobus, -e esp32s3_serial (Triton01)
```

`Ploegbesturing Isobus`'s `[env:teensy41]` is a template base that other
environments extend; it is not meant to be built directly.

## Tests

Host-compiled [AUnit](https://github.com/bxparks/AUnit) suites. Each project
builds one combined binary and is run directly — `pio test` ignores
`test_framework = custom` and never picks up AUnit correctly, so use `pio run`:

```sh
pio run -d "Spuitcomputer LD"          -e native && "./Spuitcomputer LD/.pio/build/native/program"
pio run -d "Spuitcomputer SP"          -e native && "./Spuitcomputer SP/.pio/build/native/program"
pio run -d "Ploegbesturing"            -e native && "./Ploegbesturing/.pio/build/native/program"
pio run -d "Ploegbesturing Isobus"     -e native && "./Ploegbesturing Isobus/.pio/build/native/program"
pio run -d "Pootmachinebesturing"      -e native && "./Pootmachinebesturing/.pio/build/native/program"
pio run -d "Kilverbakbesturing"        -e native && "./Kilverbakbesturing/.pio/build/native/program"
pio run -d "Kilverbakbesturing Isobus" -e native && "./Kilverbakbesturing Isobus/.pio/build/native/program"
pio run -d "Pootmachinebesturing Isobus" -e native && "./Pootmachinebesturing Isobus/.pio/build/native/program"
pio run -d "Kipperbesturing"           -e native && "./Kipperbesturing/.pio/build/native/program"
pio run -d "Rooierbesturing"           -e native && "./Rooierbesturing/.pio/build/native/program"
pio run -d "Motorcontroller"           -e native && "./Motorcontroller/.pio/build/native/program"
```

Quote the paths: several project directory names contain a space.

On Windows without GCC on `PATH`, `test/native/run_tests_msvc.ps1` builds the same
sources through MSVC instead.

`MeijWorks Libs` has no test environment of its own.
`MeijWorks Libs`' `VehicleGuidance` is covered from `Ploegbesturing Isobus`, whose
native build compiles the real `GuidanceSource`, sentence parsers,
`SerialGuidanceChannel`, `IsobusPgnDecode`, `CanFrameGuidanceChannel` and
`GuidanceGeometry` rather than stubs (`test_GpsParsers.cpp`,
`test_SerialGuidanceChannel.cpp`, `test_IsobusPgnDecode.cpp`,
`test_CanFrameGuidanceChannel.cpp`, `test_GuidanceGeometry.cpp`).

`Spuitcomputer LD` links the same library files and proves its own parser
set with one sentence each (`test_GuidanceChannelSprayer.cpp`: NMEA, Trimble,
CAN-serial and an NMEA2000 bridge line); the exhaustive per-decoder coverage of
`IsobusPgnDecode` and `CanFrameGuidanceChannel` stays with the Isobus project, so
those two read low in a Spuitcomputer LD-only coverage report by design. Its serial
calibration wizard (`CalibrationSprayer`) is in the native build since #87;
`BleSprayer` is not (NimBLE) and is verified on the bench checklist instead.

## Static analysis

```sh
pio check -d "<project>" --skip-packages
```

## Conventions

C++ changes follow
`NeptuneGPS Documentation/Conventions/FIRMWARE_CPLUSPLUS_CONVENTIONS.md`;
build setup follows `FIRMWARE_PLATFORMIO_CONVENTIONS.md`. Both are in the
[Documentation repository](https://github.com/Arjan-Woltjer/NeptuneGPS_Documentation).
New and substantially reworked files take the canonical source header from
`FILE_HEADERS.md` verbatim.

### Persistence

Settings and calibration live in one place per board, and never inside a shared
library (#78):

- **Shared libraries never own storage addresses.** `MeijWorks Libs` classes expose
  `Set*()`/`Get*()` for their calibratable values and nothing else. The project
  that owns the calibration menu or config class decides where a value is
  stored and hands it back at boot (`CalibrationPlough` for `GuidanceSource`'s
  RTK quality, `CalibrationPlanter`/`CalibrationScraper` for the receiver rate
  index, `ConfigSprayer` for Spuitcomputer LD's settings). `VehicleSensors` predates
  this rule and still writes its own bytes; the former `VehicleGps` did too. A storage *helper* is allowed in `MeijWorks Libs`: one that
  encodes and decodes values at an address its caller passes in, and owns none
  itself (#177).
- **Teensy boards use the Arduino `EEPROM` API** (wear-levelled flash
  emulation) at the addresses in the map linked below.
- **ESP32 boards use `Preferences` (NVS) only.** The ESP32 `EEPROM` library is a
  RAM shadow that needs `EEPROM.commit()`, which no project calls, so writes
  through it never reach flash. Spuitcomputer LD keeps its calibration tables in
  the `sprayer_cal` namespace and its settings in `sprayer_cfg`, and does not
  include `EEPROM.h`.

The EEPROM layout for every Teensy project is defined in the
[Triton EEPROM Memory Map](https://github.com/Arjan-Woltjer/NeptuneGPS_Documentation/blob/main/Design%20documents/Triton/eeprom-memory-map.md)
in the documentation repository (#78). That document is authoritative: a new field
claims its address there before it claims it in code. It gives every field's
address, type and range check, the single byte order (little-endian, #177), the
layout-version bytes, and the blocks whose code has not caught up with it yet.

## Licence

Every source file in this repository carries a GNU Lesser General Public License
v3.0-or-later grant.

The licence texts are in [`COPYING.LESSER`](COPYING.LESSER) (LGPL-3.0) and
[`COPYING`](COPYING) (the GPL-3.0 it refers to).
