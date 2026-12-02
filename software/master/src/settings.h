#pragma once
#include <stdint.h>
#include "mailbox.h"

// The user's settings. Core 0 only.
//
// Keeps the values in NVS (the ESP32's key-value store in flash). Every change
// is stored at once and written into the mailbox as mailbox::Settings.
// An NVS write pauses both cores for a few ms: one frame can be late.
//
// Core 1 never includes this file. It reads mailbox::Settings.

namespace settings {

// What the user sets, as stored in NVS.
struct Values {
    uint8_t               rowCount;
    uint8_t               rowLengths[protocol::MAX_ADDR_ROWS];   // nodes per row, as in TRUNK
    mailbox::Orientation  orientation;
    uint8_t               rotation;        // 0..3 = 0/90/180/270 degrees
    uint8_t               brightnessPct;   // 0..100
    uint8_t               repeatS;         // repeat period P, 1..60 s
};

// Without stored values: the 2x2 prototype. Rows horizontal, row 0 at the
// bottom, pos 0 at the left, rotation 90 degrees, 70 %, P = 5 s.
extern const Values DEFAULTS;

enum Result : uint8_t {
    OK = 0,
    ERR_RANGE,       // a value outside its range
    ERR_TOO_BIG      // the grid would have more than mailbox::MAX_GRID positions
};

// Loads the values from NVS, or DEFAULTS if there are none, and writes them
// into the mailbox. Called once by main.cpp, after mailbox::init() and before
// core 1 starts.
void begin();

// Each one checks the value, stores it in NVS and writes the mailbox.
// On an error nothing changes.
Result setLayout(const uint8_t* rowLengths, uint8_t rowCount);   // 1..MAX_ADDR_ROWS rows of 1..MAX_GRID nodes
Result setOrientation(const mailbox::Orientation& orientation);
Result setRotation(uint8_t rotation);
Result setBrightness(uint8_t pct);
Result setRepeat(uint8_t seconds);

// The current values, for `info`.
const Values& get();

// True if `pos` lies on the current grid. For the commands that name a node.
bool onGrid(mailbox::GridPos pos);

// --- No hardware, unit-tested on the PC ---

// Grid width and height for a layout. Rows horizontal: width = the longest
// row, height = the number of rows. Vertical: swapped.
// Returns ERR_TOO_BIG if width * height > mailbox::MAX_GRID.
Result gridSize(const uint8_t* rowLengths, uint8_t rowCount, bool rowsVertical,
                uint8_t* width, uint8_t* height);

// Brightness in % -> PWM duty 0..255, with gamma 2.2 as in the backlight test
// (phase 5.1), so equal steps in % look like equal steps to the eye.
uint8_t brightnessToDuty(uint8_t pct);

// Values -> what core 1 needs.
mailbox::Settings toMailbox(const Values& values);

}  // namespace settings
