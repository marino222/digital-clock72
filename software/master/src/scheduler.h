#pragma once
#include <stddef.h>
#include <stdint.h>
#include "grid_map.h"
#include "mailbox.h"

// Picks the frames for the gap after CLOCK_UPDATE. Core 1, no hardware,
// unit-tested on the PC.
//
// Order in every frame:
//   1. changes: every node or setting that changed since it was last sent
//   2. repeats: a cursor walks through the nodes, one pass takes P
// At most BUDGET_BYTES per frame. What does not fit goes out in the next frame.
//
// Slice 2 sends CLOCK_INIT (unicast) and CMD_DISPLAY (broadcast).
// Slice 3 adds WIDGET_INIT, the element texts and CMD_DIAGNOSTIC.

namespace scheduler {

constexpr size_t BUDGET_BYTES = 1000;   // of 1,667 B per frame at 1 Mbaud. CLOCK_UPDATE takes 296

// Sends one frame. bus_tx::send() on the ESP32, a recorder in the tests.
// The payload is only valid during the call.
using SendFn = void (*)(protocol::CommandType cmd, uint8_t target,
                        const void* payload, size_t payloadLen);

// Everything counts as changed: the first frames after begin() send it all.
void begin();

// Everything counts as changed again. After a slave update (slice 4).
void markAll();

// Called once per frame, after CLOCK_UPDATE.
// `changes` is what mailbox::take() returned for this frame. A settings change
// marks every node and CMD_DISPLAY: the layout may have moved the addresses.
void fill(const mailbox::Changes& changes, const mailbox::State& state,
          const grid_map::Map& map, uint32_t nowMs, SendFn send);

}  // namespace scheduler
