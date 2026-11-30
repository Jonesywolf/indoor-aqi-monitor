#include <unity.h>

#include "BringUp.h"
#include "Sen66.h"

using aqi::BringUpPattern;
using aqi::IntervalTimer;
using aqi::Rgbw;

class FakeSen66Transport : public aqi::Sen66Transport {
public:
    FakeSen66Transport()
        : resetError(0),
          startError(0),
          readyError(0),
          readError(0),
          ready(false),
          resetCalls(0),
          startCalls(0),
          readyCalls(0),
          readCalls(0) {
        readings.pm1 = 123;
        readings.pm2p5 = 456;
        readings.pm4 = 789;
        readings.pm10 = 1011;
        readings.humidity = 4567;
        readings.temperature = 5000;
        readings.vocIndex = 1000;
        readings.noxIndex = 10;
        readings.co2 = 800;
    }

    int16_t reset() override {
        ++resetCalls;
        return resetError;
    }
    int16_t startMeasurement() override {
        ++startCalls;
        return startError;
    }
    int16_t dataReady(bool &dataReady) override {
        ++readyCalls;
        dataReady = ready;
        return readyError;
    }
    int16_t read(aqi::Sen66RawReadings &out) override {
        ++readCalls;
        out = readings;
        return readError;
    }

    int16_t resetError;
    int16_t startError;
    int16_t readyError;
    int16_t readError;
    bool ready;
    uint16_t resetCalls;
    uint16_t startCalls;
    uint16_t readyCalls;
    uint16_t readCalls;
    aqi::Sen66RawReadings readings;
};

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

static void test_sen66_startup_is_timed_and_waits_for_data_ready() {
    FakeSen66Transport transport;
    aqi::Sen66Monitor sensor(transport);
    sensor.begin(100);

    TEST_ASSERT_EQUAL_UINT16(1, transport.resetCalls);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(aqi::Sen66State::Settling),
                          static_cast<int>(sensor.state()));
    sensor.update(100 + aqi::Sen66Monitor::kResetSettleMs - 1);
    TEST_ASSERT_EQUAL_UINT16(0, transport.startCalls);

    sensor.update(100 + aqi::Sen66Monitor::kResetSettleMs);
    TEST_ASSERT_EQUAL_UINT16(1, transport.startCalls);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(aqi::Sen66State::WarmingUp),
                          static_cast<int>(sensor.state()));
    sensor.update(100 + aqi::Sen66Monitor::kResetSettleMs +
                   aqi::Sen66Monitor::kFirstReadDelayMs - 1);
    TEST_ASSERT_EQUAL_UINT16(0, transport.readyCalls);

    sensor.update(100 + aqi::Sen66Monitor::kResetSettleMs +
                  aqi::Sen66Monitor::kFirstReadDelayMs);
    TEST_ASSERT_EQUAL_UINT16(1, transport.readyCalls);
    TEST_ASSERT_EQUAL_UINT16(0, transport.readCalls);
    TEST_ASSERT_FALSE(sensor.hasSample());

    transport.ready = true;
    sensor.update(100 + aqi::Sen66Monitor::kResetSettleMs +
                  aqi::Sen66Monitor::kFirstReadDelayMs +
                  aqi::Sen66Monitor::kPollIntervalMs);
    TEST_ASSERT_EQUAL_UINT16(2, transport.readyCalls);
    TEST_ASSERT_EQUAL_UINT16(1, transport.readCalls);
    TEST_ASSERT_TRUE(sensor.hasSample());
}

