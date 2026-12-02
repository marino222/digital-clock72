// Unit tests for scheduler: what goes out, the budget, one pass in P.
// Bus timing cannot be seen on the wall.
// Run: pio test -d software/master -e native
#include <unity.h>
#include <vector>
#include "scheduler.h"
#include "settings.h"

struct Sent {
    protocol::CommandType cmd;
    uint8_t               target;
    size_t                bytes;   // on the bus, worst case
};
std::vector<Sent> sent;

void record(protocol::CommandType cmd, uint8_t target, const void*, size_t payloadLen) {
    sent.push_back({cmd, target, protocol::cobsMaxEncoded(protocol::FRAME_OVERHEAD + payloadLen)});
}

mailbox::State state;   // 40 KB: static. All nodes in clock mode (0)
grid_map::Map  map;
const mailbox::Changes NONE{};

// rows x len nodes, P = 5 s. Row 0 at the top, whatever the default is.
void setLayout(uint8_t rows, uint8_t len) {
    settings::Values v = settings::DEFAULTS;
    v.orientation = {false, false, false};
    v.rowCount = rows;
    for (uint8_t r = 0; r < rows; r++) v.rowLengths[r] = len;
    state.settings = settings::toMailbox(v);
    map = grid_map::build(state.settings);
}

void setUp() {
    sent.clear();
    scheduler::begin();
}
void tearDown() {}

size_t count(protocol::CommandType cmd, uint8_t target) {
    size_t n = 0;
    for (const Sent& s : sent) n += s.cmd == cmd && s.target == target;
    return n;
}

void test_first_frame_sends_everything() {
    setLayout(2, 2);
    scheduler::fill(NONE, state, map, 0, record);
    TEST_ASSERT_EQUAL(9, sent.size());   // display + 4 x (init, diagnostic)
    TEST_ASSERT_EQUAL(1, count(protocol::CMD_DISPLAY, protocol::GLOBAL_BROADCAST_ID));
    for (uint8_t a = 0; a < 4; a++) {
        TEST_ASSERT_EQUAL(1, count(protocol::CMD_CLOCK_INIT, a));
        TEST_ASSERT_EQUAL(1, count(protocol::CMD_DIAGNOSTIC, a));
    }
}

void test_budget_splits_72_nodes() {
    setLayout(8, 9);
    scheduler::fill(NONE, state, map, 0, record);
    size_t bytes = 0;
    for (const Sent& s : sent) bytes += s.bytes;
    TEST_ASSERT_LESS_OR_EQUAL(scheduler::BUDGET_BYTES, bytes);
    size_t inits = 0;
    for (const Sent& s : sent) inits += s.cmd == protocol::CMD_CLOCK_INIT;
    TEST_ASSERT_LESS_THAN(72, inits);                       // not all in one frame

    scheduler::fill(NONE, state, map, 16, record);          // the rest in the next
    for (uint8_t a = 0; a < 72; a++) TEST_ASSERT_EQUAL(1, count(protocol::CMD_CLOCK_INIT, a));
}

void test_change_sends_only_that_node() {
    setLayout(2, 2);
    scheduler::fill(NONE, state, map, 0, record);
    sent.clear();
    mailbox::Changes c{};
    c.nodes[mailbox::gridIndex(state.settings, {1, 1})] = true;   // address 3 with row 0 at the top
    scheduler::fill(c, state, map, 16, record);
    TEST_ASSERT_EQUAL(2, sent.size());
    TEST_ASSERT_EQUAL(1, count(protocol::CMD_CLOCK_INIT, 3));
    TEST_ASSERT_EQUAL(1, count(protocol::CMD_DIAGNOSTIC, 3));
}

void test_widget_node_gets_init_texts_and_diagnostic() {
    setLayout(2, 2);
    scheduler::fill(NONE, state, map, 0, record);
    sent.clear();
    mailbox::Node& node = state.grid[mailbox::gridIndex(state.settings, {1, 0})];   // address 1
    node.mode = mailbox::MODE_WIDGET;
    node.widgetInit.elementCount = 2;
    node.content[0].len = 4;
    node.content[1].len = 2;
    mailbox::Changes c{};
    c.nodes[mailbox::gridIndex(state.settings, {1, 0})] = true;
    scheduler::fill(c, state, map, 16, record);
    node = mailbox::Node{};   // back to clock for the other tests

    TEST_ASSERT_EQUAL(4, sent.size());
    TEST_ASSERT_EQUAL(protocol::CMD_WIDGET_INIT,   sent[0].cmd);
    TEST_ASSERT_EQUAL(protocol::CMD_WIDGET_UPDATE, sent[1].cmd);
    TEST_ASSERT_EQUAL(protocol::CMD_WIDGET_UPDATE, sent[2].cmd);
    TEST_ASSERT_EQUAL(protocol::CMD_DIAGNOSTIC,    sent[3].cmd);
    TEST_ASSERT_EQUAL(0, count(protocol::CMD_CLOCK_INIT, 1));   // only the own mode's init
}

void test_repeats_one_pass_in_p() {
    setLayout(2, 2);
    scheduler::fill(NONE, state, map, 0, record);
    sent.clear();
    for (uint32_t t = 16; t <= 5008; t += 16) scheduler::fill(NONE, state, map, t, record);
    TEST_ASSERT_EQUAL(9, sent.size());
    TEST_ASSERT_EQUAL(1, count(protocol::CMD_DISPLAY, protocol::GLOBAL_BROADCAST_ID));
    for (uint8_t a = 0; a < 4; a++) TEST_ASSERT_EQUAL(1, count(protocol::CMD_CLOCK_INIT, a));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_first_frame_sends_everything);
    RUN_TEST(test_budget_splits_72_nodes);
    RUN_TEST(test_change_sends_only_that_node);
    RUN_TEST(test_widget_node_gets_init_texts_and_diagnostic);
    RUN_TEST(test_repeats_one_pass_in_p);
    return UNITY_END();
}
