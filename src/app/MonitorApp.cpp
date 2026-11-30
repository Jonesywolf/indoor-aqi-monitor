#include "app/MonitorApp.h"

#include <Arduino.h>

#include "config.h"

namespace {
constexpr aqi::SeverityThresholds kCo2 = {{AQI_CO2_THRESHOLDS}};
constexpr aqi::SeverityThresholds kVoc = {{AQI_VOC_THRESHOLDS}};
constexpr aqi::SeverityThresholds kNox = {{AQI_NOX_THRESHOLDS}};
static_assert(aqi::validThresholds(kCo2, 65534), "AQI_CO2_THRESHOLDS must increase within 0..65534");
static_assert(aqi::validThresholds(kVoc, 500), "AQI_VOC_THRESHOLDS must increase within 0..500");
static_assert(aqi::validThresholds(kNox, 500), "AQI_NOX_THRESHOLDS must increase within 0..500");
}  // namespace

MonitorApp::MonitorApp()
    : sen66_(sen66Transport_),
      indoorPolicy_(kCo2, kVoc, kNox),
      ambientBrightness_(AQI_LED_BRIGHTNESS, AQI_LED_DARK_BRIGHTNESS,
                         AQI_LED_FALLBACK_BRIGHTNESS),
      pattern_(AQI_LED_COUNT, AQI_BRINGUP_STEP_MS),
      statusTimer_(AQI_STATUS_INTERVAL_MS) {}

void MonitorApp::begin() {
    Serial.begin(AQI_SERIAL_BAUD);
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
    // Don't stall when no USB host is reading; drop output instead.
    Serial.setTxTimeoutMs(0);
#endif

    leds_.begin();

    uint32_t now = millis();
    lightSince_ = now;
    statusTimer_.start(now);
    if (AQI_LED_DIAGNOSTIC) {
        pattern_.begin(now);
        leds_.setBrightness(AQI_LED_BRIGHTNESS);
        leds_.show(pattern_);
    }
    sen66Transport_.begin();
    sen66_.begin(now);
    updateStatusLight(now);
    printConfig();
}

void MonitorApp::loop() {
    uint32_t startUs = micros();
    uint32_t now = millis();

    uint32_t sensorStartUs = micros();
    sen66_.update(now);
    uint32_t sensorDurationUs = micros() - sensorStartUs;
    if (sensorDurationUs > AQI_MAX_SENSOR_OPERATION_US) {
        Serial.printf("[timing] SEN66 operation took %lu us (limit %lu us)\n",
                      static_cast<unsigned long>(sensorDurationUs),
                      static_cast<unsigned long>(AQI_MAX_SENSOR_OPERATION_US));
    }
    handleSensorEvent(now);
    updateStatusLight(now);
    if (statusTimer_.due(now)) {
        printStatus(now);
    }

    loopStats_.record(micros() - startUs);
}

void MonitorApp::updateStatusLight(uint32_t now) {
    aqi::IndoorStatus next = indoorPolicy_.update(sen66_, now);
    if (sen66_.state() == aqi::Sen66State::Backoff) {
        next.level = Sen66Controller::isAddressNack(sen66_.lastError())
                         ? aqi::IndoorLevel::NoSensor : aqi::IndoorLevel::Fault;
    }
    if (next.level != indoor_.level) {
        lightSince_ = now;
    }
    indoor_ = next;

    if (AQI_LED_DIAGNOSTIC) {
        if (pattern_.update(now)) {
            leds_.show(pattern_);
        }
        return;
    }

    const uint8_t brightness = ambientBrightness_.update(ambientLight_.read(now), now);
    const aqi::Rgbw color = aqi::statusColor(indoor_.level, now - lightSince_);
    if (!(color == lastColor_) || brightness != leds_.brightness()) {
        lastColor_ = color;
        leds_.setBrightness(brightness);
        leds_.show(color);
    }
}

