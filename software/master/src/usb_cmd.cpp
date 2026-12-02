#include "usb_cmd.h"

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>
#include "clock_engine.h"
#include "settings.h"
#include "widget_engine.h"
#include "update_tx.h"

namespace usb_cmd {

namespace {

// Longest command: `layout` with 72 rows, "1 " each: ~150 characters.
constexpr size_t MAX_LINE = 200;

char   line[MAX_LINE + 1];
size_t lineLen  = 0;
bool   overflow = false;   // the current line is too long: ignored up to its end

// Slave update ("u"). From "ready" to "done" every other command gets "busy".
constexpr uint32_t UPLOAD_TIMEOUT_MS = 2000;   // no byte from the PC for this long: give up
bool              updating    = false;         // between "ready" and "done"
bool              receiving   = false;         // the image bytes are coming in
uint32_t          expectedCrc = 0;
uint32_t          lastByteMs  = 0;
update_tx::Status shown{};                     // the last status a reply line was printed for

// Reads a whole number 0..255. False if `text` is missing or not such a number.
bool parseByte(const char* text, uint8_t* out) {
    if (text == nullptr || *text == '\0') return false;
    char* end;
    const unsigned long value = strtoul(text, &end, 10);
    if (*end != '\0' || value > 255) return false;
    *out = uint8_t(value);
    return true;
}

// "first" -> false, "last" -> true. False if neither.
bool parseFirstLast(const char* text, bool* last) {
    if (text == nullptr) return false;
    if (strcmp(text, "first") == 0) { *last = false; return true; }
    if (strcmp(text, "last")  == 0) { *last = true;  return true; }
    return false;
}

// A number with an optional sign and decimals: "90", "-45", "12.5".
bool parseFloat(const char* text, float* out) {
    if (text == nullptr || *text == '\0') return false;
    char* end;
    *out = strtof(text, &end);
    return *end == '\0';
}

// Milliseconds, 0..4294967295.
bool parseMs(const char* text, uint32_t* out) {
    if (text == nullptr || *text == '\0' || *text == '-') return false;
    char* end;
    *out = uint32_t(strtoul(text, &end, 10));
    return *end == '\0';
}

bool parseCurve(const char* text, mailbox::Curve* out) {
    if (text == nullptr) return false;
    if (strcmp(text, "linear") == 0) { *out = mailbox::CURVE_LINEAR;      return true; }
    if (strcmp(text, "ease") == 0)   { *out = mailbox::CURVE_EASE_IN_OUT; return true; }
    if (strcmp(text, "bounce") == 0) { *out = mailbox::CURVE_BOUNCE;      return true; }
    return false;
}

// The optional "[ms [curve]]" at the end of wave and move. Without: 0 ms,
// linear. False on a bad word or one too many.
bool parseRamp(uint32_t* ms, mailbox::Curve* curve) {
    *ms    = 0;
    *curve = mailbox::CURVE_LINEAR;
    const char* word = strtok(nullptr, " ");
    if (word == nullptr) return true;
    if (!parseMs(word, ms)) return false;
    word = strtok(nullptr, " ");
    if (word == nullptr) return true;
    if (!parseCurve(word, curve)) return false;
    return strtok(nullptr, " ") == nullptr;
}

void reply(settings::Result r) {
    switch (r) {
        case settings::OK:          Serial.println("ok");               break;
        case settings::ERR_RANGE:   Serial.println("error range");      break;
        case settings::ERR_TOO_BIG: Serial.println("error too big");    break;
    }
}

// --- One function per command. `next()` returns the next word, or nullptr ---

const char* next() { return strtok(nullptr, " "); }

void cmdLayout() {
    uint8_t rows[protocol::MAX_ADDR_ROWS];
    uint8_t count = 0;
    for (const char* word = next(); word != nullptr; word = next()) {
        if (count == protocol::MAX_ADDR_ROWS) { reply(settings::ERR_RANGE); return; }
        if (!parseByte(word, &rows[count])) { Serial.println("error syntax"); return; }
        count++;
    }
    reply(settings::setLayout(rows, count));   // no number at all: ERR_RANGE
}

void cmdOrient() {
    const char* rows = next();
    mailbox::Orientation o{};
    if (rows == nullptr || (strcmp(rows, "h") != 0 && strcmp(rows, "v") != 0) ||
        !parseFirstLast(next(), &o.row0Last) || !parseFirstLast(next(), &o.pos0Last)) {
        Serial.println("error syntax");
        return;
    }
    o.rowsVertical = rows[0] == 'v';
    reply(settings::setOrientation(o));
}

void replyOk(bool ok) {
    Serial.println(ok ? "ok" : "error range");
}

void cmdWave() {
    float          speed;
    uint32_t       ms;
    mailbox::Curve curve;
    if (!parseFloat(next(), &speed) || !parseRamp(&ms, &curve)) { Serial.println("error syntax"); return; }
    replyOk(clock_engine::wave(speed, ms, curve));
}

void cmdMove() {
    float          deg1, deg2;
    uint32_t       ms;
    mailbox::Curve curve;
    if (!parseFloat(next(), &deg1) || !parseFloat(next(), &deg2) || !parseRamp(&ms, &curve)) {
        Serial.println("error syntax");
        return;
    }
    replyOk(clock_engine::move(deg1, deg2, ms, curve));
}

// Reads "x y" into a grid position. False if missing or not numbers.
bool parsePos(mailbox::GridPos* pos) {
    return parseByte(next(), &pos->x) && parseByte(next(), &pos->y);
}

// "diag x y m" or "diag all m". m: 0 = normal, 1 = diagnostic screen.
void cmdDiag() {
    const char* first = next();
    if (first == nullptr) { Serial.println("error syntax"); return; }
    const bool all = strcmp(first, "all") == 0;
    mailbox::GridPos pos{};
    uint8_t mode;
    if ((!all && (!parseByte(first, &pos.x) || !parseByte(next(), &pos.y))) || !parseByte(next(), &mode)) {
        Serial.println("error syntax");
        return;
    }
    if (mode > protocol::DIAG_SHOW_ADDRESS || (!all && !settings::onGrid(pos))) {
        Serial.println("error range");
        return;
    }
    if (all) {
        const mailbox::Settings s = settings::toMailbox(settings::get());
        for (uint8_t y = 0; y < s.gridHeight; y++) {
            for (uint8_t x = 0; x < s.gridWidth; x++) mailbox::setDiagMode({x, y}, mode);
        }
    } else {
        mailbox::setDiagMode(pos, mode);   // the one direct mailbox call (usb_cmd.h)
    }
    Serial.println("ok");
}

// "text x y <text>": the rest of the line is the text, spaces included.
void cmdText() {
    mailbox::GridPos pos;
    if (!parsePos(&pos)) { Serial.println("error syntax"); return; }
    const char* text = strtok(nullptr, "");   // no delimiter: everything that is left
    if (text == nullptr || *text == '\0') { Serial.println("error syntax"); return; }
    replyOk(widget_engine::text(pos, text));
}

void cmdClock() {
    mailbox::GridPos pos;
    if (!parsePos(&pos)) { Serial.println("error syntax"); return; }
    replyOk(clock_engine::clockAt(pos));
}

// "u <size> <crc>": reserves the image and switches poll() to raw bytes.
void cmdUpdate() {
    char* end;
    const char* sizeText = next();
    const char* crcText  = next();
    if (sizeText == nullptr || crcText == nullptr) { Serial.println("error syntax"); return; }
    const unsigned long size = strtoul(sizeText, &end, 10);
    if (*end != '\0') { Serial.println("error syntax"); return; }
    const unsigned long crc = strtoul(crcText, &end, 16);
    if (*end != '\0') { Serial.println("error syntax"); return; }

    switch (update_tx::prepare(uint32_t(size))) {
        case update_tx::OK:         break;
        case update_tx::ERR_SIZE:   Serial.println("error size");   return;
        case update_tx::ERR_MEMORY: Serial.println("error memory"); return;
        default:                    Serial.println("busy");         return;
    }
    updating    = true;
    receiving   = true;
    expectedCrc = uint32_t(crc);
    lastByteMs  = millis();
    shown       = update_tx::status();
    Serial.println("ready");   // the PC sends the bytes after this
}

// Reads image bytes until the image is complete or the PC goes silent.
void receiveImage() {
    uint8_t buf[256];
    while (Serial.available() > 0 && update_tx::missing() > 0) {
        const size_t n = Serial.readBytes(buf, min(size_t(Serial.available()), sizeof(buf)));
        update_tx::write(buf, n);
        lastByteMs = millis();
    }
    if (update_tx::missing() == 0) {
        receiving = false;
        if (update_tx::finish(expectedCrc) == update_tx::OK) {
            Serial.println("crc ok");
        } else {
            Serial.println("error crc");
            updating = false;
        }
        shown = {update_tx::PHASE_RECEIVING, 0};   // so "round 1/3" follows
    } else if (millis() - lastByteMs > UPLOAD_TIMEOUT_MS) {
        update_tx::cancel();
        Serial.println("error timeout");
        receiving = false;
        updating  = false;
    }
}

// One reply line for every step core 1 takes: rounds, install, done.
void reportProgress() {
    const update_tx::Status s = update_tx::status();
    if (s.phase == shown.phase && s.round == shown.round) return;
    shown = s;
    switch (s.phase) {
        case update_tx::PHASE_ROUNDS:  Serial.printf("round %u/%u\n", s.round, update_tx::ROUNDS); break;
        case update_tx::PHASE_INSTALL: Serial.println("install"); break;
        case update_tx::PHASE_IDLE:    Serial.println("done"); updating = false; break;
        default: break;   // PHASE_WAIT: silence, the result stays on the wall
    }
}

// rotation, brightness, repeat: one number each.
void cmdNumber(settings::Result (*set)(uint8_t)) {
    uint8_t value;
    if (!parseByte(next(), &value)) { Serial.println("error syntax"); return; }
    reply(set(value));
}

// All settings in one line, each written as the command that sets it, separated by " | ".
void cmdInfo() {
    const settings::Values& v = settings::get();
    Serial.print("layout");
    for (uint8_t i = 0; i < v.rowCount; i++) {
        Serial.print(' ');
        Serial.print(v.rowLengths[i]);
    }
    Serial.printf(" | orient %s %s %s | rotation %u | brightness %u | repeat %u\n",
                  v.orientation.rowsVertical ? "v" : "h",
                  v.orientation.row0Last ? "last" : "first",
                  v.orientation.pos0Last ? "last" : "first",
                  v.rotation, v.brightnessPct, v.repeatS);
}

void runLine(char* text) {
    const char* cmd = strtok(text, " ");
    if (cmd == nullptr) return;   // empty line: no reply
    if (updating) { Serial.println("busy"); return; }

    if      (strcmp(cmd, "layout") == 0)     cmdLayout();
    else if (strcmp(cmd, "orient") == 0)     cmdOrient();
    else if (strcmp(cmd, "rotation") == 0)   cmdNumber(settings::setRotation);
    else if (strcmp(cmd, "brightness") == 0) cmdNumber(settings::setBrightness);
    else if (strcmp(cmd, "repeat") == 0)     cmdNumber(settings::setRepeat);
    else if (strcmp(cmd, "info") == 0)       cmdInfo();
    else if (strcmp(cmd, "wave") == 0)       cmdWave();
    else if (strcmp(cmd, "move") == 0)       cmdMove();
    else if (strcmp(cmd, "diag") == 0)       cmdDiag();
    else if (strcmp(cmd, "text") == 0)       cmdText();
    else if (strcmp(cmd, "clock") == 0)      cmdClock();
    else if (strcmp(cmd, "u") == 0)          cmdUpdate();
    else                                     Serial.println("error unknown command");
}

}  // namespace

void begin() {
    // The default receive buffer (256 B) holds 22 ms of the image at 115200.
    // poll() reads every 1 ms, so it is enough: the RAM goes to the image.
    Serial.begin(115200);
}

void poll() {
    if (receiving) {
        receiveImage();
        return;
    }
    if (updating) reportProgress();
    while (Serial.available() > 0) {
        const char c = char(Serial.read());
        if (c == '\r') continue;               // Windows line ends
        if (c != '\n') {
            if (lineLen < MAX_LINE) line[lineLen++] = c;
            else                    overflow = true;
            continue;
        }
        line[lineLen] = '\0';
        if (overflow) Serial.println("error too long");
        else          runLine(line);
        lineLen  = 0;
        overflow = false;
    }
}

}  // namespace usb_cmd
