// Phase 5.2b: disposable test master for the slave slices.
//   Slice 1: auto-addressing (tag phase-5.2b-addressing)
//   Slice 2: clock
//
// Sends:
//   ADDR   TRUNK(row 0, layout)                    every 100 ms, to ADDR_IN of node 0
//   RS485  CLOCK_UPDATE, all 72 slots              every 16.7 ms (60 Hz), while the clock is on
//   RS485  CMD_DISPLAY, CMD_DIAGNOSTIC, CLOCK_INIT every 5 s and on change. CLOCK_INIT only
//                                                  while the clock is on
//
// Serial commands (115200, end with Enter). Each one gets one reply line.
//   l 2 2    layout: nodes per row, one number per row
//   d 1      diagnostic mode: 1 = diagnostic screen, 0 = normal
//   c 1      clock: 1 = on, 0 = off (the slaves keep the last picture)
//   i        next CLOCK_INIT preset
//   s 90     speed of hand 1 in degrees per second
//   x        one bad CLOCK_INIT (length 150 %, thickness 0). The next repeat undoes it
//
// Wiring (ESP32 -> breakout / node 0):
//   GPIO17 (UART2 TX) -> DI      GPIO16 (UART2 RX) <- RO
//   GPIO4             -> DE and RE, held HIGH: always transmitting
//   GPIO25 (UART1 TX) -> ADDR_IN of node 0
//   GND shared
#include <Arduino.h>
#include "protocol.h"   // software/shared, via -I in platformio.ini

// ---- Pins ----
constexpr int PIN_RS485_TX = 17;
constexpr int PIN_RS485_RX = 16;
constexpr int PIN_RS485_DE = 4;
constexpr int PIN_ADDR_TX  = 25;

// ---- Timing ----
constexpr uint32_t REPEAT_MS        = 5000;    // RS485 repeat, as the real master will do
constexpr uint32_t UPDATE_PERIOD_US = 16667;   // 60 Hz

// ---- CLOCK_INIT presets ----
// hand1Color, hand2Color, bgColor (RGB565), hand1/2 length %, hand1/2 thickness px
const protocol::ClockInitData PRESETS[] = {
    {0xFFFF, 0xFD20, 0x0000, 90, 60,  6, 10},   // white and orange on black
    {0x0000, 0xF800, 0xFFFF, 90, 60,  6, 10},   // black and red on white: checks the edge colour
    {0xFFE0, 0x07FF, 0x000F, 95, 75, 14, 20},   // thick yellow and cyan on navy
};
constexpr uint8_t PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);

const protocol::ClockInitData BAD_INIT = {0xFFFF, 0xF800, 0x0000, 150, 150, 0, 0};

// ---- What is sent ----
protocol::AddrTrunkData trunk    = {0, 2, {2, 2}};   // row 0, 2 rows, [2, 2]
protocol::DisplayData   display  = {1, 179};         // 90 degrees, 70 %
uint8_t                 diagMode = protocol::DIAG_NORMAL;
bool                    clockOn  = true;
uint8_t                 preset   = 0;
float                   speed    = 90;               // hand 1, degrees per second

float    base1 = 0;            // hand angles of slot 0, in 0.1 degree. Each slot adds
float    base2 = 0;            // SLOT_OFFSET. Hand 2 turns back at half the speed
constexpr float SLOT_OFFSET = 450;   // 45 degrees between neighbours

uint8_t  sequence     = 0;     // RS485 frame counter, rolls over at 255
uint32_t lastAddrMs   = 0;
uint32_t lastBusMs    = 0;
uint32_t nextUpdateUs = 0;

// ---- Sending ----

void sendTrunk() {
    uint8_t buf[protocol::MAX_ADDR_ENCODED_FRAME];
    const size_t len = protocol::buildAddrTrunk(trunk, buf, sizeof(buf));
    Serial1.write(buf, len);
}

void sendBus(protocol::CommandType cmd, const void* payload, size_t payloadLen) {
    uint8_t buf[protocol::MAX_ENCODED_FRAME];
    const size_t len = protocol::buildFrame(cmd, protocol::GLOBAL_BROADCAST_ID, sequence++,
                                            payload, payloadLen, buf, sizeof(buf));
    Serial2.write(buf, len);
}

void sendClockInit(const protocol::ClockInitData& init) {
    sendBus(protocol::CMD_CLOCK_INIT, &init, sizeof(init));
}

// Everything that is repeated every 5 s.
void sendBusState() {
    sendBus(protocol::CMD_DISPLAY,    &display,  sizeof(display));
    sendBus(protocol::CMD_DIAGNOSTIC, &diagMode, sizeof(diagMode));
    if (clockOn) sendClockInit(PRESETS[preset]);   // only the active mode's init
}

// Wraps an angle into 0..3599.
uint16_t wrap(float deciDeg) {
    float a = fmodf(deciDeg, 3600.0f);
    if (a < 0) a += 3600.0f;
    return uint16_t(a);
}

