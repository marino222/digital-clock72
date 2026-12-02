#include "widget_engine.h"

#include <string.h>
#include "settings.h"

namespace widget_engine {

namespace {

constexpr uint16_t WHITE  = 0xFFFF;   // RGB565
constexpr uint16_t BLACK  = 0x0000;
constexpr uint8_t  CENTRE = 120;      // middle of the 240 x 240 display, after rotation

// Characters, not bytes: a UTF-8 continuation byte (10xxxxxx) belongs to the
// character before it. "22°C" is 5 bytes but 4 characters.
size_t charCount(const char* text) {
    size_t n = 0;
    for (; *text != '\0'; text++) {
        if ((uint8_t(*text) & 0xC0) != 0x80) n++;
    }
    return n;
}

// As big as possible for the length (header table).
uint8_t fontFor(size_t chars) {
    if (chars <= 4)  return protocol::FONT_HUGE;
    if (chars <= 6)  return protocol::FONT_LARGE;
    if (chars <= 10) return protocol::FONT_MEDIUM;
    return protocol::FONT_SMALL;
}

}  // namespace

bool text(mailbox::GridPos pos, const char* text) {
    const size_t len = strlen(text);
    if (!settings::onGrid(pos) || len > protocol::MAX_WIDGET_DATA) return false;

    // The form. The same form as before keeps the slave's screen: only the
    // content below changes. A new font class is a new form: full redraw.
    protocol::WidgetInitData init{};
    init.bgColor      = BLACK;
    init.elementCount = 1;
    init.elements[0]  = {protocol::ELEMENT_TEXT, CENTRE, CENTRE, WHITE,
                         {fontFor(charCount(text)), protocol::ALIGN_MIDDLE_CENTER}};
    mailbox::setWidgetInit(pos, init);
    mailbox::setElementContent(pos, 0, reinterpret_cast<const uint8_t*>(text), uint8_t(len));
    return true;
}

}  // namespace widget_engine
