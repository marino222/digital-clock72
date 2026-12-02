#include "scheduler.h"

#include <bitset>
#include <string.h>

namespace scheduler {

namespace {

using Nodes = std::bitset<protocol::TOTAL_MATRIX_NODES>;   // one bit per address

Nodes changed;              // to send because something changed
Nodes repeat;               // to send because the cursor reached them
bool  displayChanged = false;
bool  displayRepeat  = false;

uint8_t  cursor       = 0;  // next address the repeat walks to
uint32_t nextRepeatMs = 0;
bool     repeatTimed  = false;   // false until the first fill(): the cursor starts then

// Bytes a frame with this payload takes on the bus, worst case.
size_t frameBytes(size_t payloadLen) {
    return protocol::cobsMaxEncoded(protocol::FRAME_OVERHEAD + payloadLen);
}

// Elements of a widget that really exist, at most MAX_WIDGET_ELEMENTS.
uint8_t elementCount(const mailbox::Node& node) {
    const uint8_t n = node.widgetInit.elementCount;
    return n < protocol::MAX_WIDGET_ELEMENTS ? n : protocol::MAX_WIDGET_ELEMENTS;
}

// Bus bytes for everything one node gets (header, scheduler.h).
size_t nodeBytes(const mailbox::Node& node) {
    size_t bytes = frameBytes(sizeof(protocol::DiagnosticData));
    if (node.mode == mailbox::MODE_CLOCK) return bytes + frameBytes(sizeof(node.clockInit));
    bytes += frameBytes(protocol::widgetInitLen(elementCount(node)));
    for (uint8_t e = 0; e < elementCount(node); e++) bytes += frameBytes(1 + node.content[e].len);
    return bytes;
}

// Everything one node gets, or nothing: a node never goes out half.
// Returns false if it did not fit into the budget left.
bool sendNode(uint8_t address, const mailbox::State& state, const grid_map::Map& map,
              size_t& budget, SendFn send) {
    const mailbox::Node& node  = state.grid[map.gridIndexOf[address]];
    const size_t         bytes = nodeBytes(node);
    if (bytes > budget) return false;

    if (node.mode == mailbox::MODE_CLOCK) {
        send(protocol::CMD_CLOCK_INIT, address, &node.clockInit, sizeof(node.clockInit));
    } else {
        const uint8_t n = elementCount(node);
        send(protocol::CMD_WIDGET_INIT, address, &node.widgetInit, protocol::widgetInitLen(n));
        for (uint8_t e = 0; e < n; e++) {
            protocol::WidgetUpdateData u{};
            u.elementId = e;
            memcpy(u.data, node.content[e].data, node.content[e].len);
            send(protocol::CMD_WIDGET_UPDATE, address, &u, 1 + node.content[e].len);
        }
    }
    const protocol::DiagnosticData diag{node.diagMode};
    send(protocol::CMD_DIAGNOSTIC, address, &diag, sizeof(diag));
    budget -= bytes;
    return true;
}

bool sendDisplay(const mailbox::State& state, size_t& budget, SendFn send) {
    const size_t bytes = frameBytes(sizeof(state.settings.display));
    if (bytes > budget) return false;
    send(protocol::CMD_DISPLAY, protocol::GLOBAL_BROADCAST_ID,
         &state.settings.display, sizeof(state.settings.display));
    budget -= bytes;
    return true;
}

// Sends display and nodes from one set, in address order, until the budget
// runs out. Clears what was sent. False if the budget ran out.
bool drain(Nodes& nodes, bool& display, const mailbox::State& state,
           const grid_map::Map& map, size_t& budget, SendFn send) {
    if (display) {
        if (!sendDisplay(state, budget, send)) return false;
        display = false;
    }
    for (uint8_t a = 0; a < map.nodeCount; a++) {
        if (!nodes[a]) continue;
        if (!sendNode(a, state, map, budget, send)) return false;
        nodes[a] = false;
    }
    return true;
}

// Moves the cursor on: P is split evenly over the nodes, so one pass takes P.
// When it wraps to address 0, CMD_DISPLAY is due too.
void advanceCursor(const mailbox::State& state, const grid_map::Map& map, uint32_t nowMs) {
    if (map.nodeCount == 0) return;
    const uint32_t stepMs = state.settings.repeatS * 1000u / map.nodeCount;
    if (!repeatTimed) {
        repeatTimed  = true;
        nextRepeatMs = nowMs + stepMs;
        return;
    }
    while (int32_t(nowMs - nextRepeatMs) >= 0) {
        if (cursor >= map.nodeCount) cursor = 0;   // the layout got smaller
        if (cursor == 0) displayRepeat = true;
        repeat[cursor] = true;
        cursor++;
        nextRepeatMs += stepMs;
    }
}

}  // namespace

void begin() {
    markAll();
    repeat.reset();
    displayRepeat = false;
    cursor        = 0;
    repeatTimed   = false;
}

void markAll() {
    changed.set();
    displayChanged = true;
}

void fill(const mailbox::Changes& changes, const mailbox::State& state,
          const grid_map::Map& map, uint32_t nowMs, SendFn send) {
    if (changes.settings) markAll();   // the layout may have moved the addresses
    for (uint8_t i = 0; i < mailbox::MAX_GRID; i++) {
        if (changes.nodes[i] && map.addressAt[i] != grid_map::NO_NODE) changed[map.addressAt[i]] = true;
    }
    advanceCursor(state, map, nowMs);

    size_t budget = BUDGET_BYTES;
    if (!drain(changed, displayChanged, state, map, budget, send)) return;   // changes first
    drain(repeat, displayRepeat, state, map, budget, send);
}

}  // namespace scheduler
