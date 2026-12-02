#pragma once
#include <stdint.h>
#include <bitset>
#include "protocol.h"

// Hand-over between the cores, one way: core 0 decides, core 1 sends.
//
// Holds the current state, not messages. Core 0 writes with set...().
// Core 1 calls take() once per frame and copies only what changed.
// A value equal to the stored one changes nothing, so a repeated command
// causes no frame on the bus. The motion is the exception (see setMotion).
//
// Nodes are named by their grid position (x, y), never by their address.
// grid_map translates on core 1. The angles never pass the mailbox: core 0
// writes the motion, clock_animator on core 1 computes the angles from it.

namespace mailbox {

// The grid has at most this many positions. `settings` refuses larger layouts.
constexpr uint8_t MAX_GRID = protocol::TOTAL_MATRIX_NODES;

// --- SETTINGS ---

// Where the ADDR chain's rows and positions sit on the grid.
// All false: rows run horizontally, row 0 at the top, pos 0 at the left.
struct Orientation {
    bool rowsVertical;  // rows run top to bottom instead of left to right
    bool row0Last;      // row 0 is the bottom row (or the right column)
    bool pos0Last;      // pos 0 is the right end (or the bottom end) of its row
};

// What core 1 needs from the settings. `settings` keeps the user's values in
// NVS and writes this. Brightness is already converted (gamma applied).
struct Settings {
    uint8_t               rowCount;
    uint8_t               rowLengths[protocol::MAX_ADDR_ROWS];  // nodes per row, as in TRUNK
    Orientation           orientation;
    uint8_t               gridWidth;    // from layout and orientation, gridWidth * gridHeight <= MAX_GRID
    uint8_t               gridHeight;
    protocol::DisplayData display;      // rotation and PWM duty, ready for CMD_DISPLAY
    uint8_t               repeatS;      // repeat period P in seconds
};

// --- NODES ---

struct GridPos {
    uint8_t x;          // from the left
    uint8_t y;          // from the top
};

// Index into State::grid. Only valid for x < gridWidth and y < gridHeight.
inline uint8_t gridIndex(const Settings& s, GridPos p) { return uint8_t(p.y * s.gridWidth + p.x); }

enum Mode : uint8_t {
    MODE_CLOCK  = 0,    // default
    MODE_WIDGET = 1
};

// Latest content of one widget element. The same layout as on the slave.
struct ElementContent {
    uint8_t len;                               // 0 = empty
    uint8_t data[protocol::MAX_WIDGET_DATA];
};

// Everything one node shows, apart from the angles. The protocol's own structs,
// so `scheduler` copies them into frames unchanged.
struct Node {
    Mode                     mode;
    protocol::ClockInitData  clockInit;
    protocol::WidgetInitData widgetInit;
    ElementContent           content[protocol::MAX_WIDGET_ELEMENTS];
    uint8_t                  diagMode;    // protocol::DiagnosticMode
};

// --- MOTION ---

constexpr uint8_t HANDS        = 2;
constexpr uint8_t MAX_SEGMENTS = 4;

// Angles: 0 = 12 o'clock, clockwise, in degrees.
enum SegmentKind : uint8_t {
    SEGMENT_NONE     = 0,   // unused. The segments after it are ignored too
    SEGMENT_TO_ANGLE = 1,   // value = target angle. durationMs = the way there. Stays at the target
    SEGMENT_AT_SPEED = 2    // value = speed in degrees per second, + = clockwise. durationMs = the ramp
                            // from the current speed. Keeps turning until the next segment starts
};

// Maps progress 0..1 to position. May go past 1 and come back (bounce).
// New curves are added at the end. Each one is a function in clock_animator.
enum Curve : uint8_t {
    CURVE_LINEAR      = 0,
    CURVE_EASE_IN_OUT = 1,
    CURVE_BOUNCE      = 2
};

// SEGMENT_TO_ANGLE only.
enum Direction : uint8_t {
    DIRECTION_SHORTEST = 0,
    DIRECTION_CW       = 1,
    DIRECTION_CCW      = 2
};

// One step of one hand. Starts from wherever the hand is at startMs.
// A segment that starts while the one before is still running cuts it off there.
// SEGMENT_TO_ANGLE starts from speed 0: after a spin, put a short AT_SPEED 0
// ramp in front of it, or the hand brakes hard.
struct Segment {
    SegmentKind kind;
    Curve       curve;
    Direction   direction;   // SEGMENT_TO_ANGLE only
    uint8_t     extraTurns;  // SEGMENT_TO_ANGLE only: full turns on top of the way to the target
    float       value;       // degrees, or degrees per second (see SegmentKind)
    uint32_t    startMs;     // absolute: millis(), the same clock on both cores. Wraps after
                             // 49 days: compare as int32_t(now - startMs), valid within 24 days
    uint32_t    durationMs;  // 0 = at once
};
static_assert(sizeof(Segment) == 16, "Segment: 16 bytes, no padding. The motion exists 3 times");

// The segments of one hand, in order of startMs. After the last one the hand
// stays at its angle (TO_ANGLE) or keeps its speed (AT_SPEED).
struct HandMotion {
    Segment segments[MAX_SEGMENTS];
};

// The whole motion, ~9 KB. A new motion starts from the current angles,
// so it never makes a hand jump. Indexed like State::grid.
struct Motion {
    HandMotion hands[MAX_GRID][HANDS];
};

// --- CORE 1'S COPY ---

struct State {
    Settings settings;
    Node     grid[MAX_GRID];   // index: gridIndex()
    Motion   motion;
};

// What changed since the last take().
struct Changes {
    bool                   settings;
    bool                   motion;
    std::bitset<MAX_GRID>  nodes;    // bit = gridIndex()

    bool any() const { return settings || motion || nodes.any(); }
};

// Sets up the lock and marks everything as changed, so the first take()
// copies it all. Called once by main.cpp before core 1 starts.
void init();

// --- Core 0 ---

// The caller keeps `settings` and `motion` in static memory: Motion is too
// big for a task's stack.
// When gridWidth or gridHeight changes, every node goes back to the clock:
// widget and content cleared, diagnostic off, the clock init stays. The old
// indices point to other positions in the new grid. The motion stays as it is:
// clock_engine writes a new one.
void setSettings(const Settings& settings);
// Always counts as a change. A new motion has new start times anyway.
void setMotion(const Motion& motion);

// Positions outside the grid are ignored.
void setClockInit(GridPos pos, const protocol::ClockInitData& init);    // also sets mode = clock
void setWidgetInit(GridPos pos, const protocol::WidgetInitData& init);  // also sets mode = widget. A new widget clears the content
// Ignored if elementId >= elementCount of the node's widget.
void setElementContent(GridPos pos, uint8_t elementId, const uint8_t* data, uint8_t len);
void setDiagMode(GridPos pos, uint8_t mode);

// --- Core 1 ---

// Copies only the changed parts into `copy`, which core 1 keeps from frame to
// frame, and clears the change marks. Holds the lock for a few µs, up to
// ~0.05 ms when the motion changed.
Changes take(State& copy);

}  // namespace mailbox
