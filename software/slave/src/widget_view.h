#pragma once
#include <stdint.h>
#include "protocol.h"   // protocol::WidgetInitData
#include "mailbox.h"    // mailbox::ElementContent

// Only the names of the display and sprite classes are needed here.
// LGFX_Sprite is an alias in LovyanGFX, so its real class is named.
class LGFX;
namespace lgfx { inline namespace v1 { class LGFX_Sprite; } }
using LGFX_Sprite = lgfx::v1::LGFX_Sprite;

// Draws a widget (core 1). Called by renderer only.
//
// Draws the elements into the frame buffer and sends only the box of a
// changed element. Every element that touches the box is drawn again, so
// overlapping elements get no holes.
//
//   Case                                What happens
//   Unknown element type                Skips the element, draws the rest
//   Unknown font or alignment           FONT_SMALL, ALIGN_MIDDLE_CENTER
//   No content yet, or length 0         Draws nothing for this element
//   Character the font lacks            A gap
//   Text past the screen edge           Cut off. The layout is the master's job

namespace widget_view {

// Once, from renderer::begin(). Borrows the display and the frame buffer.
void begin(LGFX& display, LGFX_Sprite& frame);

// New form from WIDGET_INIT. The next draw() sends the full screen.
void configure(const protocol::WidgetInitData& init);

// The glass shows something else. The next draw() sends the full screen.
void forceFullRedraw();

// Draws the elements whose bit is set in `changed` (bit n = element n).
// A full redraw draws all of them, whatever `changed` says.
void draw(const mailbox::ElementContent content[], uint8_t changed);

}  // namespace widget_view
