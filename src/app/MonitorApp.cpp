#include "app/MonitorApp.h"

#include <Arduino.h>

#include "config.h"

MonitorApp::MonitorApp()
    : sen66_(sen66Transport_),
      pattern_(AQI_LED_COUNT, AQI_BRINGUP_STEP_MS),
      statusTimer_(AQI_STATUS_INTERVAL_MS) {}

void MonitorApp::begin() {
    Serial.begin(AQI_SERIAL_BAUD);
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
    // Don't stall when no USB host is reading; drop output instead.
    Serial.setTxTimeoutMs(0);
#endif

    leds_.begin();
    leds_.setBrightness(AQI_LED_BRIGHTNESS);

    uint32_t now = millis();
    pattern_.begin(now);
    statusTimer_.start(now);
    sen66Transport_.begin();
    sen66_.begin(now);
    leds_.show(pattern_);
    printConfig();
}

void MonitorApp::loop() {
    uint32_t startUs = micros();
    uint32_t now = millis();

    if (pattern_.update(now)) {
        leds_.show(pattern_);
    }
    uint32_t sensorStartUs = micros();
    sen66_.update(now);
    uint32_t sensorDurationUs = micros() - sensorStartUs;
    if (sensorDurationUs > AQI_MAX_SENSOR_OPERATION_US) {
        Serial.printf("[timing] SEN66 operation took %lu us (limit %lu us)\n",
                      static_cast<unsigned long>(sensorDurationUs),
                      static_cast<unsigned long>(AQI_MAX_SENSOR_OPERATION_US));
    }
    printSensorEvent(now);
    if (statusTimer_.due(now)) {
        printStatus(now);
    }

    loopStats_.record(micros() - startUs);
}

void MonitorApp::printConfig() {
    Serial.println();
    Serial.println(F("Indoor AQI Monitor - Milestone 2 SEN66 telemetry"));
    Serial.printf("LED: GPIO %d, %u x %s, brightness %u/255\n", AQI_LED_PIN,
                  static_cast<unsigned>(leds_.count()), leds_.formatName(),
                  static_cast<unsigned>(leds_.brightness()));
    Serial.printf("SEN66: I2C address 0x%02X, SDA %d, SCL %d, timeout %u ms\n",
                  AQI_SEN66_I2C_ADDRESS, AQI_I2C_SDA_PIN, AQI_I2C_SCL_PIN,
                  static_cast<unsigned>(AQI_I2C_TIMEOUT_MS));
}

void MonitorApp::printSensorEvent(uint32_t now) {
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
            printMeasurements(now);
            break;
        case aqi::Sen66Event::Error:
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
    Serial.printf("[status] uptime=%lus sensor=%s led=%u/%u:%s gpio=%d %ux%s bright=%u worst_loop=%luus\n",
                  static_cast<unsigned long>(now / 1000),
                  sensorStatus,
                  static_cast<unsigned>(pattern_.step() + 1),
                  static_cast<unsigned>(pattern_.stepCount()), pattern_.stepName(), AQI_LED_PIN,
                  static_cast<unsigned>(leds_.count()), leds_.formatName(),
                  static_cast<unsigned>(leds_.brightness()),
                  static_cast<unsigned long>(loopStats_.takeWorst()));
}
