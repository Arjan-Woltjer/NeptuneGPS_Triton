/*
  Pootmachinebesturing Isobus - planter control, over serial, CAN or ISOBUS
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
// The planter control (NeptuneGPS_Triton#339): it steers the planter with its
// drawbar. The control law is the 2023 firmware's; the ISOBUS layer is
// the shared one in MeijWorks Libs/IsobusImplement.
#include <Arduino.h>
#include <Wire.h>

#include "cab/CabInterface.hpp"
#include "cab/CalibrationPlanter.hpp"
#include "config/ConfigPlanter.hpp"
#include "config/LanguagePlanter.hpp"
#include "config/PlanterSettings.hpp"
#include "config/PlanterStorage.hpp"
#include "config/SettingsSession.hpp"
#include "console/SettingsConsole.hpp"
#include "GuidanceSource.hpp"
#include "implement/ImplementPlanter.hpp"
#include "implement/PlanterValves.hpp"
#include "InterfaceGuidance.hpp"
#include "InterfaceI2CLCD.hpp"
#include "SerialGuidanceChannel.hpp"
#include "state/GuidanceSelector.hpp"

#ifdef ISOBUS
// See Ploegbesturing Isobus' main.cpp: the FlexCAN plugin is included by
// name, with the min()/max() macros parked around it.
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#include <isobus/hardware_integration/flex_can_t4_plugin.hpp>
#pragma pop_macro("max")
#pragma pop_macro("min")
#include "IsobusDebugMenu.hpp"
#include "IsobusGuidanceChannel.hpp"
#include "isobus/PlanterName.hpp"
#else
// Without ISOBUS: the guidance messages on a plain, receive-only CAN bus
// through ACAN_T4, or ACAN on the Teensy 3.2. No address claim, no VT.
#ifdef TEENSY32
#include <ACAN.h>
#else
#include <ACAN_T4.h>
#endif
#include "CanFrameGuidanceChannel.hpp"
#include "PlainCanGuidance.hpp"
#ifndef ISOBUS_CAN_CHANNEL
// An undefined macro reads as 0 in #if: every board would silently get FLEXCAN1.
#error "ISOBUS_CAN_CHANNEL undefined: config/ConfigPlanter.hpp must be included before this point"
#endif
#ifdef TEENSY32
#define GPlainCan ACAN::can0      // CAN0: pins 3 TX / 4 RX
typedef ACANSettings GPlainCanSettings;
#else
#if ISOBUS_CAN_CHANNEL == 0
#define GPlainCan ACAN_T4::can1   // FLEXCAN1: pins 22 TX / 23 RX
#else
#define GPlainCan ACAN_T4::can3   // FLEXCAN3: pins 31 TX / 30 RX
#endif
typedef ACAN_T4_Settings GPlainCanSettings;
#endif
#endif

// Serial ports: debug on USB, the receiver on Serial1.
Stream* gSerialDebug = &Serial;
HardwareSerial* gSerialGps = &Serial1;

// I2C
TwoWire* gLcdWire = &Wire;

// --------------
// Global objects
// --------------
triton::PlanterSettings        gSettings;
triton::InterfaceI2CLCD*       gLcd;
triton::ImplementPlanter*      gImplement;
triton::CabInterface*          gInterface;
triton::SettingsSession        gSession(&gSettings);
triton::CalibrationPlanter*    gCalibration;
triton::SettingsConsole*       gConsole;

// Each guidance source feeds its own GuidanceSource; every loop() pass copies
// the one in use into gGuidance, which is all the rest reads.
triton::GuidanceSource*        gGuidance;
triton::GuidanceSource*        gUartGuidance;
triton::GuidanceSource*        gCanGuidance;
triton::GuidanceSelector       gSelector;
triton::SerialGuidanceChannel* gUartChannel;
uint8_t                        gUartBaudIndex;      // what Serial1 is open at
#ifdef ISOBUS
triton::IsobusGuidanceChannel* gGuidanceChannel;
triton::IsobusDebugMenu*       gDebugMenu;
// For the dump's receive-queue line (#248). The hardware interface keeps the
// plugin alive.
static isobus::FlexCANT4Plugin* gFlexCanPlugin = nullptr;
static triton::CanReceiveQueueStats GReadCanReceiveQueueStats() {
    triton::CanReceiveQueueStats stats;
    if (gFlexCanPlugin != nullptr) {
        stats.available = true;
        stats.highWater = gFlexCanPlugin->get_receive_queue_high_water();
        stats.size      = isobus::FlexCANT4Plugin::RECEIVE_QUEUE_SIZE;
        stats.overflows = gFlexCanPlugin->get_receive_queue_overflow_count();
    }
    return stats;
}
#else
// The CAN frames GPlainCan hands GHandleCanMessage().
triton::CanFrameGuidanceChannel* gCanChannel;
static void GCanSetup();
static void GHandleCanMessage(const CANMessage& inMessage);
#endif

// -------------
// Setup routine
// -------------
void setup() {
    // Before anything else: every valve closed.
    triton::PlanterValves::Begin();

    // Delay to settle voltages and let LCD startup
    delay(3000);

    // Serial for computer native usb
    Serial.begin(SERIALDATARATE);
    gSerialDebug->println("--------------------------------");
    gSerialDebug->println("-----------MeijWorks------------");
    gSerialDebug->println("--------------------------------");
    gSerialDebug->println("   Triton PM-ISO version 2.00   ");
    gSerialDebug->println("(c) 2011 - 2026 by J.A. Woltjer ");
    gSerialDebug->println("--------------------------------");

    // Setup I2C LCD
    gLcd = new triton::InterfaceI2CLCD(gLcdWire, 0x27, 20, 4);
    gLcd->Begin();
    gLcd->WriteBuffer(L_MEIJWORKS, 0);
    gLcd->WriteBuffer(L_DEVICE, 1);
    gLcd->WriteBuffer(L_COPYRIGHT, 2);
    gLcd->WriteBuffer(L_AUTHOR, 3);
    gLcd->WriteScreen(-1);

    // Before anything reads them.
    triton::PlanterStorage::Load(gSettings);

    // The guidance data, the implement and the cab interface have no CAN
    // dependency, so they are built first: the ISOBUS guidance channel feeds
    // gCanGuidance and stops gInterface from its callbacks.
    gGuidance     = new triton::GuidanceSource();
    gUartGuidance = new triton::GuidanceSource();
    gCanGuidance  = new triton::GuidanceSource();
    gImplement = new triton::ImplementPlanter(gGuidance, &gSettings);
    gInterface = new triton::CabInterface(gLcd, gImplement, gGuidance, &gSettings);
    gCalibration = new triton::CalibrationPlanter(gLcd, gImplement, gInterface, &gSession);
    gConsole = new triton::SettingsConsole(gSerialDebug, &gSession, gInterface);

    gUartChannel = new triton::SerialGuidanceChannel(gSerialDebug, gSerialGps, gUartGuidance);

#ifdef ISOBUS
    // The receiver port at the set rate, without the blocking autodetect:
    // with no receiver on the UART that would hold up the address claim for
    // up to a minute.
    gSerialGps->begin(triton::InterfaceGuidance::BaudFromIndex(gSettings.gpsBaudIndex));

    // CAN on the board's FlexCAN (ConfigPlanter.hpp).
    constexpr std::uint8_t kIsobusCanChannel = ISOBUS_CAN_CHANNEL;
    auto gCanPlugin = std::make_shared<isobus::FlexCANT4Plugin>(kIsobusCanChannel);
    gFlexCanPlugin = gCanPlugin.get();

    // CAN/ISOBUS bring-up: NAME + address claim (blocks until claimed), PGN
    // callbacks, initial PGN requests. The tractor's stop button puts the
    // control in Stop.
    gGuidanceChannel = new triton::IsobusGuidanceChannel(gSerialDebug, gCanPlugin, gCanGuidance,
                                                         [] { gInterface->RequestStop(); },
                                                         triton::BuildPlanterName(), kIsobusCanChannel);
    gGuidanceChannel->Begin();

    // The shared status menu, on the data the control reads. No VT yet.
    gDebugMenu = new triton::IsobusDebugMenu(gSerialDebug, gGuidanceChannel, gGuidance);
    gDebugMenu->Begin();
    gDebugMenu->SetCanReceiveQueueStatsSource(GReadCanReceiveQueueStats);
    // The menu hands the console the lines that start with ':'.
    gDebugMenu->SetInputFilter([](char c) { return gConsole->Feed(c, millis()); });
#else
    gCanChannel = new triton::CanFrameGuidanceChannel(gCanGuidance);
    GCanSetup();

    // Blocking receiver baudrate autodetect on the LCD, from the set rate on.
    triton::InterfaceGuidance detect(gLcd, gUartChannel, gUartGuidance);
    const byte found = detect.DetectBaudrate(gSettings.gpsBaudIndex, triton::InterfaceGuidance::kAll);
    if (found != triton::InterfaceGuidance::kNotFound && found != gSettings.gpsBaudIndex) {
        gSettings.gpsBaudIndex = found;
        triton::PlanterStorage::SaveBaudrate(found);
    }
#endif
    gUartBaudIndex = gSettings.gpsBaudIndex;

    // Delay for splashscreen
    delay(2000);

    // Write initial interface to screen
    gInterface->DrawScreen();
}

// ---------
// Main loop
// ---------
void loop() {
#ifdef ISOBUS
    // How long each pass takes (#248): the dump shows the longest.
    static unsigned long lastPassUs = micros();
    const unsigned long passStartUs = micros();
    gDebugMenu->NoteLoopPass(passStartUs - lastPassUs);
    lastPassUs = passStartUs;

    // CAN I/O and the PGN callbacks, feeding gCanGuidance.
    gGuidanceChannel->Update();
#else
    // Plain CAN: the received frames, through GHandleCanMessage().
    GPlainCan.dispatchReceivedMessage();
#endif

    // The receiver on the UART, feeding gUartGuidance. A new rate from the
    // calibration goes in at once.
    if (gUartBaudIndex != gSettings.gpsBaudIndex) {
        gUartBaudIndex = gSettings.gpsBaudIndex;
        gUartChannel->ApplyBaudrate(triton::InterfaceGuidance::BaudFromIndex(gUartBaudIndex));
    }
    gUartChannel->Update();

    gSelector.Update(*gGuidance, *gUartGuidance, *gCanGuidance,
                     gInterface->GetState().mode == triton::ControlMode::Manual, millis());

#ifdef ISOBUS
    gDebugMenu->Update();
#else
    while (gSerialDebug->available()) {
        gConsole->Feed(static_cast<char>(gSerialDebug->read()), millis());
    }
#endif
    gConsole->Update(millis());

    // One of the two has the LCD, the keys and the valves.
    if (!gCalibration->Update()) {
        gInterface->Update();
    }
}

#ifndef ISOBUS
// ------------------------
// Plain CAN, receive only: it acknowledges frames and sends none
// ------------------------
// The guidance filter set every MeijWorks module uses, on the board's own CAN
// pins, feeding gCanGuidance.
static void GCanSetup() {
    triton::PlainCanBegin<GPlainCanSettings>(GPlainCan, gSerialDebug, GHandleCanMessage);
}

static void GHandleCanMessage(const CANMessage& inMessage) {
    gCanChannel->Update(inMessage.id, inMessage.data, inMessage.len);
}
#endif
