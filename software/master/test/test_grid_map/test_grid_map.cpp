// Unit tests for grid_map: all 8 orientations on an uneven layout.
// On the 2x2 some mistakes look right. Rows of different lengths show them.
// Run: pio test -d software/master -e native
#include <unity.h>
#include "grid_map.h"
#include "settings.h"

void setUp() {}
void tearDown() {}

// Layout [3, 1, 2]: 6 nodes on a 3 x 3 grid, 3 positions stay empty.
// Expected (x, y) of addresses 0..5.
void check(bool vertical, bool row0Last, bool pos0Last, const uint8_t expected[6][2]) {
    settings::Values v = settings::DEFAULTS;
    v.rowCount = 3;
    v.rowLengths[0] = 3; v.rowLengths[1] = 1; v.rowLengths[2] = 2;
    v.orientation = {vertical, row0Last, pos0Last};
    const mailbox::Settings s = settings::toMailbox(v);
    const grid_map::Map m = grid_map::build(s);

    TEST_ASSERT_EQUAL(6, m.nodeCount);
    uint8_t empty = 0;
    for (uint8_t i = 0; i < 9; i++) empty += m.addressAt[i] == grid_map::NO_NODE;
    TEST_ASSERT_EQUAL(3, empty);

    for (uint8_t a = 0; a < 6; a++) {
        const uint8_t index = mailbox::gridIndex(s, {expected[a][0], expected[a][1]});
        TEST_ASSERT_EQUAL_MESSAGE(index, m.gridIndexOf[a], "gridIndexOf");
        TEST_ASSERT_EQUAL_MESSAGE(a, m.addressAt[index], "addressAt");
    }
}

void test_h_first_first() { const uint8_t e[6][2] = {{0,0},{1,0},{2,0},{0,1},{0,2},{1,2}}; check(false, false, false, e); }
void test_h_first_last()  { const uint8_t e[6][2] = {{2,0},{1,0},{0,0},{2,1},{2,2},{1,2}}; check(false, false, true,  e); }
void test_h_last_first()  { const uint8_t e[6][2] = {{0,2},{1,2},{2,2},{0,1},{0,0},{1,0}}; check(false, true,  false, e); }
void test_h_last_last()   { const uint8_t e[6][2] = {{2,2},{1,2},{0,2},{2,1},{2,0},{1,0}}; check(false, true,  true,  e); }
void test_v_first_first() { const uint8_t e[6][2] = {{0,0},{0,1},{0,2},{1,0},{2,0},{2,1}}; check(true,  false, false, e); }
void test_v_first_last()  { const uint8_t e[6][2] = {{0,2},{0,1},{0,0},{1,2},{2,2},{2,1}}; check(true,  false, true,  e); }
void test_v_last_first()  { const uint8_t e[6][2] = {{2,0},{2,1},{2,2},{1,0},{0,0},{0,1}}; check(true,  true,  false, e); }
void test_v_last_last()   { const uint8_t e[6][2] = {{2,2},{2,1},{2,0},{1,2},{0,2},{0,1}}; check(true,  true,  true,  e); }

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_h_first_first);
    RUN_TEST(test_h_first_last);
    RUN_TEST(test_h_last_first);
    RUN_TEST(test_h_last_last);
    RUN_TEST(test_v_first_first);
    RUN_TEST(test_v_first_last);
    RUN_TEST(test_v_last_first);
    RUN_TEST(test_v_last_last);
    return UNITY_END();
}
