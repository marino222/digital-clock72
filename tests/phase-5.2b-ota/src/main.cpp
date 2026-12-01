// Phase 5.2b: OTA from LittleFS, on one node.
//
// Proves the flash side of the bus update, without the bus:
//   - a file in LittleFS is installed by the OTA bootloader
//   - a gzip image works
//   - how long one 4 KB write takes (sets the master's pause)
//
// The PC sends the image over USB in 4 KB blocks, the same block size the
// slave will collect from 16 bus chunks. Every command gets one reply line.
// The node never talks on its own.
//
//   'B' size:u32 crc:u32    begin: delete the old file, open a new one     -> "OK"
//   'W' len:u16 data        write one block, len <= 4096                   -> "OK <us>"
//   'E'                     end: close, read back, CRC32                   -> "CRC <hex> <ms>"
//   'I'                     install: hand the file to the OTA bootloader   -> "INSTALL", reboot
//   'V'                     version: build stamp of this firmware          -> "VERSION <unix time>"
//
// Numbers are little-endian. Any error replies "ERR <reason>".
#include <Arduino.h>
#include <LittleFS.h>
#include <PicoOTA.h>
#include "protocol.h"   // software/shared, via -I in platformio.ini: protocol::crc32()

namespace {

constexpr const char* IMAGE_FILE = "firmware.bin";
constexpr size_t      BLOCK_SIZE = 4096;   // = 16 bus chunks of UPDATE_CHUNK_SIZE

uint8_t  block[BLOCK_SIZE];
File     image;              // open between 'B' and 'E'
uint32_t imageSize = 0;      // from 'B'
uint32_t written   = 0;      // bytes written since 'B'

// Reads exactly `len` bytes from USB. False on timeout.
bool readExact(void* dst, size_t len) {
    return Serial.readBytes(static_cast<uint8_t*>(dst), len) == len;
}

void cmdBegin() {
    uint32_t crc;   // the PC compares the CRC itself, the node only reports its own
    if (!readExact(&imageSize, 4) || !readExact(&crc, 4)) { Serial.println("ERR short"); return; }

    if (image) image.close();
    LittleFS.remove(IMAGE_FILE);
    image   = LittleFS.open(IMAGE_FILE, "w");
    written = 0;
    Serial.println(image ? "OK" : "ERR open");
}

void cmdWrite() {
    uint16_t len;
    if (!readExact(&len, 2) || len == 0 || len > BLOCK_SIZE) { Serial.println("ERR len"); return; }
    if (!readExact(block, len))                              { Serial.println("ERR short"); return; }
    if (!image)                                              { Serial.println("ERR not open"); return; }
    if (written + len > imageSize)                           { Serial.println("ERR too long"); return; }

    // The measured part. micros() reads the hardware timer, so it keeps
    // counting while LittleFS has the interrupts off.
    const uint32_t t0 = micros();
    const size_t   n  = image.write(block, len);
    const uint32_t us = micros() - t0;

    if (n != len) { Serial.println("ERR write"); return; }
    written += len;
    Serial.printf("OK %lu\n", (unsigned long)us);
}

void cmdEnd() {
    if (!image)               { Serial.println("ERR not open"); return; }
    image.close();            // commits the file's metadata
    if (written != imageSize) { Serial.println("ERR incomplete"); return; }

    // Read back from flash, in pieces, as the slave will.
    const uint32_t t0 = millis();
    File f = LittleFS.open(IMAGE_FILE, "r");
    if (!f) { Serial.println("ERR reopen"); return; }
    uint32_t crc = 0;
    size_t   n;
    while ((n = f.read(block, sizeof(block))) > 0) {
        crc = protocol::crc32(crc, block, n);
    }
    f.close();
    Serial.printf("CRC %08lx %lu\n", (unsigned long)crc, (unsigned long)(millis() - t0));
}

void cmdInstall() {
    if (!LittleFS.exists(IMAGE_FILE)) { Serial.println("ERR no file"); return; }

    // Writes the OTA command into flash. At the next boot the bootloader
    // unpacks (if gzip) and copies the file over this firmware.
    picoOTA.begin();
    picoOTA.addFile(IMAGE_FILE);
    picoOTA.commit();

    Serial.println("INSTALL");
    Serial.flush();
    delay(100);             // let USB deliver the reply before the port goes away
    rp2040.reboot();
}

}  // namespace

void setup() {
    Serial.begin(115200);   // USB CDC: the baud rate is ignored
    Serial.setTimeout(2000);
    LittleFS.begin();       // formats the area on the first boot after a layout change
}

void loop() {
    if (!Serial.available()) return;

    switch (Serial.read()) {
        case 'B': cmdBegin();   break;
        case 'W': cmdWrite();   break;
        case 'E': cmdEnd();     break;
        case 'I': cmdInstall(); break;
        // BUILD_STAMP is set fresh by every build (platformio.ini), unlike
        // __TIME__, which only changes when this file is recompiled.
        case 'V': Serial.printf("VERSION %lu\n", (unsigned long)BUILD_STAMP); break;
        default:  break;    // stray byte: ignore, the PC resyncs with the next command
    }
}
