#pragma once
#include <stddef.h>
#include <stdint.h>

// Firmware update of the slaves over RS485 (README, Firmware update of the slaves).
//
// Core 0 (usb_cmd) hands over the image: prepare(), write(), finish().
// Core 1 sends it: while active(), main.cpp calls tick() instead of sending the
// normal frames. Any normal frame would make the slaves abort the update.
// ADDR keeps running.
//
// The image lives in 4 KB blocks on the heap: the heap rarely has one free
// piece for a whole image, but many 4 KB ones. With PSRAM (ESP32-S3) there is
// room for any image the slave accepts. Without it (classic ESP32) ~150 KB fit.

namespace update_tx {

constexpr size_t  BLOCK_SIZE = 4096;      // one heap piece = one slave flash write = 16 chunks
constexpr size_t  MAX_IMAGE  = 1 << 20;   // 1 MB: the slave's LittleFS (slave README, flash layout)
constexpr uint8_t ROUNDS     = 3;

enum Phase : uint8_t {
    PHASE_IDLE      = 0,   // normal frames
    PHASE_RECEIVING = 1,   // core 0 collects the image. Normal frames go on
    PHASE_ROUNDS    = 2,   // core 1 sends the chunks, ROUNDS times
    PHASE_INSTALL   = 3,   // UPDATE_INSTALL every 100 ms for 2 s
    PHASE_WAIT      = 4    // 10 s silence: the result stays on the wall
};

struct Status {
    Phase   phase;
    uint8_t round;         // 1..ROUNDS during PHASE_ROUNDS, else 0
};

enum Result : uint8_t {
    OK = 0,
    ERR_BUSY,              // an update is already running
    ERR_SIZE,              // 0, or larger than MAX_IMAGE
    ERR_MEMORY,            // not enough heap for the blocks
    ERR_CRC                // the image that arrived does not match the PC's CRC32
};

// --- Core 0 ---

// Reserves the blocks for `size` bytes and goes to PHASE_RECEIVING.
Result prepare(uint32_t size);

// Stores the next received bytes. Returns how many it took: never more than
// the image still misses.
size_t write(const uint8_t* data, size_t len);

// Bytes still missing. 0 = the whole image is there.
uint32_t missing();

// Call when missing() is 0. Computes the CRC32 of what arrived. Equal to
// `expectedCrc`: starts the rounds on core 1. Else: frees the blocks, ERR_CRC.
// Without this check a byte broken on USB would be broadcast with a CRC that
// matches it, and the slaves would install it.
Result finish(uint32_t expectedCrc);

// Gives up a started upload (USB timeout) and frees the blocks.
void cancel();

// --- Both cores ---

Status status();

// --- Core 1 ---

// True from finish() until the 10 s wait is over.
bool active();

// One step: the next 16 chunks, the pause, an UPDATE_INSTALL or the wait.
// Sending 16 chunks blocks up to ~45 ms until they are on the wire: the pause
// counts from the last byte (measured in tests/README.md, OTA).
// Returns true once, when the update is over: then every node counts as
// changed (scheduler::markAll()).
bool tick(uint32_t nowMs);

}  // namespace update_tx
