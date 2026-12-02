#pragma once
#include <stdint.h>
#include "mailbox.h"

// The ADDR chain: sends TRUNK(row 0, layout) to node 0. Core 1 only.
//
// Every node passes it on and learns its row, pos and address from it (slave
// README, Addressing). Sent every protocol::ADDR_REPEAT_MS (100 ms), so a node
// that boots late or is plugged in later gets its address within 100 ms.
// A layout change reaches the whole array the same way.

namespace addr_tx {

// Opens Serial1 at protocol::ADDR_BAUD, TX only, on board::PIN_ADDR_TX.
void begin();

// Called every frame by core 1. Sends TRUNK once protocol::ADDR_REPEAT_MS have
// passed since the last one. A frame is ~10 B for the 2x2 and at most 79 B
// (82 ms at 9600 baud). It fits the UART's 128 B hardware buffer and goes out
// in the background: tick() never waits.
void tick(const mailbox::Settings& settings, uint32_t nowMs);

}  // namespace addr_tx