static void test_sen66_decodes_units_and_tracks_each_metric() {
    FakeSen66Transport transport;
    transport.ready = true;
    aqi::Sen66Monitor sensor(transport);
    sensor.begin(0);
    sensor.update(aqi::Sen66Monitor::kResetSettleMs);
    sensor.update(aqi::Sen66Monitor::kResetSettleMs + aqi::Sen66Monitor::kFirstReadDelayMs);

    TEST_ASSERT_TRUE(sensor.hasSample());
    TEST_ASSERT_EQUAL_UINT32(2300, sensor.lastSampleAt());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(aqi::Sen66State::Measuring),
                          static_cast<int>(sensor.state()));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.3f,
                             sensor.measurement(aqi::Sen66Metric::Pm1).value);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 45.6f,
                             sensor.measurement(aqi::Sen66Metric::Pm2p5).value);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 78.9f,
                             sensor.measurement(aqi::Sen66Metric::Pm4).value);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 101.1f,
                             sensor.measurement(aqi::Sen66Metric::Pm10).value);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 45.67f,
                             sensor.measurement(aqi::Sen66Metric::Humidity).value);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f,
                             sensor.measurement(aqi::Sen66Metric::Temperature).value);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f,
                             sensor.measurement(aqi::Sen66Metric::VocIndex).value);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.0f,
                             sensor.measurement(aqi::Sen66Metric::NoxIndex).value);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 800.0f,
                             sensor.measurement(aqi::Sen66Metric::Co2).value);
    TEST_ASSERT_TRUE(sensor.isAvailable(aqi::Sen66Metric::Pm1, 5299));
    TEST_ASSERT_TRUE(sensor.hasAvailableMeasurement(5299));
    TEST_ASSERT_FALSE(sensor.isAvailable(aqi::Sen66Metric::Pm1, 5300));
    TEST_ASSERT_FALSE(sensor.hasAvailableMeasurement(5300));
}

static void test_sen66_unknown_values_are_unavailable_without_zeroing_last_good() {
    FakeSen66Transport transport;
    transport.ready = true;
    aqi::Sen66Monitor sensor(transport);
    sensor.begin(0);
    sensor.update(aqi::Sen66Monitor::kResetSettleMs);
    sensor.update(aqi::Sen66Monitor::kResetSettleMs + aqi::Sen66Monitor::kFirstReadDelayMs);

    transport.readings.pm1 = 0xFFFF;
    transport.readings.temperature = 0x7FFF;
    sensor.update(2550);

    const aqi::Sen66Measurement &pm1 = sensor.measurement(aqi::Sen66Metric::Pm1);
    TEST_ASSERT_FALSE(pm1.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.3f, pm1.value);
    TEST_ASSERT_EQUAL_UINT32(2300, pm1.updatedAt);
    TEST_ASSERT_FALSE(sensor.isAvailable(aqi::Sen66Metric::Pm1, 2550));
    TEST_ASSERT_FALSE(sensor.measurement(aqi::Sen66Metric::Temperature).valid);
    TEST_ASSERT_TRUE(sensor.isAvailable(aqi::Sen66Metric::Humidity, 2550));
}

static void test_sen66_i2c_errors_invalidate_data_and_retry_after_backoff() {
    FakeSen66Transport transport;
    transport.resetError = 7;
    aqi::Sen66Monitor sensor(transport);
    sensor.begin(1000);

    TEST_ASSERT_EQUAL_INT(static_cast<int>(aqi::Sen66State::Backoff),
                          static_cast<int>(sensor.state()));
    TEST_ASSERT_EQUAL_INT(7, sensor.lastError());
    sensor.update(1000 + aqi::Sen66Monitor::kRetryBackoffMs - 1);
    TEST_ASSERT_EQUAL_UINT16(1, transport.resetCalls);

    transport.resetError = 0;
    sensor.update(1000 + aqi::Sen66Monitor::kRetryBackoffMs);
    TEST_ASSERT_EQUAL_UINT16(2, transport.resetCalls);
    sensor.update(1000 + aqi::Sen66Monitor::kRetryBackoffMs +
                  aqi::Sen66Monitor::kResetSettleMs);
    transport.readyError = 8;
    sensor.update(1000 + aqi::Sen66Monitor::kRetryBackoffMs +
                  aqi::Sen66Monitor::kResetSettleMs +
                  aqi::Sen66Monitor::kFirstReadDelayMs);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(aqi::Sen66State::Backoff),
                          static_cast<int>(sensor.state()));
    TEST_ASSERT_EQUAL_INT(8, sensor.lastError());
    TEST_ASSERT_FALSE(sensor.measurement(aqi::Sen66Metric::Pm1).valid);
}

