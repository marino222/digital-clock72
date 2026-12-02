#pragma once
#include <stdint.h>
#include "grid_map.h"
#include "mailbox.h"

// Clock mode: where every hand is now. Core 1, no hardware.
//
// Runs the motion that clock_engine wrote into the mailbox (segments, see
// mailbox.h). Keeps the angle and the speed of every hand, so a new motion
// always starts where the hands are: a hand never jumps.
//
// Does not decide anything and never reads the clock: the time comes in as
// nowUs (esp_timer). The segments' start times use millis(), which is the
// same clock in ms.

namespace clock_animator {

// All hands at 0 degrees, standing still. Called once before the first frame.
void begin();

// A new motion arrived (mailbox::Changes::motion). Every hand continues from
// its current angle and speed. If a hand's first segment should have started
// already, its whole plan shifts to start at nowUs: it runs a few ms late,
// keeps the spacing of its steps, and the hand does not jump.
// Keeps a reference: `motion` must stay valid until the next setMotion().
// Core 1's mailbox copy does.
void setMotion(const mailbox::Motion& motion, int64_t nowUs);

// Moves every hand on to nowUs. Called once per frame.
void step(int64_t nowUs);

// Writes the angles into CLOCK_UPDATE, sorted by address. Slots without a node
// get 0. Also for nodes in widget mode: when they switch back to the clock,
// their hands are already right.
void toFrame(const grid_map::Map& map, protocol::GlobalClockUpdate& out);

}  // namespace clock_animator
