#include "clock_animator.h"

#include <math.h>
#include <string.h>

namespace clock_animator {

namespace {

using mailbox::Segment;

// One hand: where it is, how fast it turns, and the segment it runs.
struct Hand {
    float   angle;       // degrees, 0..360
    float   speed;       // degrees per second, + = clockwise. 0 during and after TO_ANGLE
    int8_t  segment;     // index of the running segment, -1 = none yet
    int32_t delayMs;     // how late the motion arrived: added to every start time
    // Captured when the running segment started:
    float   fromAngle;   // TO_ANGLE: angle at the start
    float   travel;      // TO_ANGLE: degrees to turn, signed, with direction and extra turns
    float   fromSpeed;   // AT_SPEED: speed at the start
};

Hand                   hands[mailbox::MAX_GRID][mailbox::HANDS];
const mailbox::Motion* motion  = nullptr;
int64_t                lastUs  = 0;
bool                   started = false;   // false until the first step()

// --- Curves: progress 0..1 -> position. 0 -> 0, 1 -> 1 ---

float easeInOut(float p) {   // cubic
    return p < 0.5f ? 4 * p * p * p : 1 - powf(-2 * p + 2, 3) / 2;
}

float bounce(float p) {      // reaches the target, bounces back three times, smaller each time
    const float n = 7.5625f, d = 2.75f;
    if (p < 1 / d)   { return n * p * p; }
    if (p < 2 / d)   { p -= 1.5f / d;   return n * p * p + 0.75f; }
    if (p < 2.5f / d){ p -= 2.25f / d;  return n * p * p + 0.9375f; }
    p -= 2.625f / d;                    return n * p * p + 0.984375f;
}

float curve(mailbox::Curve c, float p) {
    switch (c) {
        case mailbox::CURVE_EASE_IN_OUT: return easeInOut(p);
        case mailbox::CURVE_BOUNCE:      return bounce(p);
        default:                         return p;   // linear, and curves this build does not know
    }
}

float wrap(float deg) {
    deg = fmodf(deg, 360.0f);
    return deg < 0 ? deg + 360.0f : deg;
}

// Degrees from `from` to `to` for a TO_ANGLE segment, signed (+ = clockwise).
float travelFor(const Segment& s, float from) {
    const float cw   = wrap(s.value - from);    // clockwise distance, 0..360
    const float ccw  = cw > 0 ? cw - 360 : 0;   // counterclockwise, -360..0
    const float turn = 360.0f * s.extraTurns;
    switch (s.direction) {
        case mailbox::DIRECTION_CW:  return cw + turn;
        case mailbox::DIRECTION_CCW: return ccw - turn;
        default:                     return cw <= 180 ? cw + turn : ccw - turn;   // shortest
    }
}

// The segments count in ms (millis()), the hands move in µs. Both from esp_timer.
uint32_t toMs(int64_t us) { return uint32_t(us / 1000); }

// Milliseconds since startMs, with the µs as a fraction for smooth movement.
// Negative before the start. Correct across the wrap of millis() after 49 days.
float elapsedMs(uint32_t startMs, int64_t nowUs) {
    return float(int32_t(toMs(nowUs) - startMs)) + float(nowUs % 1000) / 1000.0f;
}

// Progress 0..1 of a segment that started at startMs. Duration 0: done at once.
float progress(const Segment& s, uint32_t startMs, int64_t nowUs) {
    if (s.durationMs == 0) return 1;
    const float p = elapsedMs(startMs, nowUs) / float(s.durationMs);
    return p < 1 ? p : 1;
}

// The segment that runs at nowUs: the last one that has started. -1 if none.
// Segments are in start order and end at the first SEGMENT_NONE.
int8_t activeSegment(const mailbox::HandMotion& hm, int32_t delayMs, int64_t nowUs) {
    int8_t active = -1;
    for (int8_t i = 0; i < mailbox::MAX_SEGMENTS; i++) {
        const Segment& s = hm.segments[i];
        if (s.kind == mailbox::SEGMENT_NONE || elapsedMs(s.startMs + delayMs, nowUs) < 0) break;
        active = i;
    }
    return active;
}

void stepHand(Hand& h, const mailbox::HandMotion& hm, int64_t nowUs, float dt) {
    const int8_t active = activeSegment(hm, h.delayMs, nowUs);

    // A new segment starts from wherever the hand is now.
    if (active != h.segment) {
        h.segment = active;
        if (active >= 0) {
            const Segment& s = hm.segments[active];
            h.fromAngle = h.angle;
            h.fromSpeed = h.speed;
            h.travel    = s.kind == mailbox::SEGMENT_TO_ANGLE ? travelFor(s, h.angle) : 0;
        }
    }

    if (active < 0) {                          // nothing started yet: keep turning as before
        h.angle = wrap(h.angle + h.speed * dt);
        return;
    }

    const Segment& s = hm.segments[active];
    const float    p = curve(s.curve, progress(s, s.startMs + h.delayMs, nowUs));
    if (s.kind == mailbox::SEGMENT_TO_ANGLE) {
        h.speed = 0;
        h.angle = wrap(h.fromAngle + h.travel * p);
    } else {                                   // SEGMENT_AT_SPEED: the curve shapes the ramp
        h.speed = h.fromSpeed + (s.value - h.fromSpeed) * p;
        h.angle = wrap(h.angle + h.speed * dt);
    }
}

}  // namespace

void begin() {
    memset(hands, 0, sizeof(hands));
    for (auto& node : hands) {
        for (Hand& h : node) h.segment = -1;
    }
    motion  = nullptr;
    started = false;
}

void setMotion(const mailbox::Motion& m, int64_t nowUs) {
    motion = &m;
    for (uint8_t i = 0; i < mailbox::MAX_GRID; i++) {
        for (uint8_t k = 0; k < mailbox::HANDS; k++) {
            Hand& h = hands[i][k];
            const Segment& first = m.hands[i][k].segments[0];
            h.segment = -1;
            // Late: shift the whole plan of this hand, so its steps keep their spacing.
            const int32_t lateMs = int32_t(toMs(nowUs) - first.startMs);
            h.delayMs = (first.kind != mailbox::SEGMENT_NONE && lateMs > 0) ? lateMs : 0;
        }
    }
}

void step(int64_t nowUs) {
    const float dt = started ? float(nowUs - lastUs) / 1e6f : 0;
    started = true;
    lastUs  = nowUs;

    for (uint8_t i = 0; i < mailbox::MAX_GRID; i++) {
        for (uint8_t k = 0; k < mailbox::HANDS; k++) {
            Hand& h = hands[i][k];
            if (motion == nullptr) h.angle = wrap(h.angle + h.speed * dt);
            else                   stepHand(h, motion->hands[i][k], nowUs, dt);
        }
    }
}

void toFrame(const grid_map::Map& map, protocol::GlobalClockUpdate& out) {
    memset(&out, 0, sizeof(out));
    for (uint8_t a = 0; a < map.nodeCount; a++) {
        const Hand* node = hands[map.gridIndexOf[a]];
        out.nodes[a].angle1DeciDeg = uint16_t(lroundf(node[0].angle * 10)) % 3600;
        out.nodes[a].angle2DeciDeg = uint16_t(lroundf(node[1].angle * 10)) % 3600;
    }
}

}  // namespace clock_animator
