#pragma once

// Pin overrides may be supplied by build flags or include/config.local.h.
#if defined(__has_include)
#if __has_include("config.local.h")
#include "config.local.h"
#endif
#endif

// ESP32-C3 SuperMini GPIO numbers; hardware wiring is not yet verified.
#ifndef AQI_LED_PIN
#define AQI_LED_PIN 3
#endif

#ifndef AQI_I2C_SDA_PIN
#define AQI_I2C_SDA_PIN 6
#endif

#ifndef AQI_I2C_SCL_PIN
#define AQI_I2C_SCL_PIN 7
#endif

// GPIO 18/19 are reserved for native USB.
#define AQI_PIN_IS_USABLE(pin) ((pin) >= 0 && (pin) <= 21 && (pin) != 18 && (pin) != 19)
static_assert(AQI_PIN_IS_USABLE(AQI_LED_PIN), "AQI_LED_PIN is not a usable ESP32-C3 GPIO");
static_assert(AQI_PIN_IS_USABLE(AQI_I2C_SDA_PIN) && AQI_PIN_IS_USABLE(AQI_I2C_SCL_PIN),
              "I2C pins are not usable ESP32-C3 GPIOs");
static_assert(AQI_LED_PIN != AQI_I2C_SDA_PIN && AQI_LED_PIN != AQI_I2C_SCL_PIN &&
                  AQI_I2C_SDA_PIN != AQI_I2C_SCL_PIN,
              "LED and I2C pins must be distinct");
