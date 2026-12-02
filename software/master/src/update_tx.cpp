#include "update_tx.h"

#include <Arduino.h>
#include <atomic>
#include <stdlib.h>
#include <string.h>
#include "bus_tx.h"
#include "protocol.h"

namespace update_tx {

namespace {

constexpr size_t   MAX_BLOCKS          = MAX_IMAGE / BLOCK_SIZE;                       // 256
constexpr uint16_t CHUNKS_PER_BLOCK    = BLOCK_SIZE / protocol::UPDATE_CHUNK_SIZE;     // 16
static_assert(BLOCK_SIZE % protocol::UPDATE_CHUNK_SIZE == 0, "a chunk must never cross a block");

// Timing from the test master, measured in tests/README.md (OTA, update).
constexpr uint32_t BLOCK_PAUSE_MS      = 238;     // slowest 4 KB write x 2
constexpr uint32_t INSTALL_REPEAT_MS   = 100;
constexpr uint32_t INSTALL_DURATION_MS = 2000;
constexpr uint32_t RESULT_WAIT_MS      = 10000;   // "failed" or the new version stays on the wall

// The image. Written by core 0 while PHASE_RECEIVING, read by core 1 after.
uint8_t* blocks[MAX_BLOCKS] = {};
uint32_t imageSize = 0;
uint32_t received  = 0;
uint32_t imageCrc  = 0;

// Phase and round in one value, so status() never sees a new phase with an
// old round. The store in finish() also hands the image over to core 1.
std::atomic<uint16_t> state{PHASE_IDLE << 8};

void setStatus(Phase phase, uint8_t round = 0) {
    state.store(uint16_t(phase << 8 | round));
}

// Core 1 only, while active().
bool     sendingChunks = true;   // true: the next 16 chunks go out. false: the pause after them
uint16_t nextChunk     = 0;
uint32_t phaseStartMs  = 0;
uint32_t lastInstallMs = 0;

void freeBlocks() {
    for (auto& b : blocks) {
        free(b);
        b = nullptr;
    }
    imageSize = 0;
    received  = 0;
}

uint16_t chunkCount() {
    return uint16_t((imageSize + protocol::UPDATE_CHUNK_SIZE - 1) / protocol::UPDATE_CHUNK_SIZE);
}

void sendChunk(uint16_t index) {
    const uint32_t offset = uint32_t(index) * protocol::UPDATE_CHUNK_SIZE;
    const uint8_t* data   = blocks[offset / BLOCK_SIZE] + offset % BLOCK_SIZE;
    uint8_t frame[protocol::MAX_UPDATE_ENCODED_FRAME];
    const size_t len = protocol::buildUpdateChunk(index, imageSize, imageCrc, data, frame, sizeof(frame));
    bus_tx::sendRaw(frame, len);
}

void sendInstall() {
    uint8_t frame[protocol::MAX_UPDATE_ENCODED_FRAME];
    const size_t len = protocol::buildUpdateInstall(imageCrc, frame, sizeof(frame));
    bus_tx::sendRaw(frame, len);
}

// PHASE_ROUNDS: 16 chunks back to back (one slave flash block), then the pause.
// nextChunk starts at 0, so the groups line up with the slave's 4 KB blocks.
void stepRounds(const Status& s, uint32_t nowMs) {
    if (sendingChunks) {
        for (uint16_t i = 0; i < CHUNKS_PER_BLOCK && nextChunk < chunkCount(); i++) {
            sendChunk(nextChunk++);
        }
        bus_tx::flush();              // the pause counts from the last byte on the wire
        phaseStartMs  = millis();
        sendingChunks = false;
        return;
    }
    if (nowMs - phaseStartMs < BLOCK_PAUSE_MS) return;

    sendingChunks = true;
    if (nextChunk < chunkCount()) return;            // next block of this round
    if (s.round < ROUNDS) {                          // next round
        nextChunk = 0;
        setStatus(PHASE_ROUNDS, uint8_t(s.round + 1));
        return;
    }
    phaseStartMs  = nowMs;                           // all rounds sent
    lastInstallMs = nowMs - INSTALL_REPEAT_MS;       // the first UPDATE_INSTALL at once
    setStatus(PHASE_INSTALL);
}

}  // namespace

// --- Core 0 ---

Result prepare(uint32_t size) {
    if (status().phase != PHASE_IDLE) return ERR_BUSY;
    if (size == 0 || size > MAX_IMAGE) return ERR_SIZE;

    const size_t count = (size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    for (size_t i = 0; i < count; i++) {
        blocks[i] = static_cast<uint8_t*>(malloc(BLOCK_SIZE));
        if (blocks[i] == nullptr) {
            freeBlocks();
            return ERR_MEMORY;
        }
    }
    imageSize = size;
    received  = 0;
    setStatus(PHASE_RECEIVING);
    return OK;
}

size_t write(const uint8_t* data, size_t len) {
    if (status().phase != PHASE_RECEIVING) return 0;
    size_t taken = 0;
    while (taken < len && received < imageSize) {
        // Up to the end of the current block, the image or the data.
        const size_t inBlock = BLOCK_SIZE - received % BLOCK_SIZE;
        size_t n = len - taken;
        if (n > inBlock)                n = inBlock;
        if (n > imageSize - received)   n = imageSize - received;
        memcpy(blocks[received / BLOCK_SIZE] + received % BLOCK_SIZE, data + taken, n);
        received += n;
        taken    += n;
    }
    return taken;
}

uint32_t missing() {
    return status().phase == PHASE_RECEIVING ? imageSize - received : 0;
}

Result finish(uint32_t expectedCrc) {
    if (status().phase != PHASE_RECEIVING || received != imageSize) return ERR_SIZE;

    uint32_t crc = 0;
    for (uint32_t done = 0; done < imageSize; done += BLOCK_SIZE) {
        const size_t n = imageSize - done < BLOCK_SIZE ? imageSize - done : BLOCK_SIZE;
        crc = protocol::crc32(crc, blocks[done / BLOCK_SIZE], n);
    }
    if (crc != expectedCrc) {
        freeBlocks();
        setStatus(PHASE_IDLE);
        return ERR_CRC;
    }

    imageCrc      = crc;
    nextChunk     = 0;
    sendingChunks = true;
    setStatus(PHASE_ROUNDS, 1);   // from here on core 1 owns the image
    return OK;
}

void cancel() {
    if (status().phase != PHASE_RECEIVING) return;
    freeBlocks();
    setStatus(PHASE_IDLE);
}

// --- Both cores ---

Status status() {
    const uint16_t v = state.load();
    return {Phase(v >> 8), uint8_t(v & 0xFF)};
}

// --- Core 1 ---

bool active() {
    return status().phase >= PHASE_ROUNDS;
}

bool tick(uint32_t nowMs) {
    const Status s = status();
    switch (s.phase) {
        case PHASE_ROUNDS:
            stepRounds(s, nowMs);
            return false;

        case PHASE_INSTALL:
            if (nowMs - phaseStartMs >= INSTALL_DURATION_MS) {
                phaseStartMs = nowMs;
                setStatus(PHASE_WAIT);
            } else if (nowMs - lastInstallMs >= INSTALL_REPEAT_MS) {
                lastInstallMs = nowMs;
                sendInstall();
            }
            return false;

        case PHASE_WAIT:
            if (nowMs - phaseStartMs < RESULT_WAIT_MS) return false;
            freeBlocks();
            setStatus(PHASE_IDLE);
            return true;

        default:
            return false;
    }
}

}  // namespace update_tx
