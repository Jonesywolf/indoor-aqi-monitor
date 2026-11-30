#include <unity.h>

#include "BringUp.h"

using aqi::BringUpPattern;
using aqi::IntervalTimer;
using aqi::Rgbw;

void setUp() {}
void tearDown() {}

static void assertColor(const Rgbw &expected, const Rgbw &actual) {
    TEST_ASSERT_EQUAL_UINT8(expected.r, actual.r);
    TEST_ASSERT_EQUAL_UINT8(expected.g, actual.g);
    TEST_ASSERT_EQUAL_UINT8(expected.b, actual.b);
    TEST_ASSERT_EQUAL_UINT8(expected.w, actual.w);
}

static void test_timer_fires_exactly_at_deadline() {
    IntervalTimer timer(1000);
    timer.start(500);
    TEST_ASSERT_FALSE(timer.due(1499));
    TEST_ASSERT_TRUE(timer.due(1500));
    TEST_ASSERT_FALSE(timer.due(1500));
}

static void test_timer_survives_millis_rollover() {
    IntervalTimer timer(1000);
    timer.start(0xFFFFFF00u);
    TEST_ASSERT_FALSE(timer.due(0x000002E7u));  // 999 ms later, after wrap
    TEST_ASSERT_TRUE(timer.due(0x000002E8u));   // 1000 ms later
}

static void test_timer_does_not_burst_after_stall() {
    IntervalTimer timer(1000);
    timer.start(0);
    TEST_ASSERT_TRUE(timer.due(10000));
    TEST_ASSERT_FALSE(timer.due(10001));
    TEST_ASSERT_FALSE(timer.due(10999));
    TEST_ASSERT_TRUE(timer.due(11000));
}

static void test_pattern_sequence_and_wrap() {
    BringUpPattern pattern(4, 100);
    pattern.begin(0);
    TEST_ASSERT_EQUAL_UINT16(9, pattern.stepCount());
    TEST_ASSERT_EQUAL_STRING("red", pattern.stepName());
    TEST_ASSERT_FALSE(pattern.update(99));

    const char *expected[] = {"green", "blue", "white", "off", "chase", "chase", "chase", "chase",
                              "red"};
    uint32_t now = 0;
    for (const char *name : expected) {
        now += 100;
        TEST_ASSERT_TRUE(pattern.update(now));
        TEST_ASSERT_EQUAL_STRING(name, pattern.stepName());
    }
    TEST_ASSERT_EQUAL_UINT16(0, pattern.step());
}

static void test_pattern_solid_white_and_off() {
    BringUpPattern pattern(4, 100);
    pattern.begin(0);
    for (uint32_t t = 100; t <= 300; t += 100) pattern.update(t);  // -> white
    for (uint16_t i = 0; i < 4; ++i) assertColor({0, 0, 0, 255}, pattern.pixelColor(i));
    pattern.update(400);  // -> off
    for (uint16_t i = 0; i < 4; ++i) assertColor({0, 0, 0, 0}, pattern.pixelColor(i));
}

static void test_chase_lights_one_pixel_at_a_time_within_count() {
    BringUpPattern pattern(3, 100);
    pattern.begin(0);
    uint32_t now = 0;
    for (int i = 0; i < 5; ++i) pattern.update(now += 100);  // first chase step

    for (uint16_t lit = 0; lit < 3; ++lit) {
        for (uint16_t i = 0; i < 3; ++i) {
            TEST_ASSERT_EQUAL_UINT8(i == lit ? 255 : 0, pattern.pixelColor(i).w);
        }
        assertColor({0, 0, 0, 0}, pattern.pixelColor(3));  // beyond configured count
        pattern.update(now += 100);
    }
    TEST_ASSERT_EQUAL_STRING("red", pattern.stepName());
}

static void test_brightness_scales_all_channels_including_white() {
    assertColor({128, 64, 0, 128}, aqi::renderColor({255, 128, 0, 255}, 128, true));
    assertColor({255, 128, 1, 255}, aqi::renderColor({255, 128, 1, 255}, 255, true));
}

static void test_zero_brightness_is_fully_off() {
    assertColor({0, 0, 0, 0}, aqi::renderColor({255, 255, 255, 255}, 0, true));
    assertColor({0, 0, 0, 0}, aqi::renderColor({255, 255, 255, 255}, 0, false));
}

static void test_low_brightness_keeps_dim_colors_visible_but_rounds_tiny_ones_off() {
    TEST_ASSERT_EQUAL_UINT8(1, aqi::scaleChannel(255, 1));
    TEST_ASSERT_EQUAL_UINT8(0, aqi::scaleChannel(1, 1));
}

static void test_repeated_rendering_does_not_accumulate_dimming() {
    Rgbw source = {200, 100, 50, 25};
    Rgbw first = aqi::renderColor(source, 24, true);
    for (int i = 0; i < 100; ++i) {
        assertColor(first, aqi::renderColor(source, 24, true));
    }
}

static void test_rgb_mode_folds_white_and_never_drives_fourth_channel() {
    assertColor({255, 255, 255, 0}, aqi::renderColor({0, 0, 0, 255}, 255, false));
    assertColor({255, 205, 205, 0}, aqi::renderColor({100, 50, 50, 155}, 255, false));
    assertColor({255, 0, 0, 0}, aqi::renderColor({255, 0, 0, 0}, 255, false));
}

static void test_loop_stats_reports_and_resets_worst() {
    aqi::LoopStats stats;
    stats.record(40);
    stats.record(900);
    stats.record(120);
    TEST_ASSERT_EQUAL_UINT32(900, stats.takeWorst());
    TEST_ASSERT_EQUAL_UINT32(0, stats.takeWorst());
}

static int runTests() {
    UNITY_BEGIN();
    RUN_TEST(test_timer_fires_exactly_at_deadline);
    RUN_TEST(test_timer_survives_millis_rollover);
    RUN_TEST(test_timer_does_not_burst_after_stall);
    RUN_TEST(test_pattern_sequence_and_wrap);
    RUN_TEST(test_pattern_solid_white_and_off);
    RUN_TEST(test_chase_lights_one_pixel_at_a_time_within_count);
    RUN_TEST(test_brightness_scales_all_channels_including_white);
    RUN_TEST(test_zero_brightness_is_fully_off);
    RUN_TEST(test_low_brightness_keeps_dim_colors_visible_but_rounds_tiny_ones_off);
    RUN_TEST(test_repeated_rendering_does_not_accumulate_dimming);
    RUN_TEST(test_rgb_mode_folds_white_and_never_drives_fourth_channel);
    RUN_TEST(test_loop_stats_reports_and_resets_worst);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>

void setup() {
    delay(2000);  // let the USB CDC port enumerate so the test runner sees all output
    runTests();
}

void loop() {}
#else
int main() {
    return runTests();
}
#endif