void MonitorApp::printConfig() {
    Serial.println();
    Serial.println(F("Indoor AQI Monitor - Milestone 3 scoring and status LEDs"));
    Serial.printf("LED: GPIO %d, %u x %s, brightness %u/255\n", AQI_LED_PIN,
                  static_cast<unsigned>(leds_.count()), leds_.formatName(),
                  static_cast<unsigned>(leds_.brightness()));
    Serial.printf("SEN66: I2C address 0x%02X, SDA %d, SCL %d, timeout %u ms\n",
                  AQI_SEN66_I2C_ADDRESS, AQI_I2C_SDA_PIN, AQI_I2C_SCL_PIN,
                  static_cast<unsigned>(AQI_I2C_TIMEOUT_MS));
}

void MonitorApp::handleSensorEvent(uint32_t now) {
    aqi::Sen66Event event;
    if (!sen66_.takeEvent(event)) {
        return;
    }

    switch (event) {
        case aqi::Sen66Event::ResetSent:
            Serial.println(F("[sensor] reset sent; settling"));
            break;
        case aqi::Sen66Event::MeasurementStarted:
            Serial.println(F("[sensor] continuous measurement started; warming up"));
            break;
        case aqi::Sen66Event::DataReceived:
            if (sen66_.isAvailable(aqi::Sen66Metric::Pm2p5, now)) {
                pm25_.add(sen66_.measurement(aqi::Sen66Metric::Pm2p5).value, now);
            } else {
                pm25_.reset();
            }
            printMeasurements(now);
            break;
        case aqi::Sen66Event::Error:
            pm25_.reset();
            Serial.printf("[sensor] I2C/driver error 0x%04X; retrying after %lu ms\n",
                          static_cast<unsigned>(static_cast<uint16_t>(sen66_.lastError())),
                          static_cast<unsigned long>(aqi::Sen66Monitor::kRetryBackoffMs));
            printMeasurements(now);
            break;
        case aqi::Sen66Event::None:
            break;
    }
}

void MonitorApp::printMeasurements(uint32_t now) {
    Serial.print(F("[sensor]"));
    for (uint8_t i = 0; i < aqi::kSen66MetricCount; ++i) {
        aqi::Sen66Metric metric = static_cast<aqi::Sen66Metric>(i);
        Serial.printf(" %s=", aqi::sen66MetricName(metric));
        if (sen66_.isAvailable(metric, now)) {
            Serial.printf("%.1f%s", sen66_.measurement(metric).value,
                          aqi::sen66MetricUnit(metric));
        } else {
            Serial.print(F("--"));
        }
    }
    Serial.println();
}

// Self-contained line so a monitor attached late still sees the configuration.
void MonitorApp::printStatus(uint32_t now) {
    const char *sensorStatus = aqi::sen66StateName(sen66_.state());
    if (sen66_.state() == aqi::Sen66State::Measuring &&
        !sen66_.hasAvailableMeasurement(now)) {
        sensorStatus = "stale";
    }
    const aqi::Pm25AqiEstimate estimate = pm25_.estimate(now);
    char estimateText[6] = "--";
    if (estimate.available) {
        snprintf(estimateText, sizeof(estimateText), "%u", static_cast<unsigned>(estimate.value));
    }
    char ledMode[24] = "status";
    if (AQI_LED_DIAGNOSTIC) {
        snprintf(ledMode, sizeof(ledMode), "%u/%u:%s", static_cast<unsigned>(pattern_.step() + 1),
                 static_cast<unsigned>(pattern_.stepCount()), pattern_.stepName());
    }
    const char *cause = indoor_.cause == aqi::Sen66Metric::Count
                            ? "--" : aqi::sen66MetricName(indoor_.cause);
    Serial.printf("[status] uptime=%lus sensor=%s indoor=%s cause=%s pm2.5_aqi_estimate_10min=%s"
                  " led=%s gpio=%d %ux%s bright=%u worst_loop=%luus\n",
                  static_cast<unsigned long>(now / 1000), sensorStatus,
                  aqi::indoorLevelName(indoor_.level), cause, estimateText, ledMode, AQI_LED_PIN,
                  static_cast<unsigned>(leds_.count()), leds_.formatName(),
                  static_cast<unsigned>(leds_.brightness()),
                  static_cast<unsigned long>(loopStats_.takeWorst()));
}
