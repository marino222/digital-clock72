#pragma once

// Text commands over USB (Serial, 115200). Core 0 only.
//
// One line per command, ended with Enter. Every command gets exactly one reply
// line: "ok", the requested values, or "error <reason>". Nothing else is
// printed, so a script can read the replies line by line.
//
// usb_cmd only calls settings, clock_engine and widget_engine (exception: diag,
// see below). The web UI will call the same functions.
//
// Slice 1 commands (the full set is in README.md, USB commands):
//   layout 2 2              nodes per row, one number per row
//   orient h first first    rows h/v, row 0 first/last, pos 0 first/last
//   rotation 1              display rotation 0..3
//   brightness 70           0..100 %
//   repeat 5                repeat period P in seconds
//   info                    all settings in one line
//
// Slice 2 commands. Curves: linear, ease (ease-in-out), bounce. Ramp and
// curve are optional: without them a change happens at once.
//   wave 90 [ms curve]      wave test pattern, hand 1 at 90 degrees/s. wave 0 stops
//   move 90 180 [ms curve]  all hands to 90 and 180 degrees
//
// Slice 3: one node at a time, by its grid position.
//   diag 1 0 1 / diag all 0 diagnostic screen on (1) or off (0)
//   text 1 0 22°C           text widget. The text is the rest of the line, spaces included
//   clock 1 0               that node back to the clock
//
// usb_cmd calls settings, clock_engine and widget_engine. The one exception:
// diag goes to mailbox::setDiagMode() directly. It is neither a setting nor
// content, and a module of its own would hold one line.
//
// Slice 4: the slave update. Sent by software/slave/tools/bus_update.py.
//   u <size> <crc>          replies "ready", then reads <size> raw bytes (the
//                           gzip image). No byte for 2 s: "error timeout".
//                           Then "crc ok", "round 1/3" .. "round 3/3",
//                           "install", "done". Errors: "error size",
//                           "error memory", "error crc".
// From "ready" to "done" every other command gets "busy". The clock keeps
// running during the upload and stops for the rounds, the install and the wait.

namespace usb_cmd {

// Opens Serial. Called once by main.cpp.
void begin();

// Reads what arrived and runs every complete line. Never waits for input.
// Called in a loop by the control task on core 0.
void poll();

}  // namespace usb_cmd
