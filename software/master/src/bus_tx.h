#pragma once
#include <stddef.h>
#include <stdint.h>
#include "protocol.h"

// RS485: builds the frames and puts them on the bus. Core 1 only.
//
// Owns the sequence counter: every frame gets the next number, so a slave
// counts a gap as `lost` (diagnostic screen).
// Serial2 has a 2 KB send buffer: CLOCK_UPDATE plus the 1,000 B budget fit,
// so writing never blocks core 1. DE is held high: the master always transmits.

namespace bus_tx {

// Opens Serial2 at protocol::RS485_BAUD on the pins in board.h.
void begin();

// Broadcast CLOCK_UPDATE. Called first in every frame.
void sendClockUpdate(const protocol::GlobalClockUpdate& update);

// Any other frame. target = address, or protocol::GLOBAL_BROADCAST_ID.
// The same signature as scheduler::SendFn.
void send(protocol::CommandType cmd, uint8_t target, const void* payload, size_t payloadLen);

// A finished frame as it is, without a sequence number. For update_tx: update
// frames have their own frozen format (protocol.h, FIRMWARE UPDATE).
void sendRaw(const uint8_t* frame, size_t len);

// Waits until every byte is on the wire.
void flush();

}  // namespace bus_tx
