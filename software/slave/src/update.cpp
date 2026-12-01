#include "update.h"     // own interface

#include <Arduino.h>    // rp2040.reboot()
#include <LittleFS.h>   // LittleFS, File, FSInfo
#include <PicoOTA.h>    // picoOTA: hands a file to the OTA bootloader
#include <string.h>     // memcpy
#include "mailbox.h"    // mailbox::setUpdate()

namespace update {

namespace {

constexpr const char* IMAGE_FILE = "firmware.bin";

// 16 chunks. Collected in RAM and written in one go, so the flash is busy only
// after every 16th chunk, when the master pauses. tests/README.md, "OTA".
constexpr size_t BLOCK_SIZE = 4096;
static_assert(BLOCK_SIZE % protocol::UPDATE_CHUNK_SIZE == 0, "a block must hold whole chunks");

// Room LittleFS needs for itself: superblocks, directory, a few bytes per block.
constexpr uint32_t FS_RESERVE = 32 * 1024;

uint32_t capacity = 0;                       // largest image that fits. Set by begin()

mailbox::UpdateState state = mailbox::UPDATE_IDLE;
uint32_t imageSize = 0;                      // the image being collected ...
uint32_t imageCrc  = 0;                      // ... and its CRC32, which identifies it
uint16_t expected  = 0;                      // index of the next chunk to take
uint32_t written   = 0;                      // bytes already in the file
uint8_t  block[BLOCK_SIZE];                  // chunks since the last flash write
size_t   blockLen  = 0;
File     file;                               // open while collecting

// Tells the renderer where the update stands.
void publish() {
    mailbox::UpdateStatus s;
    s.state   = state;
    s.percent = imageSize ? uint8_t(uint64_t(written) * 100 / imageSize) : 0;
    mailbox::setUpdate(s);
}

void dropFile() {
    if (file) file.close();
    LittleFS.remove(IMAGE_FILE);
}

void fail() {
    dropFile();
    state = mailbox::UPDATE_FAILED;
    publish();
}

// Starts collecting an image at chunk 0. Deletes whatever was there,
// including the file of the last successful update.
void start(uint32_t size, uint32_t crc) {
    dropFile();
    imageSize = size;
    imageCrc  = crc;
    expected  = 0;
    written   = 0;
    blockLen  = 0;

    if (size > capacity) {
        state = mailbox::UPDATE_TOO_BIG;
    } else {
        file  = LittleFS.open(IMAGE_FILE, "w");
        state = file ? mailbox::UPDATE_RECEIVING : mailbox::UPDATE_FAILED;
    }
    publish();
}

// Writes the collected chunks to the file. While this runs, LittleFS turns
// the interrupts off and stops core 1.
bool writeBlock() {
    if (file.write(block, blockLen) != blockLen) return false;
    written += blockLen;
    blockLen = 0;
    return true;
}

// Reads the closed file back from flash and compares size and CRC32.
// This also catches a bad flash write. Reuses `block`, which is empty now.
bool fileMatches() {
    File f = LittleFS.open(IMAGE_FILE, "r");
    if (!f) return false;
    const bool sizeOk = f.size() == imageSize;

    uint32_t crc = 0;
    size_t   n;
    while ((n = f.read(block, sizeof(block))) > 0) {
        crc = protocol::crc32(crc, block, n);
    }
    f.close();
    return sizeOk && crc == imageCrc;
}

void onChunk(const protocol::UpdateFrame& f) {
    // The first chunk at all, or one of another image: start over.
    if (state == mailbox::UPDATE_IDLE || f.imageSize != imageSize || f.crc32 != imageCrc) {
        start(f.imageSize, f.crc32);
    }
    if (state != mailbox::UPDATE_RECEIVING) return;   // ready, too big or failed: nothing to take
    if (f.index != expected) return;                  // a gap: this chunk comes again next round

    memcpy(block + blockLen, f.data, f.dataLen);
    blockLen += f.dataLen;
    expected++;

    const bool last = written + blockLen == imageSize;
    if (blockLen < BLOCK_SIZE && !last) return;       // block not full yet

    if (!writeBlock()) { fail(); return; }            // flash full or broken
    if (!last)         { publish(); return; }         // progress bar: once per 4 KB

    file.close();
    if (fileMatches()) {
        state = mailbox::UPDATE_READY;
        publish();
    } else {
        start(imageSize, imageCrc);                   // corrupted: collect again from chunk 0
    }
}

void onInstall(uint32_t crc) {
    if (state == mailbox::UPDATE_READY && crc == imageCrc) {
        // Writes the OTA command into flash. At the next boot the bootloader
        // unpacks the file (if gzip) and copies it over this firmware.
        picoOTA.begin();
        picoOTA.addFile(IMAGE_FILE);
        picoOTA.commit();
        rp2040.reboot();
    }

    // Incomplete, or ready with another image. IDLE stays IDLE: a node that
    // just rebooted into the new firmware still sees the master's last
    // UPDATE_INSTALL frames and must not report a failure. TOO_BIG stays,
    // it says more.
    if (state == mailbox::UPDATE_RECEIVING || state == mailbox::UPDATE_READY) fail();
}

}  // namespace

void begin() {
    LittleFS.begin();                        // formats on the first boot after a layout change
    FSInfo info;
    if (LittleFS.info(info) && info.totalBytes > FS_RESERVE) {
        capacity = uint32_t(info.totalBytes) - FS_RESERVE;
    }
    // Without LittleFS, capacity stays 0 and every image shows "too big".
}

void handle(const protocol::UpdateFrame& frame) {
    switch (frame.type) {
        case protocol::UPDATE_CHUNK:   onChunk(frame);         break;
        case protocol::UPDATE_INSTALL: onInstall(frame.crc32); break;
    }
}

void abort() {
    if (state == mailbox::UPDATE_IDLE) return;
    dropFile();
    state     = mailbox::UPDATE_IDLE;
    imageSize = 0;
    imageCrc  = 0;
    written   = 0;
    publish();
}

}  // namespace update
