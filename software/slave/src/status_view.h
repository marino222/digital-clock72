#pragma once
#include <stdint.h>
#include "mailbox.h"   // mailbox::NodeAddress

class LGFX;            // the display class, from LGFX_Config.hpp

// Draws the text screens (core 1). renderer decides which one, this module only draws.
// Each draw...() call fills the whole screen. updateCounters() does not.

namespace status_view {

// Remembers the display. renderer owns it and passes it in once.
void begin(LGFX& display);

void drawVersionError(uint8_t received);                  // red: "Protocol vX" / "expected vY"
void drawNoAddress();                                     // "No address" in red
// Diagnostic screen: "Node #slot" large, row, pos, the two counters and the
// firmware version small.
void drawDiagnostics(const mailbox::NodeAddress& address, uint32_t lost, uint32_t skipped);
// Rewrites only the two counter lines, in place. No blink. Call while the
// diagnostic screen is shown.
void updateCounters(uint32_t lost, uint32_t skipped);
void drawWaiting();                                       // "...", the firmware version below

// Update screen: "Update", then a progress bar, "ready", "failed" or "too big".
void drawUpdate(const mailbox::UpdateStatus& status);
// Redraws only the bar and the percent, in place. Call while drawUpdate() shows
// UPDATE_RECEIVING.
void updateProgress(uint8_t percent);

}  // namespace status_view
