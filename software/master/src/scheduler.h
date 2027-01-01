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
// What a node gets, unicast, on a change and on every repeat:
//   clock mode    CLOCK_INIT                                  then CMD_DIAGNOSTIC
//   widget mode   WIDGET_INIT, one WIDGET_UPDATE per element, then CMD_DIAGNOSTIC
// Only the init of the node's own mode: the same CLOCK_INIT also switches a
// widget node back, and the slave cannot tell a repeat from a switch.
// The slave ignores what equals its state, so repeats cause no redraw.
// CMD_DISPLAY goes out as a broadcast, once per P.
//
// Why repeats: the slave never transmits, so a node that reboots only gets its
// state back from a repeat.
//
// Timing: 1 Mbaud carries 1,667 B per 16.7 ms frame. CLOCK_UPDATE takes 296 B,
// this module at most 1,000 B, so ~25 % of the frame stays free.
//   Repeats for 72 nodes                   ~100 B per frame
//   72 nodes switch to the clock           2 frames
//   72 nodes switch to widgets (~410 B)    ~30 frames, 0.5 s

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
