#pragma once
#include "protocol.h"   // protocol::ClockInitData, protocol::ClockNodeData

class LGFX;   // the display class from LGFX_Config.hpp. Only its name is needed here

// Draws the two clock hands (core 1). Called by renderer only.
//
// Each hand is drawn once into a small image. Every frame that image is turned
// to its angle in a full-screen buffer, and only the boxes around the hands
// (old and new position) are sent to the display. That keeps 60 FPS.

namespace clock_face {

// Once, from renderer::begin(). Allocates the frame buffer (115 KB) for good.
void begin(LGFX& display);

// New look from CLOCK_INIT: redraws the hand images. Lengths are clamped to
// at most 100 %, thicknesses to 1..40 px. The next draw() sends the full screen.
void configure(const protocol::ClockInitData& init);

// The glass shows something else (another screen, a rotation). The next
// draw() sends the full screen instead of only the boxes around the hands.
void forceFullRedraw();

// Turns both hands to `angles` and sends what changed.
// Angles in 0.1 degree, clockwise from 12 o'clock.
void draw(const protocol::ClockNodeData& angles);

}  // namespace clock_face
