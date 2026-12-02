#include "addr_tx.h"

#include <Arduino.h>
#include <string.h>
#include "board.h"

namespace addr_tx {

namespace {

bool     sentOnce = false;   // the first tick() sends at once
uint32_t lastMs   = 0;

}  // namespace

void begin() {
    Serial1.begin(protocol::ADDR_BAUD, SERIAL_8N1, -1, board::PIN_ADDR_TX);   // RX -1: TX only
}

void tick(const mailbox::Settings& settings, uint32_t nowMs) {
    if (sentOnce && nowMs - lastMs < protocol::ADDR_REPEAT_MS) return;
    sentOnce = true;
    lastMs   = nowMs;

    // Node 0 is row 0. It passes TRUNK(1, ...) on to the next row itself.
    protocol::AddrTrunkData trunk{};
    trunk.row      = 0;
    trunk.rowCount = settings.rowCount;
    memcpy(trunk.rowLengths, settings.rowLengths, settings.rowCount);

    uint8_t frame[protocol::MAX_ADDR_ENCODED_FRAME];
    const size_t len = protocol::buildAddrTrunk(trunk, frame, sizeof(frame));
    if (len > 0) Serial1.write(frame, len);   // 0 only without a layout: settings prevents that
}

}  // namespace addr_tx
