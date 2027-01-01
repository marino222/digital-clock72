#pragma once
#include "protocol.h"   // protocol::ClockInitData, protocol::ClockNodeData

// Only the names of the display and sprite classes are needed here.
// LGFX_Sprite is an alias in LovyanGFX, so its real class is named.
class LGFX;
namespace lgfx { inline namespace v1 { class LGFX_Sprite; } }
using LGFX_Sprite = lgfx::v1::LGFX_Sprite;

// Draws the two clock hands (core 1). Called by renderer only.
//
// Each hand is drawn once into a small image. Every frame that image is turned
// to its angle in a full-screen buffer, and only the boxes around the hands
// (old and new position) are sent to the display. That keeps 60 FPS.
// A full push takes ~25 ms, longer than one frame.
//
// The buffer (115 KB) is allocated once at boot and shared with widget_view:
// a new allocation per mode switch could fail on split-up RAM.

namespace clock_face {

// Once, from renderer::begin(). Borrows the display and the frame buffer.
// The buffer is shared with widget_view: a full push clears all of it first.
void begin(LGFX& display, LGFX_Sprite& frame);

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
