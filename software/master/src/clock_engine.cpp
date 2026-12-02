#include "clock_engine.h"

#include <math.h>
#include <string.h>
#include <Arduino.h>
#include "settings.h"

namespace clock_engine {

namespace {

using mailbox::Segment;

// The look of every node: preset 0 of the test master.
// White hour hand, orange minute hand, black face.
constexpr protocol::ClockInitData LOOK = {0xFFFF, 0xFD20, 0x0000, 90, 60, 6, 10};

constexpr float    WAVE_STEP_DEG  = 45;     // offset between neighbouring grid positions
constexpr uint32_t WAVE_SETTLE_MS = 1000;   // turning to the offsets
constexpr uint32_t BRAKE_MS       = 500;    // a running wave stops before a move
constexpr float    MAX_SPEED      = 720;    // degrees per second
constexpr uint32_t MAX_MS         = 60000;

enum Running : uint8_t { RUNNING_NONE, RUNNING_WAVE, RUNNING_MOVE };

// What runs now, so poll() can start it again on a new grid.
Running        running   = RUNNING_NONE;
float          waveSpeed = 0;
float          moveDeg[mailbox::HANDS];
uint32_t       moveMs    = 0;
mailbox::Curve moveCurve = mailbox::CURVE_LINEAR;

uint8_t gridWidth  = 0;
uint8_t gridHeight = 0;

mailbox::Motion motion;   // 9 KB: static, not on the control task's stack

Segment toAngle(float deg, uint32_t startMs, uint32_t ms, mailbox::Curve c) {
    return {mailbox::SEGMENT_TO_ANGLE, c, mailbox::DIRECTION_SHORTEST, 0, deg, startMs, ms};
}

Segment atSpeed(float degPerS, uint32_t startMs, uint32_t rampMs, mailbox::Curve c) {
    return {mailbox::SEGMENT_AT_SPEED, c, mailbox::DIRECTION_SHORTEST, 0, degPerS, startMs, rampMs};
}

// Calls fn(x, y, hands of that position) for every grid position.
template <typename Fn>
void forEachPosition(Fn fn) {
    for (uint8_t y = 0; y < gridHeight; y++) {
        for (uint8_t x = 0; x < gridWidth; x++) {
            fn(x, y, motion.hands[y * gridWidth + x]);
        }
    }
}

void writeLook() {
    for (uint8_t y = 0; y < gridHeight; y++) {
        for (uint8_t x = 0; x < gridWidth; x++) mailbox::setClockInit({x, y}, LOOK);
    }
}

// withOffset: first turn every node to its offset, then start turning.
// Without: only change the speed. The pattern of a running wave stays.
void buildWave(float speed, uint32_t rampMs, mailbox::Curve c, bool withOffset) {
    const uint32_t now = millis();
    memset(&motion, 0, sizeof(motion));
    forEachPosition([&](uint8_t x, uint8_t y, mailbox::HandMotion* hands) {
        const float offset = fmodf((x + y) * WAVE_STEP_DEG, 360);
        const float speeds[mailbox::HANDS] = {speed, -speed / 2};   // hand 2 backwards, half as fast
        for (uint8_t k = 0; k < mailbox::HANDS; k++) {
            Segment* s = hands[k].segments;
            if (withOffset) {
                s[0] = toAngle(offset, now, WAVE_SETTLE_MS, mailbox::CURVE_EASE_IN_OUT);
                s[1] = atSpeed(speeds[k], now + WAVE_SETTLE_MS, rampMs, c);
            } else {
                s[0] = atSpeed(speeds[k], now, rampMs, c);
            }
        }
    });
    mailbox::setMotion(motion);
}

// brake: a wave is running. Stop it smoothly first: TO_ANGLE starts from speed 0.
void buildMove(bool brake) {
    const uint32_t now   = millis();
    const uint32_t start = brake ? now + BRAKE_MS : now;
    memset(&motion, 0, sizeof(motion));
    forEachPosition([&](uint8_t, uint8_t, mailbox::HandMotion* hands) {
        for (uint8_t k = 0; k < mailbox::HANDS; k++) {
            Segment* s = hands[k].segments;
            uint8_t  n = 0;
            if (brake) s[n++] = atSpeed(0, now, BRAKE_MS, mailbox::CURVE_EASE_IN_OUT);
            s[n] = toAngle(moveDeg[k], start, moveMs, moveCurve);
        }
    });
    mailbox::setMotion(motion);
}

// Reads the grid size from the settings. True if it changed.
bool readGridSize() {
    const mailbox::Settings s = settings::toMailbox(settings::get());
    const bool changed = s.gridWidth != gridWidth || s.gridHeight != gridHeight;
    gridWidth  = s.gridWidth;
    gridHeight = s.gridHeight;
    return changed;
}

}  // namespace

void begin() {
    readGridSize();
    writeLook();
}

void poll() {
    if (!readGridSize()) return;
    writeLook();
    // The new grid has other positions: start the current motion again.
    if (running == RUNNING_WAVE) buildWave(waveSpeed, 0, mailbox::CURVE_LINEAR, true);
    if (running == RUNNING_MOVE) buildMove(false);
}

bool clockAt(mailbox::GridPos pos) {
    if (!settings::onGrid(pos)) return false;
    mailbox::setClockInit(pos, LOOK);
    return true;
}

bool wave(float degPerS, uint32_t rampMs, mailbox::Curve curve) {
    if (fabsf(degPerS) > MAX_SPEED || rampMs > MAX_MS) return false;
    const bool withOffset = running != RUNNING_WAVE;
    running   = RUNNING_WAVE;
    waveSpeed = degPerS;
    buildWave(degPerS, rampMs, curve, withOffset);
    return true;
}

bool move(float deg1, float deg2, uint32_t ms, mailbox::Curve curve) {
    if (deg1 < 0 || deg1 >= 360 || deg2 < 0 || deg2 >= 360 || ms > MAX_MS) return false;
    const bool brake = running == RUNNING_WAVE && waveSpeed != 0;
    running    = RUNNING_MOVE;
    moveDeg[0] = deg1;
    moveDeg[1] = deg2;
    moveMs     = ms;
    moveCurve  = curve;
    buildMove(brake);
    return true;
}

}  // namespace clock_engine
