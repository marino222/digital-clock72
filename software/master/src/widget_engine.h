#pragma once
#include "mailbox.h"

// Widget mode: builds the widget of one node. Core 0.
//
// Writes WIDGET_INIT (the form) and the element texts into the mailbox.
// The slave only draws elements; what a widget means is decided here.
//
// v1 has one widget: one text in the middle, white on black. The font follows
// the text length, so a short text is as big as possible:
//   up to 4 characters   FONT_HUGE      up to 10   FONT_MEDIUM
//   up to 6              FONT_LARGE     more       FONT_SMALL
// A new text in the same font class changes only the element's content: the
// slave redraws that element, not the whole screen.

namespace widget_engine {

// Shows `text` (UTF-8, ends with 0) on the node at `pos`.
// False if pos is outside the grid or the text is longer than
// protocol::MAX_WIDGET_DATA bytes (a degree sign or an umlaut counts 2).
bool text(mailbox::GridPos pos, const char* text);

}  // namespace widget_engine
