// Phase 5.2b: disposable test master for the slave slices.
//   Slice 1: auto-addressing (tag phase-5.2b-addressing)
//   Slice 2: clock (tag phase-5.2b-clock)
//   Slice 3: widget (tag phase-5.2b-widget)
//   Slice 4: firmware update over the bus
//
// Sends:
//   ADDR   TRUNK(row 0, layout)                    every 100 ms, to ADDR_IN of node 0
//   RS485  CLOCK_UPDATE, all 72 slots              every 16.7 ms (60 Hz), unless off
//   RS485  CMD_DISPLAY, CMD_DIAGNOSTIC             every 5 s and on change
//   RS485  CLOCK_INIT, or WIDGET_INIT plus the     every 5 s and on change, only the
//          content of every element                active mode
//
// Serial commands (115200, end with Enter). Each one gets one reply line.
//   l 2 2    layout: nodes per row, one number per row
//   d 1      diagnostic mode: 1 = diagnostic screen, 0 = normal
//   c 1      clock: 1 = clock mode, 0 = off (the slaves keep the last picture)
//   i        next CLOCK_INIT preset
//   w        widget mode, next widget preset (weather, overlap, alignments)
//   t 0 22°C element 0 of the widget gets the text "22°C" (UTF-8, at most 32 bytes)
//   n 2      widget and diagnostic frames to slot 2 only. n a = to all (broadcast)
//   s 90     speed of hand 1 in degrees per second
//   x        one bad CLOCK_INIT (length 150 %, thickness 0). The next repeat undoes it
//   u <size> <crc>   firmware update. Sent by software/slave/tools/bus_update.py, not by hand
//
// Firmware update (u):
//   1. Replies "ready", then reads <size> raw bytes (the gzip image) into 4 KB
//      blocks on the heap. Blocks the loop: clock and ADDR pause for ~11 s.
//   2. CRC32 of what arrived must equal <crc> (hex), else "error crc" and
//      nothing is sent. A byte broken on USB would otherwise be broadcast
//      with a CRC that matches it, and installed.
//   3. Only update frames on RS485, ADDR keeps running. Other commands: "busy".
//      UPDATE_ROUNDS rounds of all chunks. After every 16 chunks (4 KB, one
//      flash write on the slave) and at the end of a round: BLOCK_PAUSE_MS.
//   4. UPDATE_INSTALL every 100 ms for 2 s, then 10 s silence: the result
//      stays on the wall. Then everything at once, as after a boot.
//   Replies: "crc ok", "round 1/3" ... "install", "done". Abort: reset button.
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

// ---- Widget presets ----
// Each one: the init (form) and the first content of every element.
struct WidgetPreset {
    protocol::WidgetInitData init;
    const char*              text[protocol::MAX_WIDGET_ELEMENTS];
};

using protocol::ELEMENT_TEXT;
constexpr uint8_t S = protocol::FONT_SMALL, M = protocol::FONT_MEDIUM, H = protocol::FONT_HUGE;

