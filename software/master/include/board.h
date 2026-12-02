#pragma once

// Pins per board. The env in platformio.ini sets BOARD_ESP32S3 or BOARD_ESP32DEV.
//
// Wiring (master -> RS485 breakout / node 0):
//   PIN_RS485_TX -> DI        PIN_RS485_RX <- RO
//   PIN_RS485_DE -> DE and RE, held HIGH: the master always transmits
//   PIN_ADDR_TX  -> ADDR_IN of node 0
//   GND shared
//
// UARTs: Serial = USB commands, Serial1 = ADDR (TX only), Serial2 = RS485.

namespace board {

#if defined(BOARD_ESP32DEV)
// The same pins as the test master, so the same wiring works.
constexpr int PIN_RS485_TX = 17;
constexpr int PIN_RS485_RX = 16;
constexpr int PIN_RS485_DE = 4;
constexpr int PIN_ADDR_TX  = 25;

#elif defined(BOARD_ESP32S3)
// Free on the DevKitC-1: no strapping, flash, PSRAM or USB pins.
constexpr int PIN_RS485_TX = 17;
constexpr int PIN_RS485_RX = 18;
constexpr int PIN_RS485_DE = 8;
constexpr int PIN_ADDR_TX  = 9;

#else
#error "Set BOARD_ESP32S3 or BOARD_ESP32DEV in platformio.ini"
#endif

}  // namespace board
