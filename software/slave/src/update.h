#pragma once
#include "protocol.h"   // protocol::UpdateFrame

// Firmware update over the bus (core 0). bus_rx hands over every update frame.
//
// The master broadcasts the image in chunks, several rounds, then UPDATE_INSTALL.
// This module collects the chunks in order into a file in LittleFS. A missing
// chunk waits for the next round. The node never transmits.
//
//   Event                          What happens
//   Chunk of a new image           Deletes the old file, starts at chunk 0
//   Chunk = the expected one       Appends it. Every 4 KB goes to flash in one write
//   Any other chunk                Ignored
//   Last chunk written             CRC32 of the file, read back from flash.
//                                  Match: ready. No match: starts again at chunk 0
//   UPDATE_INSTALL, ready          Hands the file to the OTA bootloader and reboots
//   UPDATE_INSTALL, still missing  Failed
//   Normal frame (abort())         The update is over: drops the file, normal screens
//
// While LittleFS writes, the interrupts are off and core 1 stands still, so
// bus bytes are lost: up to 119 ms per 4 KB on PCB v1. The master pauses after
// every 16 chunks (4 KB) for this.
//
// An image larger than LittleFS is ignored, the screen shows "too big".
// A freshly updated node ignores UPDATE_INSTALL: the master still sends it
// while the nodes reboot, and "failed" would be wrong there.
// The state goes to the mailbox, the renderer shows it.

namespace update {

// Mounts LittleFS. The first boot after a layout change formats it.
void begin();

// One checked update frame from protocol::parseUpdateFrame().
// Copies what it needs: `frame.data` may change after the call.
void handle(const protocol::UpdateFrame& frame);

// The master sends normal frames again: the update is over or was stopped.
// Drops an incomplete or failed update. Does nothing without an update.
void abort();

}  // namespace update
