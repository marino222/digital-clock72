#pragma once
#include <stdint.h>
#include "mailbox.h"

// Clock mode: decides what the hands do and when. Core 0.
//
// Writes the clock look (CLOCK_INIT) of every node and the motion into the
// mailbox. Never sees the angles: clock_animator on core 1 runs the motion.
//
// v1 has two motions:
//   wave   test pattern: shows ramps, sync and orientation in one movement.
//          Not part of the real clock (a motion: mailbox.h, MOTION)
//   move   all hands to fixed angles
// The real clock (digits at every minute) comes later, built the same way.

namespace clock_engine {

// Writes the look to every node. The hands stand still at 0 degrees.
// Called once by main.cpp, after settings::begin().
void begin();

// Called in the control task loop. Notices a change of the grid size and then
// writes the look to every node again and restarts the current motion.
void poll();

// The node at `pos` back to the clock, e.g. after a widget. Writes its look
// again: CLOCK_INIT also switches the mode. Its hands are already right, they
// kept turning under the widget. False if pos is outside the grid.
bool clockAt(mailbox::GridPos pos);

// Wave: each node first turns to an offset of (x + y) * 45 degrees (1 s,
// ease-in-out), then hand 1 turns at degPerS, hand 2 backwards at half of it.
// If a wave is already running, only the speed changes: within rampMs, along
// `curve`. rampMs = 0: at once. degPerS = 0 stops.
// False if degPerS is outside -720..720 or rampMs above 60000.
bool wave(float degPerS, uint32_t rampMs, mailbox::Curve curve);

// All hands to deg1 (hand 1) and deg2 (hand 2), the shortest way, within ms
// along `curve`. Ends a wave: a turning wave first brakes to 0 within 0.5 s,
// because a move starts from speed 0 (mailbox.h, Segment).
// False if an angle is outside 0..359 or ms above 60000.
bool move(float deg1, float deg2, uint32_t ms, mailbox::Curve curve);

}  // namespace clock_engine