const WidgetPreset WIDGETS[] = {
    // 0: weather. Fonts, UTF-8
    {{0x000F, 4, {
        {ELEMENT_TEXT, 120,  50, 0xFFE0, {S, protocol::ALIGN_MIDDLE_CENTER}},
        {ELEMENT_TEXT, 120, 105, 0xFFFF, {H, protocol::ALIGN_MIDDLE_CENTER}},
        {ELEMENT_TEXT, 120, 145, 0xC618, {M, protocol::ALIGN_TOP_CENTER}},
        {ELEMENT_TEXT, 120, 185, 0x07FF, {S, protocol::ALIGN_TOP_CENTER}}}},
     {"Mo 30.11.", "21°C", "Zürich", "rain 40 %"}},
    // 1: overlap. Element 0 changes, element 1 must keep no hole
    {{0x0000, 2, {
        {ELEMENT_TEXT, 120, 110, 0xFFFF, {H, protocol::ALIGN_MIDDLE_CENTER}},
        {ELEMENT_TEXT, 120, 130, 0xF800, {H, protocol::ALIGN_MIDDLE_CENTER}}}},
     {"88888", "1234"}},
    // 2: alignments. All at (120, 120), each names its own alignment. Middle centre is preset 0
    {{0x0000, 8, {
        {ELEMENT_TEXT, 120, 120, 0xFFFF, {S, protocol::ALIGN_TOP_LEFT}},
        {ELEMENT_TEXT, 120, 120, 0xFFE0, {S, protocol::ALIGN_TOP_CENTER}},
        {ELEMENT_TEXT, 120, 120, 0x07FF, {S, protocol::ALIGN_TOP_RIGHT}},
        {ELEMENT_TEXT, 120, 120, 0x07E0, {S, protocol::ALIGN_MIDDLE_LEFT}},
        {ELEMENT_TEXT, 120, 120, 0xF81F, {S, protocol::ALIGN_MIDDLE_RIGHT}},
        {ELEMENT_TEXT, 120, 120, 0xFD20, {S, protocol::ALIGN_BOTTOM_LEFT}},
        {ELEMENT_TEXT, 120, 120, 0xF800, {S, protocol::ALIGN_BOTTOM_CENTER}},
        {ELEMENT_TEXT, 120, 120, 0xC618, {S, protocol::ALIGN_BOTTOM_RIGHT}}}},
     {"TL", "TC", "TR", "ML", "MR", "BL", "BC", "BR"}},
};
constexpr uint8_t WIDGET_COUNT = sizeof(WIDGETS) / sizeof(WIDGETS[0]);

// ---- What is sent ----
protocol::AddrTrunkData trunk    = {0, 2, {2, 2}};   // row 0, 2 rows, [2, 2]
protocol::DisplayData   display  = {1, 179};         // 90 degrees, 70 %
uint8_t                 diagMode = protocol::DIAG_NORMAL;
uint8_t                 preset   = 0;

enum Mode : uint8_t { MODE_OFF, MODE_CLOCK, MODE_WIDGET };
Mode    mode   = MODE_CLOCK;
uint8_t widget = WIDGET_COUNT - 1;   // so the first `w` shows preset 0
char    content[protocol::MAX_WIDGET_ELEMENTS][protocol::MAX_WIDGET_DATA + 1];   // current text per element
float                   speed    = 90;               // hand 1, degrees per second

float    base1 = 0;            // hand angles of slot 0, in 0.1 degree. Each slot adds
float    base2 = 0;            // SLOT_OFFSET. Hand 2 turns back at half the speed
constexpr float SLOT_OFFSET = 450;   // 45 degrees between neighbours

uint8_t  target       = protocol::GLOBAL_BROADCAST_ID;   // for widget and diagnostic frames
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

// to = slot, or GLOBAL_BROADCAST_ID for all nodes.
void sendBus(protocol::CommandType cmd, const void* payload, size_t payloadLen,
             uint8_t to = protocol::GLOBAL_BROADCAST_ID) {
    uint8_t buf[protocol::MAX_ENCODED_FRAME];
    const size_t len = protocol::buildFrame(cmd, to, sequence++,
                                            payload, payloadLen, buf, sizeof(buf));
    Serial2.write(buf, len);
}

void sendClockInit(const protocol::ClockInitData& init) {
    sendBus(protocol::CMD_CLOCK_INIT, &init, sizeof(init));
}

// Element `id` gets its current text. Only the used bytes are sent.
void sendContent(uint8_t id) {
    protocol::WidgetUpdateData u{};
    u.elementId = id;
    const size_t len = strlen(content[id]);
    memcpy(u.data, content[id], len);
    sendBus(protocol::CMD_WIDGET_UPDATE, &u, 1 + len, target);
}

// The widget in full: the form, then the content of every element.
void sendWidget() {
    const protocol::WidgetInitData& init = WIDGETS[widget].init;
    sendBus(protocol::CMD_WIDGET_INIT, &init, protocol::widgetInitLen(init.elementCount), target);
    for (uint8_t i = 0; i < init.elementCount; i++) sendContent(i);
}

