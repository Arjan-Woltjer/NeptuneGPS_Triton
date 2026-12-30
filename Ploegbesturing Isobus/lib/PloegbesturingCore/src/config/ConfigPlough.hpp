/*
  ConfigPlough - config file for ploegbesturing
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

#define PLOUGH

// Defines for serial ports
#define SERIALDATARATE    115200    // Serial USB

// Defines for boardtype. Every board but the default is selected from
// platformio.ini rather than edited in here, so one tree builds them all:
// [env:teensy40], [env:teensy40_can] and [env:teensy40_isobus] pass -D TEENSY40,
// [env:teensy32_can] -D TEENSY32 and [env:micro_serial] -D MICRO. Without any board flag the Teensy 4.1
// production board (besturing 0.1) is the default, exactly as before.
#if !defined(TEENSY40) && !defined(TEENSY32) && !defined(ESP32S3) && !defined(TEENSYPROTO) && !defined(MICRO) && !defined(VOORSERIE)
#define TEENSY      //Teensy 4.1 on productionboard (besturing 0.1)
#endif
//#define TEENSY40    // Teensy 4.0 board: CAN on FLEXCAN1 (22/23), see ConfigImplementPlough.hpp
//#define TEENSY32    // Teensy 3.2 board: CAN on CAN0 (3/4) through ACAN, see ConfigImplementPlough.hpp
//#define ESP32S3     // Triton01: ESP32-S3-WROOM-1, DRV8701 bridges, MCP23008 inputs (esp32s3_serial env)
//#define ESP32RC     // with ESP32S3: AgOpenShop ESP32 rate board RCv1.7 (esp32_AgOpenRC_serial env)
//#define TEENSYPROTO // Teensy 3.5 or 3.6 on protoboard
//#define MICRO       // Arduino Micro: serial guidance only, no CAN controller
//#define VOORSERIE   // Arduino Uno pre-series board

// CAN peripheral per board, as an AgIsoStack FlexCANT4Plugin channel number:
// 0 = FLEXCAN1 (pins 22 TX / 23 RX), 1 = FLEXCAN2 (1 / 0), 2 = FLEXCAN3
// (31 / 30). Consumed by main.cpp for ISOBUS and for plain CAN (ACAN_T4) alike.
#ifdef TEENSY40
#define ISOBUS_CAN_CHANNEL  0   // FLEXCAN1: pins 22 TX / 23 RX
#else
#define ISOBUS_CAN_CHANNEL  2   // FLEXCAN3: pins 31 TX / 30 RX, bodge-wired on besturing 0.1
#endif

// Triton01 puts ISOBUS on the ESP32-S3's TWAI controller (classic CAN, which
// is all ISO 11783 asks for), through AgIsoStack-plus-plus's TWAIPlugin; the
// FlexCAN channel above does not apply there. See main.cpp.
// The AgOpenShop rate board (-D ESP32RC) has its MCP2562 transceiver on
// GPIO 17 (TXD) / 16 (RXD). The I2C bus and the receiver UART differ per
// ESP32-S3 board too, so they live here beside the CAN pins.
#if defined(ESP32RC)
#define ISOBUS_CAN_TX_PIN   17
#define ISOBUS_CAN_RX_PIN   16
#define I2C_SDA_PIN         8     // through the PCA9306 to the 5 V bus (header J3)
#define I2C_SCL_PIN         18
#define GPS_UART_RX_PIN     44    // RXD0: RS232 / TTL headers via jumper JP1
#define GPS_UART_TX_PIN     43    // TXD0
#elif defined(ESP32S3)
#define ISOBUS_CAN_TX_PIN   3
#define ISOBUS_CAN_RX_PIN   4
#define I2C_SDA_PIN         1
#define I2C_SCL_PIN         2
#define GPS_UART_RX_PIN     42
#define GPS_UART_TX_PIN     41
#endif

//#define ROTATION
//#define SPEED_L
//#define DEBUG
