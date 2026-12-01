#include "status_view.h"    // own interface

#include <stdio.h>          // snprintf
#include "LGFX_Config.hpp"  // LGFX

// Set by tools/build_stamp.py on every build (platformio.ini). The fallback
// only keeps an editor without the build flags quiet.
#ifndef BUILD_DATE
#define BUILD_DATE 0
#define BUILD_TIME 0
#endif

namespace status_view {

namespace {

LGFX* screen = nullptr;     // set by begin(). A pointer, because it is filled in later

// The firmware version: build time as "2026-12-01 21:49". After an update
// it tells at a glance which nodes run the new firmware.
void versionText(char* out, size_t size) {
    snprintf(out, size, "%04d-%02d-%02d %02d:%02d",
             BUILD_DATE / 10000, BUILD_DATE / 100 % 100, BUILD_DATE % 100,
             BUILD_TIME / 100, BUILD_TIME % 100);
}

// The version in small grey text, `y` px below the centre.
void drawVersion(int y) {
    char version[20];
    versionText(version, sizeof(version));
    screen->setFont(&fonts::Font2);
    screen->setTextDatum(middle_center);
    screen->setTextColor(TFT_DARKGREY, TFT_BLACK);
    screen->drawString(version, screen->width() / 2, screen->height() / 2 + y);
}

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
constexpr int VERSION_Y     =  66;   // diagnostic and waiting screen
constexpr int COUNTER_WIDTH = 150;   // px. Pads the line with background, so a shorter number
                                     // overwrites a longer one without clearing the screen

// Update screen: the bar sits below the centre, the percent below the bar.
constexpr int BAR_WIDTH   = 140;
constexpr int BAR_HEIGHT  = 16;
constexpr int BAR_Y       = 6;       // top edge, px below the centre
constexpr int PERCENT_Y   = 44;
constexpr int TITLE_Y     = -26;
constexpr int RESULT_Y    = 16;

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
    drawVersion(VERSION_Y);
}

void updateCounters(uint32_t lost, uint32_t skipped) {
    drawCounter("lost",    lost,    LOST_Y);
    drawCounter("skipped", skipped, SKIPPED_Y);
}

void drawWaiting() {
    const char* lines[] = {"..."};
    drawTextScreen(lines, 1, TFT_WHITE, TFT_BLACK);
    drawVersion(VERSION_Y);
}

void drawUpdate(const mailbox::UpdateStatus& status) {
    const int cx = screen->width()  / 2;
    const int cy = screen->height() / 2;

    screen->fillScreen(TFT_BLACK);
    screen->setFont(&fonts::Font4);
    screen->setTextDatum(middle_center);
    screen->setTextColor(TFT_WHITE, TFT_BLACK);
    screen->drawString("Update", cx, cy + TITLE_Y);

    // The result word below the title. Green: waits for the install. Red: needs a new try.
    const char* result = nullptr;
    uint16_t    color  = TFT_RED;
    switch (status.state) {
        case mailbox::UPDATE_RECEIVING:
            screen->drawRect(cx - BAR_WIDTH / 2, cy + BAR_Y, BAR_WIDTH, BAR_HEIGHT, TFT_WHITE);
            updateProgress(status.percent);
            return;
        case mailbox::UPDATE_READY:   result = "ready";   color = TFT_GREEN; break;
        case mailbox::UPDATE_FAILED:  result = "failed";  break;
        case mailbox::UPDATE_TOO_BIG: result = "too big"; break;
        default: return;
    }
    screen->setTextColor(color, TFT_BLACK);
    screen->drawString(result, cx, cy + RESULT_Y);
}

void updateProgress(uint8_t percent) {
    if (percent > 100) percent = 100;
    const int cx = screen->width()  / 2;
    const int cy = screen->height() / 2;

    // Inside the outline: the done part white, the rest black. The rest is
    // drawn too, because the bar goes back to 0 if the image has to be collected again.
    const int x     = cx - BAR_WIDTH / 2 + 2;
    const int y     = cy + BAR_Y + 2;
    const int inner = BAR_WIDTH - 4;
    const int done  = inner * percent / 100;
    screen->fillRect(x,        y, done,         BAR_HEIGHT - 4, TFT_WHITE);
    screen->fillRect(x + done, y, inner - done, BAR_HEIGHT - 4, TFT_BLACK);

    char text[8];
    snprintf(text, sizeof(text), "%u %%", percent);
    screen->setFont(&fonts::Font2);
    screen->setTextDatum(middle_center);
    screen->setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    screen->setTextPadding(60);              // "100 %" over "99 %" without leftovers
    screen->drawString(text, cx, cy + PERCENT_Y);
    screen->setTextPadding(0);
}

}  // namespace status_view
