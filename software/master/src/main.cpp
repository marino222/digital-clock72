// Master firmware. Architecture: ../README.md.
//
// Only connects the modules:
//   core 0  control task: USB commands -> settings -> mailbox
//   core 1  Arduino loop(): one frame every 16.7 ms, mailbox -> ADDR (later RS485)
//
// Slice 1: settings, USB commands, ADDR TRUNK. No RS485 yet.
#include <Arduino.h>
#include "addr_tx.h"
#include "mailbox.h"
#include "settings.h"
#include "usb_cmd.h"

namespace {

constexpr uint32_t FRAME_US = 16667;   // 60 Hz

// Core 1's copy of the mailbox. 40 KB: static, not on the loop task's stack.
mailbox::State frame;
uint32_t       nextFrameUs = 0;

// Core 0. Everything that decides or talks to the outside.
void controlTask(void*) {
    for (;;) {
        usb_cmd::poll();
        vTaskDelay(1);   // 1 ms: lets core 0's idle task run, or its watchdog fires
    }
}

}  // namespace

// setup() and loop() run on core 1 (the Arduino loop task).
void setup() {
    mailbox::init();
    settings::begin();     // loads NVS, writes the mailbox
    usb_cmd::begin();
    addr_tx::begin();
    xTaskCreatePinnedToCore(controlTask, "control", 8192, nullptr, 1, nullptr, 0);
    nextFrameUs = micros();
}

void loop() {
    const uint32_t nowUs = micros();
    if (int32_t(nowUs - nextFrameUs) < 0) return;   // not yet: loop() runs again at once
    nextFrameUs += FRAME_US;                         // fixed steps: no drift
    if (int32_t(nowUs - nextFrameUs) >= 0) {         // fell far behind: start again from now
        nextFrameUs = nowUs + FRAME_US;
    }

    mailbox::take(frame);
    addr_tx::tick(frame.settings, millis());
}