// Everything that is repeated every 5 s. Only the active mode's init.
void sendBusState() {
    sendBus(protocol::CMD_DISPLAY,    &display,  sizeof(display));
    sendBus(protocol::CMD_DIAGNOSTIC, &diagMode, sizeof(diagMode), target);
    if (mode == MODE_CLOCK)  sendClockInit(PRESETS[preset]);
    if (mode == MODE_WIDGET) sendWidget();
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

// ---- Firmware update ----

constexpr size_t   IMAGE_BLOCK         = 4096;     // one heap piece = one slave flash write
constexpr size_t   MAX_IMAGE_BLOCKS    = 64;       // 256 KB, twice a slave image today
constexpr uint16_t CHUNKS_PER_BLOCK    = IMAGE_BLOCK / protocol::UPDATE_CHUNK_SIZE;   // 16
constexpr uint8_t  UPDATE_ROUNDS       = 3;
constexpr uint32_t BLOCK_PAUSE_MS      = 238;      // slowest 4 KB write x 2, tests/README.md "OTA"
constexpr uint32_t INSTALL_REPEAT_MS   = 100;
constexpr uint32_t INSTALL_DURATION_MS = 2000;
constexpr uint32_t RESULT_WAIT_MS      = 10000;    // "failed" or the new version stays on the wall
constexpr uint32_t UPLOAD_TIMEOUT_MS   = 2000;     // no byte from the PC for this long: give up

// The heap has no single free piece for a whole image, but many 4 KB ones.
uint8_t* image[MAX_IMAGE_BLOCKS] = {};
uint32_t imageSize = 0;
uint32_t imageCrc  = 0;

enum UpdatePhase : uint8_t {
    UPDATE_IDLE,       // normal frames
    UPDATE_CHUNKS,     // sending the next 16 chunks
    UPDATE_PAUSE,      // the slaves write to flash
    UPDATE_INSTALL,    // UPDATE_INSTALL every 100 ms
    UPDATE_WAIT        // silence: the result stays on the wall
};
UpdatePhase updatePhase   = UPDATE_IDLE;
uint8_t     updateRound   = 0;
uint16_t    nextChunk     = 0;
uint32_t    phaseStartMs  = 0;
uint32_t    lastInstallMs = 0;

void freeImage() {
    for (auto& block : image) {
        free(block);
        block = nullptr;
    }
    imageSize = 0;
}

uint16_t chunkCount() {
    return uint16_t((imageSize + protocol::UPDATE_CHUNK_SIZE - 1) / protocol::UPDATE_CHUNK_SIZE);
}

void sendChunk(uint16_t index) {
    // A chunk never crosses a block: 4096 is a multiple of 256.
    const uint32_t offset = uint32_t(index) * protocol::UPDATE_CHUNK_SIZE;
    const uint8_t* data   = image[offset / IMAGE_BLOCK] + offset % IMAGE_BLOCK;

    uint8_t buf[protocol::MAX_UPDATE_ENCODED_FRAME];
    const size_t len = protocol::buildUpdateChunk(index, imageSize, imageCrc, data, buf, sizeof(buf));
    Serial2.write(buf, len);
}

void sendInstall() {
    uint8_t buf[protocol::MAX_UPDATE_ENCODED_FRAME];
    const size_t len = protocol::buildUpdateInstall(imageCrc, buf, sizeof(buf));
    Serial2.write(buf, len);
}

// "u <size> <crc>": receives the image, checks it, starts the update.
void receiveImage(char* args) {
    unsigned long size = 0, crc = 0;
    if (sscanf(args, "%lu %lx", &size, &crc) != 2 || size == 0 ||
        size > MAX_IMAGE_BLOCKS * IMAGE_BLOCK) {
        Serial.printf("error: u <size> <crc hex>, size 1..%u\n", unsigned(MAX_IMAGE_BLOCKS * IMAGE_BLOCK));
        return;
    }

    freeImage();
    const size_t blocks = (size + IMAGE_BLOCK - 1) / IMAGE_BLOCK;
    for (size_t i = 0; i < blocks; i++) {
        image[i] = static_cast<uint8_t*>(malloc(IMAGE_BLOCK));
        if (!image[i]) { freeImage(); Serial.println("error memory"); return; }
    }

    Serial.println("ready");                // the PC sends the bytes after this
    Serial.setTimeout(UPLOAD_TIMEOUT_MS);
    uint32_t crcHere = 0;
    for (size_t i = 0; i < blocks; i++) {
        const size_t want = (i + 1 < blocks) ? IMAGE_BLOCK : size - i * IMAGE_BLOCK;
        if (Serial.readBytes(image[i], want) != want) {
            freeImage();
            Serial.println("error timeout");
            return;
        }
        crcHere = protocol::crc32(crcHere, image[i], want);
    }

    if (crcHere != crc) {
        freeImage();
        Serial.printf("error crc %08lx, expected %08lx\n", (unsigned long)crcHere, crc);
        return;
    }

    imageSize   = size;
    imageCrc    = crcHere;
    updateRound = 1;
    nextChunk   = 0;
    updatePhase = UPDATE_CHUNKS;
    Serial.println("crc ok");
    Serial.printf("round 1/%u\n", UPDATE_ROUNDS);
}

// One step of the update. Called by loop() instead of the normal frames.
void runUpdate() {
    const uint32_t now = millis();
    switch (updatePhase) {
        case UPDATE_CHUNKS:
            // 16 chunks back to back: one 4 KB block. nextChunk starts at 0, so
            // the groups line up with the slave's blocks.
            for (uint16_t i = 0; i < CHUNKS_PER_BLOCK && nextChunk < chunkCount(); i++) {
                sendChunk(nextChunk++);
            }
            Serial2.flush();                // the pause starts when the last byte is on the wire
            phaseStartMs = millis();
            updatePhase  = UPDATE_PAUSE;
            break;

        case UPDATE_PAUSE:
            if (now - phaseStartMs < BLOCK_PAUSE_MS) break;
            if (nextChunk < chunkCount()) {                 // next block of this round
                updatePhase = UPDATE_CHUNKS;
            } else if (updateRound < UPDATE_ROUNDS) {       // next round
                updateRound++;
                nextChunk   = 0;
                updatePhase = UPDATE_CHUNKS;
                Serial.printf("round %u/%u\n", updateRound, UPDATE_ROUNDS);
            } else {
                phaseStartMs  = now;
                lastInstallMs = now - INSTALL_REPEAT_MS;   // the first one at once
                updatePhase   = UPDATE_INSTALL;
                Serial.println("install");
            }
            break;

        case UPDATE_INSTALL:
            if (now - phaseStartMs >= INSTALL_DURATION_MS) {
                phaseStartMs = now;
                updatePhase  = UPDATE_WAIT;
            } else if (now - lastInstallMs >= INSTALL_REPEAT_MS) {
                lastInstallMs = now;
                sendInstall();
            }
            break;

        case UPDATE_WAIT:
            if (now - phaseStartMs < RESULT_WAIT_MS) break;
            freeImage();
            updatePhase  = UPDATE_IDLE;
            sendBusState();                 // everything at once: rebooted nodes have no init
            lastBusMs    = now;
            nextUpdateUs = micros();
            Serial.println("done");
            break;

        default:
            break;
    }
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
    sendBus(protocol::CMD_DIAGNOSTIC, &diagMode, sizeof(diagMode), target);   // on change: at once
    Serial.printf("diag: %u\n", diagMode);
}

// "c 1": clock mode, or off.
void setClock(char* args) {
    mode = atoi(args) != 0 ? MODE_CLOCK : MODE_OFF;
    if (mode == MODE_CLOCK) sendClockInit(PRESETS[preset]);   // on change: at once
    Serial.printf("clock: %u\n", mode == MODE_CLOCK);
}

// "i": next clock preset.
void nextPreset() {
    preset = (preset + 1) % PRESET_COUNT;
    if (mode == MODE_CLOCK) sendClockInit(PRESETS[preset]);
    Serial.printf("preset: %u\n", preset);
}

// "w": widget mode, next widget preset. Its content starts from the preset.
void nextWidget() {
    mode   = MODE_WIDGET;
    widget = (widget + 1) % WIDGET_COUNT;
    for (uint8_t i = 0; i < protocol::MAX_WIDGET_ELEMENTS; i++) {
        const char* t = WIDGETS[widget].text[i];
        strlcpy(content[i], t ? t : "", sizeof(content[i]));
    }
    sendWidget();
    Serial.printf("widget: %u\n", widget);
}

// "t 0 22°C": new text for one element. The text may contain spaces.
void setText(char* args) {
    char* rest;
    const long id = strtol(args, &rest, 10);
    if (rest == args || id < 0 || id >= WIDGETS[widget].init.elementCount) {
        Serial.println("text: give an element number of the current widget, e.g. t 0 22°C");
        return;
    }
    if (*rest == ' ') rest++;                       // the one space after the number
    if (strlen(rest) > protocol::MAX_WIDGET_DATA) {
        Serial.printf("text: at most %u bytes\n", unsigned(protocol::MAX_WIDGET_DATA));
        return;
    }
    strlcpy(content[id], rest, sizeof(content[id]));
    if (mode == MODE_WIDGET) sendContent(uint8_t(id));   // on change: at once
    Serial.printf("text %ld: %s\n", id, content[id]);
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

// "n 2": widget and diagnostic frames to one slot. "n a": to all.
void setTarget(char* args) {
    while (*args == ' ') args++;
    target = (*args == 'a') ? protocol::GLOBAL_BROADCAST_ID : uint8_t(atoi(args));
    if (target == protocol::GLOBAL_BROADCAST_ID) Serial.println("target: all");
    else                                          Serial.printf("target: slot %u\n", target);
}

void handleLine(char* line) {
    if (updatePhase != UPDATE_IDLE) {      // the update owns the bus until "done"
        Serial.println("busy");
        return;
    }
    switch (line[0]) {
        case 'u': receiveImage(line + 1); break;
        case 'l': setLayout(line + 1); break;
        case 'd': setDiag(line + 1);   break;
        case 'c': setClock(line + 1);  break;
        case 'i': nextPreset();        break;
        case 's': setSpeed(line + 1);  break;
        case 'x': sendBadInit();       break;
        case 'w': nextWidget();        break;
        case 't': setText(line + 1);   break;
        case 'n': setTarget(line + 1); break;
        default:  Serial.println("commands: l <nodes per row> ..., d <0|1>, c <0|1>, i, s <deg/s>, x, w, t <n> <text>, n <slot|a>, u <size> <crc>"); break;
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

    // ADDR runs in every phase: a node rebooted by the update needs its address.
    const uint32_t now = millis();
    if (now - lastAddrMs >= protocol::ADDR_REPEAT_MS) {
        lastAddrMs = now;
        sendTrunk();
    }

    // During an update, only update frames on RS485.
    if (updatePhase != UPDATE_IDLE) {
        runUpdate();
        return;
    }

    // CLOCK_UPDATE first: it has a fixed slot every 16.7 ms.
    const uint32_t nowUs = micros();
    if (int32_t(nowUs - nextUpdateUs) >= 0) {
        nextUpdateUs += UPDATE_PERIOD_US;              // fixed steps: no drift
        if (int32_t(nowUs - nextUpdateUs) >= 0) {      // fell far behind: start again from now
            nextUpdateUs = nowUs + UPDATE_PERIOD_US;
        }
        if (mode != MODE_OFF) sendClockUpdate();   // also in widget mode, as for a mixed array
    }

    if (now - lastBusMs >= REPEAT_MS) {
        lastBusMs = now;
        sendBusState();
    }
}