static void test_sen66_measurement_read_error_enters_backoff() {
    FakeSen66Transport transport;
    transport.ready = true;
    transport.readError = 11;
    aqi::Sen66Monitor sensor(transport);
    sensor.begin(0);
    sensor.update(aqi::Sen66Monitor::kResetSettleMs);
    sensor.update(aqi::Sen66Monitor::kResetSettleMs + aqi::Sen66Monitor::kFirstReadDelayMs);

    TEST_ASSERT_EQUAL_UINT16(1, transport.readCalls);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(aqi::Sen66State::Backoff),
                          static_cast<int>(sensor.state()));
    TEST_ASSERT_EQUAL_INT(11, sensor.lastError());
    TEST_ASSERT_FALSE(sensor.isAvailable(aqi::Sen66Metric::Pm1, 2300));
}

static void test_sen66_recovers_and_resumes_readings_after_backoff() {
    FakeSen66Transport transport;
    transport.ready = true;
    transport.readError = 11;
    aqi::Sen66Monitor sensor(transport);
    sensor.begin(0);
    sensor.update(aqi::Sen66Monitor::kResetSettleMs);
    sensor.update(aqi::Sen66Monitor::kResetSettleMs + aqi::Sen66Monitor::kFirstReadDelayMs);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(aqi::Sen66State::Backoff),
                          static_cast<int>(sensor.state()));

    transport.readError = 0;
    const uint32_t retryAt =
        aqi::Sen66Monitor::kResetSettleMs + aqi::Sen66Monitor::kFirstReadDelayMs +
        aqi::Sen66Monitor::kRetryBackoffMs;
    sensor.update(retryAt);
    sensor.update(retryAt + aqi::Sen66Monitor::kResetSettleMs);
    sensor.update(retryAt + aqi::Sen66Monitor::kResetSettleMs +
                  aqi::Sen66Monitor::kFirstReadDelayMs);

    TEST_ASSERT_EQUAL_UINT16(2, transport.resetCalls);
    TEST_ASSERT_EQUAL_UINT16(2, transport.startCalls);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(aqi::Sen66State::Measuring),
                          static_cast<int>(sensor.state()));
    TEST_ASSERT_TRUE(sensor.isAvailable(aqi::Sen66Metric::Pm1,
                                        retryAt + aqi::Sen66Monitor::kResetSettleMs +
                                            aqi::Sen66Monitor::kFirstReadDelayMs));
}

static void test_sen66_timers_survive_millis_rollover() {
    FakeSen66Transport transport;
    transport.ready = true;
    aqi::Sen66Monitor sensor(transport);
    const uint32_t start = 0xFFFFFF00u;
    sensor.begin(start);
    sensor.update(start + aqi::Sen66Monitor::kResetSettleMs);
    sensor.update(start + aqi::Sen66Monitor::kResetSettleMs +
                  aqi::Sen66Monitor::kFirstReadDelayMs);

    const uint32_t sampleAt =
        start + aqi::Sen66Monitor::kResetSettleMs + aqi::Sen66Monitor::kFirstReadDelayMs;
    TEST_ASSERT_TRUE(sensor.isAvailable(aqi::Sen66Metric::Pm1,
                                        sampleAt + aqi::Sen66Monitor::kStaleAfterMs - 1));
    TEST_ASSERT_FALSE(sensor.isAvailable(aqi::Sen66Metric::Pm1,
                                         sampleAt + aqi::Sen66Monitor::kStaleAfterMs));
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
    RUN_TEST(test_sen66_startup_is_timed_and_waits_for_data_ready);
    RUN_TEST(test_sen66_decodes_units_and_tracks_each_metric);
    RUN_TEST(test_sen66_unknown_values_are_unavailable_without_zeroing_last_good);
    RUN_TEST(test_sen66_i2c_errors_invalidate_data_and_retry_after_backoff);
    RUN_TEST(test_sen66_measurement_read_error_enters_backoff);
    RUN_TEST(test_sen66_recovers_and_resumes_readings_after_backoff);
    RUN_TEST(test_sen66_timers_survive_millis_rollover);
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
