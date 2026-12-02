#include "bus_tx.h"

#include <Arduino.h>
#include "board.h"

namespace bus_tx {

namespace {

constexpr size_t TX_BUFFER = 2048;   // CLOCK_UPDATE (296 B) + the scheduler's 1,000 B fit

uint8_t sequence = 0;                // rolls over at 255, as the slave expects

}  // namespace

void begin() {
    pinMode(board::PIN_RS485_DE, OUTPUT);
    digitalWrite(board::PIN_RS485_DE, HIGH);   // always transmitting
    Serial2.setTxBufferSize(TX_BUFFER);        // before begin(), or it has no effect
    Serial2.begin(protocol::RS485_BAUD, SERIAL_8N1, board::PIN_RS485_RX, board::PIN_RS485_TX);
}

void send(protocol::CommandType cmd, uint8_t target, const void* payload, size_t payloadLen) {
    uint8_t frame[protocol::MAX_ENCODED_FRAME];
    const size_t len = protocol::buildFrame(cmd, target, sequence++, payload, payloadLen,
                                            frame, sizeof(frame));
    if (len > 0) Serial2.write(frame, len);
}

void sendClockUpdate(const protocol::GlobalClockUpdate& update) {
    send(protocol::CMD_CLOCK_UPDATE, protocol::GLOBAL_BROADCAST_ID, &update, sizeof(update));
}

void sendRaw(const uint8_t* frame, size_t len) {
    Serial2.write(frame, len);
}

void flush() {
    Serial2.flush();
}

}  // namespace bus_tx
