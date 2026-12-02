#include "mailbox.h"

#include <string.h>
#include <freertos/FreeRTOS.h>

namespace mailbox {

namespace {

State   shared;    // written by core 0, copied by core 1. Only touched under `lock`
Changes pending;   // what changed since the last take(). Only touched under `lock`

// A spinlock: a core that finds it taken waits in a loop instead of sleeping,
// so core 1 never misses a frame. Every block under it is a few µs at most.
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

// Holds the lock for one block and releases it on every way out.
// Always give it a name (`Guard g;`). `Guard{};` unlocks again at the `;`.
struct Guard {
    Guard()  { portENTER_CRITICAL(&lock); }
    ~Guard() { portEXIT_CRITICAL(&lock); }
};

// Stores `value` only if it differs from what is stored. Returns true if it did.
// Only for types without padding bytes: memcmp compares those too.
template <typename T>
bool store(T& target, const T& value) {
    if (memcmp(&target, &value, sizeof(T)) == 0) return false;
    target = value;
    return true;
}

// Index of `pos` in the grid, or -1 if it lies outside. Call with the lock held.
int indexOf(GridPos pos) {
    const Settings& s = shared.settings;
    if (pos.x >= s.gridWidth || pos.y >= s.gridHeight) return -1;
    return gridIndex(s, pos);
}

// After a change of the grid size: every node back to the clock. The clock
// init stays. Call with the lock held.
void resetNodes() {
    for (Node& n : shared.grid) {
        n.mode = MODE_CLOCK;
        memset(&n.widgetInit, 0, sizeof(n.widgetInit));
        memset(n.content, 0, sizeof(n.content));
        n.diagMode = 0;
    }
    pending.nodes.set();
}

}  // namespace

void init() {
    Guard g;
    // `shared` starts as zeros (a static). Not `shared = State{}`: that would
    // build a 40 KB temporary on the stack.
    pending.settings = true;
    pending.motion   = true;
    pending.nodes.set();
}

void setSettings(const Settings& settings) {
    Guard g;
    const bool resized = settings.gridWidth  != shared.settings.gridWidth ||
                         settings.gridHeight != shared.settings.gridHeight;
    if (!store(shared.settings, settings)) return;
    pending.settings = true;
    if (resized) resetNodes();
}

void setMotion(const Motion& motion) {
    Guard g;
    shared.motion  = motion;
    pending.motion = true;
}

void setClockInit(GridPos pos, const protocol::ClockInitData& init) {
    Guard g;
    const int i = indexOf(pos);
    if (i < 0) return;
    Node& n = shared.grid[i];
    const bool initChanged = store(n.clockInit, init);
    const bool modeChanged = store(n.mode, MODE_CLOCK);
    if (initChanged || modeChanged) pending.nodes.set(i);
}

void setWidgetInit(GridPos pos, const protocol::WidgetInitData& init) {
    Guard g;
    const int i = indexOf(pos);
    if (i < 0) return;
    Node& n = shared.grid[i];
    // Only a new widget clears the content. The same widget again keeps it.
    const bool initChanged = store(n.widgetInit, init);
    if (initChanged) memset(n.content, 0, sizeof(n.content));
    const bool modeChanged = store(n.mode, MODE_WIDGET);
    if (initChanged || modeChanged) pending.nodes.set(i);
}

void setElementContent(GridPos pos, uint8_t elementId, const uint8_t* data, uint8_t len) {
    if (len > protocol::MAX_WIDGET_DATA) len = protocol::MAX_WIDGET_DATA;

    // Built in full, with zeros after `len`, so the compare in store() is exact.
    ElementContent c{};
    c.len = len;
    memcpy(c.data, data, len);

    Guard g;
    const int i = indexOf(pos);
    if (i < 0) return;
    Node& n = shared.grid[i];
    if (elementId >= n.widgetInit.elementCount) return;   // not part of this widget
    if (store(n.content[elementId], c)) pending.nodes.set(i);
}

void setDiagMode(GridPos pos, uint8_t mode) {
    Guard g;
    const int i = indexOf(pos);
    if (i < 0) return;
    if (store(shared.grid[i].diagMode, mode)) pending.nodes.set(i);
}

Changes take(State& copy) {
    Guard g;
    const Changes c = pending;
    if (c.settings) copy.settings = shared.settings;
    if (c.motion)   copy.motion   = shared.motion;
    for (uint8_t i = 0; i < MAX_GRID; i++) {
        if (c.nodes[i]) copy.grid[i] = shared.grid[i];
    }
    pending = Changes{};
    return c;
}

}  // namespace mailbox
