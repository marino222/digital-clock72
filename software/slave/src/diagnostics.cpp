#include "diagnostics.h"   // own interface

namespace diagnostics {

namespace {

// volatile: core 1 must read them fresh from memory every time, not a copy
// the compiler kept in a register. Same reason as coreZeroReady in main.cpp.
volatile uint32_t lostFrames    = 0;
volatile uint32_t skippedAngles = 0;

}  // namespace

void countLost(uint8_t frames) { lostFrames += frames; }
void countSkipped()            { skippedAngles++; }

void reset() {
    lostFrames    = 0;
    skippedAngles = 0;
}

uint32_t lost()    { return lostFrames; }
uint32_t skipped() { return skippedAngles; }

}  // namespace diagnostics
