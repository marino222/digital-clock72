#include "clock_face.h"       // own interface

#include "LGFX_Config.hpp"    // LGFX, LGFX_Sprite
#include <algorithm>          // std::min, std::max
#include <cmath>              // floorf, ceilf, sinf, cosf

namespace clock_face {

namespace {

LGFX*       screen = nullptr;   // the display, set by begin()
LGFX_Sprite* frame = nullptr;   // full-screen buffer, borrowed from renderer: drawn into, then sent in parts
float       cx     = 0;         // centre of the face, measured from the screen's edge:
float       cy     = 0;         // 120.0 on the 240 px panel, between pixel 119 and 120
int16_t     radius = 0;         // 120 on the 240 x 240 panel

// One hand, drawn once into its own small image, pointing straight up.
struct Hand {
    LGFX_Sprite image;
    float       pivotX = 0;     // the point the hand turns around: the centre of its
    float       pivotY = 0;     // round base, measured from the image's edge
};

Hand     hand1;
Hand     hand2;
uint16_t bgColor  = TFT_BLACK;  // from CLOCK_INIT. Also the "transparent" colour of the hand images
bool     fullPush = true;       // next draw() sends the full screen (forceFullRedraw())

constexpr uint8_t MAX_LENGTH_PCT = 100;   // a hand never reaches past the face
constexpr uint8_t MAX_THICKNESS  = 40;    // px. Keeps a hand image under ~14 KB
constexpr int16_t MARGIN         = 2;     // px of free space around the hand, for the smoothing when turning

// LovyanGFX takes a pivot and a target as pixel numbers: (x, y) means the
// centre of pixel x, y, i.e. x + 0.5, y + 0.5 measured from the edge. The
// centres here are measured from the edge, so they are handed over 0.5 smaller.
// Without this every hand sits 0.5 px beside its own axis, and two hands
// pointing in opposite directions (3 and 9 o'clock) end up 1 px apart.
constexpr float PIXEL_CENTRE = 0.5f;

// Draws one hand into its image: a bar with round ends, from the pivot upwards.
// Hard edges on purpose: blitHand() smooths them against what really lies
// underneath. An edge smoothed here would be mixed with bgColor and show as a
// light fringe where the hand crosses the other hand.
void createHand(Hand& h, uint8_t lengthPct, uint8_t thickness, uint16_t color) {
    if (lengthPct > MAX_LENGTH_PCT) lengthPct = MAX_LENGTH_PCT;
    if (thickness > MAX_THICKNESS)  thickness = MAX_THICKNESS;
    if (thickness < 1)              thickness = 1;

    const int16_t length = radius * lengthPct / 100;
    const int16_t width  = thickness + 2 * MARGIN;
    const int16_t height = length + thickness + 2 * MARGIN;   // tip + round base + margins

    h.pivotX = width / 2.0f;
    h.pivotY = height - thickness / 2.0f - MARGIN;

    h.image.deleteSprite();                // frees the image of the previous CLOCK_INIT
    h.image.setColorDepth(16);
    h.image.createSprite(width, height);
    h.image.fillScreen(bgColor);
    h.image.fillRoundRect(MARGIN, MARGIN,                  // top left of the bar
                          thickness, length + thickness,   // round base, shaft, round tip
                          thickness / 2, color);           // corner radius: fully round ends
    h.image.setPivot(h.pivotX - PIXEL_CENTRE, h.pivotY - PIXEL_CENTRE);   // turning happens around this point
}

// ---- Per frame ----

// A rectangle on the screen, by its corners. Empty until something is added.
struct Bounds {
    int16_t minX = INT16_MAX, minY = INT16_MAX;
    int16_t maxX = INT16_MIN, maxY = INT16_MIN;

    bool    valid()  const { return maxX >= minX && maxY >= minY; }
    int16_t width()  const { return valid() ? int16_t(maxX - minX + 1) : 0; }
    int16_t height() const { return valid() ? int16_t(maxY - minY + 1) : 0; }

    // Grows to include the point. Rounds outwards, so no part of a pixel is cut off.
    void add(float x, float y) {
        minX = std::min<int16_t>(minX, int16_t(floorf(x)));
        minY = std::min<int16_t>(minY, int16_t(floorf(y)));
        maxX = std::max<int16_t>(maxX, int16_t(ceilf(x)));
        maxY = std::max<int16_t>(maxY, int16_t(ceilf(y)));
    }

    // Grows to also cover `o`.
    void unite(const Bounds& o) {
        if (!o.valid()) return;
        minX = std::min(minX, o.minX);  minY = std::min(minY, o.minY);
        maxX = std::max(maxX, o.maxX);  maxY = std::max(maxY, o.maxY);
    }

