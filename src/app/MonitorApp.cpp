#include "app/MonitorApp.h"

#include <Arduino.h>

#include "config.h"

MonitorApp::MonitorApp()
    : pattern_(AQI_LED_COUNT, AQI_BRINGUP_STEP_MS), statusTimer_(AQI_STATUS_INTERVAL_MS) {}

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
    leds_.show(pattern_);
    printConfig();
}

void MonitorApp::loop() {
    uint32_t startUs = micros();
    uint32_t now = millis();

    if (pattern_.update(now)) {
        leds_.show(pattern_);
    }
    if (statusTimer_.due(now)) {
        printStatus(now);
    }

    loopStats_.record(micros() - startUs);
}

void MonitorApp::printConfig() {
    Serial.println();
    Serial.println(F("Indoor AQI Monitor - Milestone 1 bring-up"));
    Serial.printf("LED: GPIO %d, %u x %s, brightness %u/255\n", AQI_LED_PIN,
                  static_cast<unsigned>(leds_.count()), leds_.formatName(),
                  static_cast<unsigned>(leds_.brightness()));
    Serial.printf("I2C reserved: SDA %d, SCL %d\n", AQI_I2C_SDA_PIN, AQI_I2C_SCL_PIN);
}

// Self-contained line so a monitor attached late still sees the configuration.
void MonitorApp::printStatus(uint32_t now) {
    Serial.printf("[status] uptime=%lus led=%u/%u:%s gpio=%d %ux%s bright=%u worst_loop=%luus\n",
                  static_cast<unsigned long>(now / 1000),
                  static_cast<unsigned>(pattern_.step() + 1),
                  static_cast<unsigned>(pattern_.stepCount()), pattern_.stepName(), AQI_LED_PIN,
                  static_cast<unsigned>(leds_.count()), leds_.formatName(),
                  static_cast<unsigned>(leds_.brightness()),
                  static_cast<unsigned long>(loopStats_.takeWorst()));
}
