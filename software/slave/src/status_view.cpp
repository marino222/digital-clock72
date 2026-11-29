#include "status_view.h"    // own interface

#include <stdio.h>          // snprintf
#include "LGFX_Config.hpp"  // LGFX

namespace status_view {

namespace {

LGFX* screen = nullptr;     // set by begin(). A pointer, because it is filled in later

// Fills the whole screen with `bg` and draws `count` lines of text in the middle.
void drawTextScreen(const char* const lines[], int count, uint16_t fg, uint16_t bg) {
    screen->fillScreen(bg);
    screen->setFont(&fonts::Font4);              // 26 px, as for the widget text in 3.2
    screen->setTextColor(fg, bg);
    screen->setTextDatum(middle_center);         // x/y below mean "the centre of the text"

    const int lineHeight = screen->fontHeight() + 4;
    int y = screen->height() / 2 - (count - 1) * lineHeight / 2;   // the block sits in the middle
    for (int i = 0; i < count; i++) {
        screen->drawString(lines[i], screen->width() / 2, y);
        y += lineHeight;
    }
}

// Line positions of the diagnostic screen, in px from the centre.
// The display is round: lines far from the centre must stay short.
constexpr int NODE_Y        = -34;
constexpr int ROW_POS_Y     =  -6;
constexpr int LOST_Y        =  20;
constexpr int SKIPPED_Y     =  40;
constexpr int COUNTER_WIDTH = 150;   // px. Pads the line with background, so a shorter number
                                     // overwrites a longer one without clearing the screen

// One counter line, drawn over the old one. Yellow if above 0, so a bad node stands out.
void drawCounter(const char* label, uint32_t value, int y) {
    char line[24];
    snprintf(line, sizeof(line), "%s %lu", label, (unsigned long)value);

    screen->setFont(&fonts::Font2);
    screen->setTextDatum(middle_center);
    screen->setTextColor(value == 0 ? TFT_LIGHTGREY : TFT_YELLOW, TFT_BLACK);
    screen->setTextPadding(COUNTER_WIDTH);
    screen->drawString(line, screen->width() / 2, screen->height() / 2 + y);
    screen->setTextPadding(0);               // the other screens draw without padding
}

}  // namespace

void begin(LGFX& display) {
    screen = &display;
}

void drawVersionError(uint8_t received) {
    char a[20], b[20];
    snprintf(a, sizeof(a), "Protocol v%u", received);
    snprintf(b, sizeof(b), "expected v%u", protocol::PROTOCOL_VERSION);
    const char* lines[] = {a, b};
    drawTextScreen(lines, 2, TFT_WHITE, TFT_RED);   // red screen: see software/README.md
}

void drawNoAddress() {
    const char* lines[] = {"No address"};
    drawTextScreen(lines, 1, TFT_RED, TFT_BLACK);
}

void drawDiagnostics(const mailbox::NodeAddress& address, uint32_t lost, uint32_t skipped) {
    // No "·" between row and pos: it is not in the built-in fonts.
    char node[20], rowPos[24];
    snprintf(node,   sizeof(node),   "Node #%u",       address.slot);
    snprintf(rowPos, sizeof(rowPos), "Row %u  Pos %u", address.row, address.pos);

    const int cx = screen->width()  / 2;
    const int cy = screen->height() / 2;

    screen->fillScreen(TFT_BLACK);
    screen->setTextDatum(middle_center);

    screen->setFont(&fonts::Font4);             // 26 px: the number you look for
    screen->setTextColor(TFT_WHITE, TFT_BLACK);
    screen->drawString(node, cx, cy + NODE_Y);

    screen->setFont(&fonts::Font2);             // 16 px: the rest
    screen->setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    screen->drawString(rowPos, cx, cy + ROW_POS_Y);

    updateCounters(lost, skipped);
}

void updateCounters(uint32_t lost, uint32_t skipped) {
    drawCounter("lost",    lost,    LOST_Y);
    drawCounter("skipped", skipped, SKIPPED_Y);
}

void drawWaiting() {
    const char* lines[] = {"..."};
    drawTextScreen(lines, 1, TFT_WHITE, TFT_BLACK);
}

}  // namespace status_view