    // Grows by p pixels on every side.
    void pad(int16_t p) {
        if (!valid()) return;
        minX -= p;  minY -= p;  maxX += p;  maxY += p;
    }

    // Cuts off whatever lies outside a w x h screen.
    void clampTo(int16_t w, int16_t h) {
        minX = std::max<int16_t>(minX, 0);
        minY = std::max<int16_t>(minY, 0);
        maxX = std::min<int16_t>(maxX, int16_t(w - 1));
        maxY = std::min<int16_t>(maxY, int16_t(h - 1));
    }
};

Bounds last1;   // where each hand was in the previous frame,
Bounds last2;   // so the next frame knows what to erase

constexpr float DEG_PER_DECIDEG = 0.1f;   // the protocol sends 0.1 degree steps

// The box a hand covers when turned to `angle` around the centre.
// Turns the 4 corners of its image and takes the smallest box around them.
Bounds boundsFor(const Hand& h, uint16_t angle) {
    const float rad = angle * DEG_PER_DECIDEG * DEG_TO_RAD;
    const float c = cosf(rad);
    const float s = sinf(rad);

    const float w = h.image.width();
    const float ht = h.image.height();
    const float cornerX[4] = { -h.pivotX, w - h.pivotX, w - h.pivotX, -h.pivotX };   // measured
    const float cornerY[4] = { -h.pivotY, -h.pivotY, ht - h.pivotY, ht - h.pivotY }; // from the pivot

    Bounds b;
    for (int i = 0; i < 4; i++) {
        b.add(cornerX[i] * c - cornerY[i] * s + cx,    // turn the corner,
              cornerX[i] * s + cornerY[i] * c + cy);   // then move the pivot onto the centre
    }
    b.pad(1);   // turning smooths the edge and can touch one pixel outside the exact box
    return b;
}

// Turns the hand image to `angle` and draws it into the frame buffer.
// Pixels in bgColor are skipped, so the hand does not paint a box around itself.
void blitHand(Hand& h, uint16_t angle) {
    h.image.pushRotateZoomWithAA(frame, cx - PIXEL_CENTRE, cy - PIXEL_CENTRE,
                                 angle * DEG_PER_DECIDEG, 1.0f, 1.0f, bgColor);
}

// Erases one box of the frame buffer back to the background.
void restoreRegion(Bounds b) {
    b.clampTo(frame->width(), frame->height());
    if (!b.valid()) return;
    frame->fillRect(b.minX, b.minY, b.width(), b.height(), bgColor);
}

// Sends one box of the frame buffer to the display.
void pushRegion(Bounds b) {
    b.clampTo(frame->width(), frame->height());
    if (!b.valid()) return;
    screen->setClipRect(b.minX, b.minY, b.width(), b.height());   // only this box is sent
    frame->pushSprite(screen, 0, 0);
    screen->clearClipRect();
}

}  // namespace

void begin(LGFX& display, LGFX_Sprite& buffer) {
    screen = &display;
    frame  = &buffer;
    cx     = display.width()  / 2.0f;
    cy     = display.height() / 2.0f;
    radius = display.width()  / 2;
}

void configure(const protocol::ClockInitData& init) {
    bgColor = init.bgColor;                // first: createHand() uses it
    createHand(hand1, init.hand1LengthPct, init.hand1Thickness, init.hand1Color);
    createHand(hand2, init.hand2LengthPct, init.hand2Thickness, init.hand2Color);
    forceFullRedraw();                     // the background may have changed everywhere
}

void forceFullRedraw() {
    fullPush = true;
}

void draw(const protocol::ClockNodeData& angles) {
    const Bounds new1 = boundsFor(hand1, angles.angle1DeciDeg);
    const Bounds new2 = boundsFor(hand2, angles.angle2DeciDeg);

    // 1. Erase the old hands, in the buffer only. The glass does not see it.
    //    Full push: the buffer may still hold hands from before forceFullRedraw(),
    //    so all of it is cleared.
    if (fullPush) {
        frame->fillScreen(bgColor);
    } else {
        restoreRegion(last1);
        restoreRegion(last2);
    }

    // 2. Draw both hands at their new angle. Both, always: erasing one hand's
    //    box may have cut into the other.
    blitHand(hand1, angles.angle1DeciDeg);
    blitHand(hand2, angles.angle2DeciDeg);

    // 3. Send. Per hand: old box + new box, so neither the trail nor the new
    //    position is missed.
    screen->startWrite();                  // one SPI transaction for everything
    if (fullPush) {
        frame->pushSprite(screen, 0, 0);
    } else {
        Bounds push1 = new1;  push1.unite(last1);
        Bounds push2 = new2;  push2.unite(last2);
        pushRegion(push1);
        pushRegion(push2);
    }
    screen->endWrite();

    last1    = new1;
    last2    = new2;
    fullPush = false;
}

}  // namespace clock_face
