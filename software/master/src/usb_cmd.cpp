#include "usb_cmd.h"

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>
#include "clock_engine.h"
#include "settings.h"

namespace usb_cmd {

namespace {

// Longest command: `layout` with 72 rows, "1 " each: ~150 characters.
constexpr size_t MAX_LINE = 200;

char   line[MAX_LINE + 1];
size_t lineLen  = 0;
bool   overflow = false;   // the current line is too long: ignored up to its end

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

    if      (strcmp(cmd, "layout") == 0)     cmdLayout();
    else if (strcmp(cmd, "orient") == 0)     cmdOrient();
    else if (strcmp(cmd, "rotation") == 0)   cmdNumber(settings::setRotation);
    else if (strcmp(cmd, "brightness") == 0) cmdNumber(settings::setBrightness);
    else if (strcmp(cmd, "repeat") == 0)     cmdNumber(settings::setRepeat);
    else if (strcmp(cmd, "info") == 0)       cmdInfo();
    else if (strcmp(cmd, "wave") == 0)       cmdWave();
    else if (strcmp(cmd, "move") == 0)       cmdMove();
    else                                     Serial.println("error unknown command");
}

}  // namespace

void begin() {
    Serial.begin(115200);
}

void poll() {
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
