#include "renderer.h"       // own interface

#include <Arduino.h>        // delayMicroseconds, millis
#include "LGFX_Config.hpp"  // LGFX, the display class
#include "board.h"          // DEFAULT_ROTATION
#include "mailbox.h"        // mailbox::take(), mailbox::State
#include "backlight.h"      // backlight::set()
#include "diagnostics.h"    // diagnostics::lost(), skipped()
#include "status_view.h"    // status_view::draw...()
#include "clock_face.h"     // clock_face::configure(), forceFullRedraw(), draw()
#include "widget_view.h"    // widget_view::configure(), forceFullRedraw(), draw()

namespace renderer {

namespace {

// The screens, in priority order (README, data flow).
enum Screen : uint8_t {
    SCREEN_UPDATE,        // 0: firmware update
    SCREEN_VERSION,       // 1: "Protocol vX, expected vY"
    SCREEN_NO_ADDRESS,    // 2: "No address"
    SCREEN_DIAGNOSTICS,   // 3: node, row, pos, counters
    SCREEN_CLOCK,         // 4: clock hands
    SCREEN_WIDGET,        // 4: widget
    SCREEN_WAITING,       // 5: "..."
    SCREEN_NONE           // nothing drawn yet, so the first draw() always draws
};

constexpr uint32_t COUNTER_INTERVAL_MS = 1000;   // diagnostic screen: counters at most once per second

LGFX            display;                 // owned here, lent to the views
LGFX_Sprite     frame;                   // full-screen buffer, lent to clock_face and widget_view
mailbox::State  state;                   // our copy of the mailbox, filled by take()
Screen          shown = SCREEN_NONE;     // what is on the glass right now

uint32_t shownLost        = 0;           // counter values on the glass, so an
uint32_t shownSkipped     = 0;           // unchanged value is not redrawn
uint32_t lastCounterCheck = 0;           // millis() of the last check

// Update state on the glass. Only the percent changed: redraw the bar alone.
mailbox::UpdateState shownUpdate = mailbox::UPDATE_IDLE;

// The priority table: the first condition that is true wins.
Screen pickScreen(const mailbox::State& s) {
    if (s.update.state != mailbox::UPDATE_IDLE)       return SCREEN_UPDATE;
    if (s.badVersion != 0)                            return SCREEN_VERSION;
    if (!s.address.valid)                             return SCREEN_NO_ADDRESS;
    if (s.diagMode == protocol::DIAG_SHOW_ADDRESS)    return SCREEN_DIAGNOSTICS;
    if (s.mode == mailbox::MODE_CLOCK && s.haveAngles) return SCREEN_CLOCK;
    if (s.mode == mailbox::MODE_WIDGET)               return SCREEN_WIDGET;
    return SCREEN_WAITING;
}

// Draws the diagnostic screen in full and remembers the counters on it.
void drawDiagnostics() {
    shownLost        = diagnostics::lost();
    shownSkipped     = diagnostics::skipped();
    lastCounterCheck = millis();
    status_view::drawDiagnostics(state.address, shownLost, shownSkipped);
}

// Once per second on the diagnostic screen: redraws the counters if one changed.
void refreshCounters() {
    if (millis() - lastCounterCheck < COUNTER_INTERVAL_MS) return;
    lastCounterCheck = millis();

    const uint32_t lost    = diagnostics::lost();
    const uint32_t skipped = diagnostics::skipped();
    if (lost == shownLost && skipped == shownSkipped) return;   // nothing new: the glass stays still

    shownLost    = lost;
    shownSkipped = skipped;
    status_view::updateCounters(lost, skipped);
}

// Switches to `screen`: the glass shows something else, so draw it in full.
void enter(Screen screen) {
    switch (screen) {
        case SCREEN_UPDATE:
            status_view::drawUpdate(state.update);
            shownUpdate = state.update.state;
            break;
        case SCREEN_VERSION:     status_view::drawVersionError(state.badVersion); break;
        case SCREEN_NO_ADDRESS:  status_view::drawNoAddress();                    break;
        case SCREEN_DIAGNOSTICS: drawDiagnostics();                               break;
        case SCREEN_CLOCK:
            clock_face::forceFullRedraw();       // the glass shows another screen: send all of it
            clock_face::draw(state.angles);
            break;
        case SCREEN_WIDGET:
            widget_view::forceFullRedraw();      // the glass shows another screen: send all of it
            widget_view::draw(state.content, 0xFF);
            break;
        default:                 status_view::drawWaiting();                      break;
    }
}

// The screen stays the same, but its content may have changed.
void update(Screen screen, uint16_t changed) {
    switch (screen) {
        case SCREEN_UPDATE:
            if (!(changed & mailbox::CHANGED_UPDATE)) break;
            if (state.update.state == shownUpdate) {
                status_view::updateProgress(state.update.percent);   // the bar moved, nothing else
            } else {
                status_view::drawUpdate(state.update);                // e.g. receiving -> ready
                shownUpdate = state.update.state;
            }
            break;
        case SCREEN_VERSION:
            if (changed & mailbox::CHANGED_VERSION) status_view::drawVersionError(state.badVersion);
            break;
        case SCREEN_DIAGNOSTICS:
            if (changed & mailbox::CHANGED_ADDRESS) drawDiagnostics();
            break;
        case SCREEN_CLOCK:
            if (changed & (mailbox::CHANGED_ANGLES | mailbox::CHANGED_CLOCK_INIT)) {
                clock_face::draw(state.angles);
            }
            break;
        case SCREEN_WIDGET:
            // A new init has set a full redraw in configure(). Otherwise only
            // the elements whose content changed.
            if (changed & (mailbox::CHANGED_CONTENT | mailbox::CHANGED_WIDGET_INIT)) {
                widget_view::draw(state.content, state.contentChanged);
            }
            break;
        default:
            break;                               // "No address" and "..." never change
    }
}

}  // namespace

void begin() {
    display.init();
    display.setRotation(DEFAULT_ROTATION);   // until the first CMD_DISPLAY
    display.fillScreen(TFT_BLACK);
    // Allocated once and kept: allocating 115 KB again on every mode switch
    // could split the RAM into pieces too small for it.
    frame.setColorDepth(16);                 // RGB565, the same as the display
    frame.createSprite(display.width(), display.height());

    status_view::begin(display);
    clock_face::begin(display, frame);
    widget_view::begin(display, frame);
}

void draw() {
    // take() always copies the state. It returns false if nothing changed.
    const bool changed = mailbox::take(state);

    if (changed) {
        // state.display is {0, 0} until the first CMD_DISPLAY. It is only applied
        // when CHANGED_DISPLAY is set, so the boot defaults stay until then.
        if (state.changed & mailbox::CHANGED_DISPLAY) {
            backlight::set(state.display.brightness);
            display.setRotation(state.display.rotation & 3);   // & 3: only 0..3, 4..7 would mirror
            shown = SCREEN_NONE;             // rotated: everything has to be redrawn
        }

        // New hand images, also when the mode just switched to the clock: an
        // all-zero CLOCK_INIT equals the boot state, so store() never flags it.
        const bool switchedToClock = (state.changed & mailbox::CHANGED_MODE) &&
                                     state.mode == mailbox::MODE_CLOCK;
        if ((state.changed & mailbox::CHANGED_CLOCK_INIT) || switchedToClock) {
            clock_face::configure(state.clockInit);
        }

        // The same for the widget. A widget after the clock may have the same init
        // as before, so store() does not flag it, but the glass shows the clock.
        const bool switchedToWidget = (state.changed & mailbox::CHANGED_MODE) &&
                                      state.mode == mailbox::MODE_WIDGET;
        if ((state.changed & mailbox::CHANGED_WIDGET_INIT) || switchedToWidget) {
            widget_view::configure(state.widgetInit);
        }
    }

    // The first draw() always draws: without a master nothing ever changes.
    const Screen next = pickScreen(state);
    if (next != shown) {
        enter(next);
        shown = next;
    } else if (changed) {
        update(shown, state.changed);
    }

    if (shown == SCREEN_DIAGNOSTICS) refreshCounters();

    if (!changed) delayMicroseconds(200);    // nothing new: let core 0 have the lock
}

}  // namespace renderer
