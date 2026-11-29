#pragma once
#include <stdint.h>

// Two counters for the diagnostic screen. They answer one question:
// when the hands stutter, is it the bus or the node?
//
//   lost     frames that never arrived (gaps in the sequence counter)  -> the bus
//   skipped  angles replaced before core 1 drew them                    -> the node
//
// Written by core 0 only (bus_rx), read by core 1 only (renderer). No lock:
// one writer, and a 32-bit value is read in one step.

namespace diagnostics {

// --- Core 0 ---

void countLost(uint8_t frames);   // frames missing in one sequence gap
void countSkipped();              // one angle pair that was never drawn
void reset();                     // both to 0, when CMD_DIAGNOSTIC changes from 1 to 0

// --- Core 1 ---

uint32_t lost();
uint32_t skipped();

}  // namespace diagnostics
