// Unit tests for the parts of settings without hardware.
// Run: pio test -d software/master -e native
#include <unity.h>
#include "settings.h"

void setUp() {}
void tearDown() {}

// --- gridSize ---

void test_grid_2x2() {
    const uint8_t rows[] = {2, 2};
    uint8_t w = 0, h = 0;
    TEST_ASSERT_EQUAL(settings::OK, settings::gridSize(rows, 2, false, &w, &h));
    TEST_ASSERT_EQUAL(2, w);
    TEST_ASSERT_EQUAL(2, h);
}

void test_grid_uneven_rows_use_the_longest() {
    const uint8_t rows[] = {3, 1, 2};
    uint8_t w = 0, h = 0;
    TEST_ASSERT_EQUAL(settings::OK, settings::gridSize(rows, 3, false, &w, &h));
    TEST_ASSERT_EQUAL(3, w);
    TEST_ASSERT_EQUAL(3, h);
}

void test_grid_vertical_swaps() {
    const uint8_t rows[] = {4, 4};
    uint8_t w = 0, h = 0;
    TEST_ASSERT_EQUAL(settings::OK, settings::gridSize(rows, 2, true, &w, &h));
    TEST_ASSERT_EQUAL(2, w);
    TEST_ASSERT_EQUAL(4, h);
}

void test_grid_72_fits() {
    uint8_t rows[8];
    for (uint8_t& r : rows) r = 9;   // 9 x 8 = 72
    uint8_t w = 0, h = 0;
    TEST_ASSERT_EQUAL(settings::OK, settings::gridSize(rows, 8, false, &w, &h));
    TEST_ASSERT_EQUAL(9, w);
    TEST_ASSERT_EQUAL(8, h);
}

void test_grid_more_than_72_positions_refused() {
    const uint8_t rows[] = {72, 1};   // 73 nodes, but 144 positions
    uint8_t w = 0, h = 0;
    TEST_ASSERT_EQUAL(settings::ERR_TOO_BIG, settings::gridSize(rows, 2, false, &w, &h));
}

void test_grid_bad_rows_refused() {
    const uint8_t rows[] = {2, 0};
    uint8_t w = 0, h = 0;
    TEST_ASSERT_EQUAL(settings::ERR_RANGE, settings::gridSize(rows, 2, false, &w, &h));
    TEST_ASSERT_EQUAL(settings::ERR_RANGE, settings::gridSize(rows, 0, false, &w, &h));
}

// --- brightnessToDuty ---

void test_duty_ends() {
    TEST_ASSERT_EQUAL(0, settings::brightnessToDuty(0));
    TEST_ASSERT_EQUAL(255, settings::brightnessToDuty(100));
    TEST_ASSERT_EQUAL(255, settings::brightnessToDuty(200));   // clamped
}

void test_duty_gamma() {
    TEST_ASSERT_EQUAL(55, settings::brightnessToDuty(50));    // 0.5^2.2 * 255 = 55.49
    TEST_ASSERT_EQUAL(116, settings::brightnessToDuty(70));   // 0.7^2.2 * 255 = 116.3
}

void test_duty_1_percent_stays_on() {
    TEST_ASSERT_EQUAL(1, settings::brightnessToDuty(1));
}

// --- toMailbox ---

void test_to_mailbox_defaults() {
    const mailbox::Settings s = settings::toMailbox(settings::DEFAULTS);
    TEST_ASSERT_EQUAL(2, s.rowCount);
    TEST_ASSERT_EQUAL(2, s.rowLengths[0]);
    TEST_ASSERT_EQUAL(2, s.rowLengths[1]);
    TEST_ASSERT_EQUAL(2, s.gridWidth);
    TEST_ASSERT_EQUAL(2, s.gridHeight);
    TEST_ASSERT_EQUAL(1, s.display.rotation);
    TEST_ASSERT_EQUAL(116, s.display.brightness);
    TEST_ASSERT_EQUAL(5, s.repeatS);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_grid_2x2);
    RUN_TEST(test_grid_uneven_rows_use_the_longest);
    RUN_TEST(test_grid_vertical_swaps);
    RUN_TEST(test_grid_72_fits);
    RUN_TEST(test_grid_more_than_72_positions_refused);
    RUN_TEST(test_grid_bad_rows_refused);
    RUN_TEST(test_duty_ends);
    RUN_TEST(test_duty_gamma);
    RUN_TEST(test_duty_1_percent_stays_on);
    RUN_TEST(test_to_mailbox_defaults);
    return UNITY_END();
}
