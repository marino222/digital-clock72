#include "scheduler.h"

#include <bitset>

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

// What one node gets, by its mode. Slice 2: the clock only.
// Returns false if it did not fit into the budget left.
bool sendNode(uint8_t address, const mailbox::State& state, const grid_map::Map& map,
              size_t& budget, SendFn send) {
    const mailbox::Node& node = state.grid[map.gridIndexOf[address]];
    if (node.mode == mailbox::MODE_CLOCK) {
        const size_t bytes = frameBytes(sizeof(node.clockInit));
        if (bytes > budget) return false;
        send(protocol::CMD_CLOCK_INIT, address, &node.clockInit, sizeof(node.clockInit));
        budget -= bytes;
    }
    // MODE_WIDGET: WIDGET_INIT and the element texts come in slice 3.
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