// Moves the hands one frame on and sends all 72 slots.
void sendClockUpdate() {
    const float step = speed * 10.0f / 60.0f;   // 0.1 degree per frame at 60 Hz
    base1 += step;
    base2 -= step / 2;
    base1 = fmodf(base1, 3600.0f);              // keeps the float small and exact
    base2 = fmodf(base2, 3600.0f);

    protocol::GlobalClockUpdate update;
    for (int slot = 0; slot < protocol::TOTAL_MATRIX_NODES; slot++) {
        update.nodes[slot].angle1DeciDeg = wrap(base1 + slot * SLOT_OFFSET);
        update.nodes[slot].angle2DeciDeg = wrap(base2 + slot * SLOT_OFFSET);
    }
    sendBus(protocol::CMD_CLOCK_UPDATE, &update, sizeof(update));
}

// ---- Serial commands ----

// "l 2 2": reads the numbers after 'l' into the layout.
void setLayout(char* args) {
    protocol::AddrTrunkData next = {0, 0, {}};
    for (char* tok = strtok(args, " "); tok != nullptr; tok = strtok(nullptr, " ")) {
        if (next.rowCount == protocol::MAX_ADDR_ROWS) break;
        next.rowLengths[next.rowCount++] = uint8_t(atoi(tok));
    }
    if (next.rowCount == 0) {
        Serial.println("layout: give at least one row, e.g. l 2 2");
        return;
    }
    trunk = next;
    sendTrunk();                       // on change: at once, then every 100 ms

    Serial.print("layout:");
    for (uint8_t i = 0; i < trunk.rowCount; i++) {
        Serial.print(' ');
        Serial.print(trunk.rowLengths[i]);
    }
    Serial.println();
}

// "d 1": sets the diagnostic mode.
void setDiag(char* args) {
    diagMode = uint8_t(atoi(args));
    sendBus(protocol::CMD_DIAGNOSTIC, &diagMode, sizeof(diagMode));   // on change: at once
    Serial.printf("diag: %u\n", diagMode);
}

// "c 1": clock on or off.
void setClock(char* args) {
    clockOn = atoi(args) != 0;
    if (clockOn) sendClockInit(PRESETS[preset]);   // on change: at once
    Serial.printf("clock: %u\n", clockOn);
}

// "i": next preset.
void nextPreset() {
    preset = (preset + 1) % PRESET_COUNT;
    if (clockOn) sendClockInit(PRESETS[preset]);
    Serial.printf("preset: %u\n", preset);
}

// "s 90": speed of hand 1.
void setSpeed(char* args) {
    speed = atof(args);
    Serial.printf("speed: %.0f\n", speed);
}

// "x": one bad CLOCK_INIT, to check the clamping on the slave.
void sendBadInit() {
    sendClockInit(BAD_INIT);
    Serial.println("bad init sent");
}

void handleLine(char* line) {
    switch (line[0]) {
        case 'l': setLayout(line + 1); break;
        case 'd': setDiag(line + 1);   break;
        case 'c': setClock(line + 1);  break;
        case 'i': nextPreset();        break;
        case 's': setSpeed(line + 1);  break;
        case 'x': sendBadInit();       break;
        default:  Serial.println("commands: l <nodes per row> ..., d <0|1>, c <0|1>, i, s <deg/s>, x"); break;
    }
}

// Collects characters until Enter. Never waits.
void readCommands() {
    static char line[200];
    static size_t len = 0;

    while (Serial.available()) {
        const char c = Serial.read();
        if (c == '\r' || c == '\n') {
            if (len > 0) {
                line[len] = '\0';
                handleLine(line);
            }
            len = 0;
        } else if (len < sizeof(line) - 1) {
            line[len++] = c;
        }
    }
}

// ---- Arduino ----

void setup() {
    Serial.begin(115200);              // USB: commands only, no output on its own

    pinMode(PIN_RS485_DE, OUTPUT);
    digitalWrite(PIN_RS485_DE, HIGH);  // DE on, RE off: the test master only sends
    Serial2.setTxBufferSize(1024);     // before begin(): a 296 B frame then never blocks the loop
    Serial2.begin(protocol::RS485_BAUD, SERIAL_8N1, PIN_RS485_RX, PIN_RS485_TX);

    Serial1.begin(protocol::ADDR_BAUD, SERIAL_8N1, -1, PIN_ADDR_TX);   // TX only

    sendTrunk();
    sendBusState();
    nextUpdateUs = micros();
}

void loop() {
    readCommands();

    // CLOCK_UPDATE first: it has a fixed slot every 16.7 ms.
    const uint32_t nowUs = micros();
    if (int32_t(nowUs - nextUpdateUs) >= 0) {
        nextUpdateUs += UPDATE_PERIOD_US;              // fixed steps: no drift
        if (int32_t(nowUs - nextUpdateUs) >= 0) {      // fell far behind: start again from now
            nextUpdateUs = nowUs + UPDATE_PERIOD_US;
        }
        if (clockOn) sendClockUpdate();
    }

    const uint32_t now = millis();
    if (now - lastAddrMs >= protocol::ADDR_REPEAT_MS) {
        lastAddrMs = now;
        sendTrunk();
    }
    if (now - lastBusMs >= REPEAT_MS) {
        lastBusMs = now;
        sendBusState();
    }
}
