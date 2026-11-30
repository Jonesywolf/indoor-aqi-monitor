#pragma once

// Build-time configuration. Every value can be overridden either with a -D build flag
// (see platformio.ini) or in an optional, gitignored include/config.local.h
// (copy include/config.local.example.h). Secrets will live in config.local.h only.

#if defined(__has_include)
#if __has_include("config.local.h")
#include "config.local.h"
#endif
#endif

// --- LEDs -------------------------------------------------------------------
// Provisional, NOT yet verified on hardware: GPIO 3, four pixels.
#ifndef AQI_LED_PIN
#define AQI_LED_PIN 3
#endif

#ifndef AQI_LED_COUNT
#define AQI_LED_COUNT 4
#endif

// 1 = 4-channel pixels (temporary SK6812 RGBW), 0 = 3-channel (final WS2812B matrix).
#ifndef AQI_LED_RGBW
#define AQI_LED_RGBW 1
#endif

// Optional NeoPixel color-order constant (e.g. NEO_GRBW, NEO_RGBW, NEO_GRB). When unset,
// defaults to NEO_GRBW for RGBW and NEO_GRB for RGB; see src/hal/LedController.cpp.
// #define AQI_LED_ORDER NEO_GRBW

// Global brightness cap, 0 (off) .. 255. Kept low for a bedroom and for USB power budgets.
#ifndef AQI_LED_BRIGHTNESS
#define AQI_LED_BRIGHTNESS 24
#endif

// --- I2C --------------------------------------------------------------------
#ifndef AQI_I2C_SDA_PIN
#define AQI_I2C_SDA_PIN 6
#endif

#ifndef AQI_I2C_SCL_PIN
#define AQI_I2C_SCL_PIN 7
#endif

#ifndef AQI_SEN66_I2C_ADDRESS
#define AQI_SEN66_I2C_ADDRESS 0x6B
#endif

#ifndef AQI_I2C_TIMEOUT_MS
#define AQI_I2C_TIMEOUT_MS 30
#endif

#ifndef AQI_MAX_SENSOR_OPERATION_US
#define AQI_MAX_SENSOR_OPERATION_US 75000
#endif

// --- Serial and timing ------------------------------------------------------
#ifndef AQI_SERIAL_BAUD
#define AQI_SERIAL_BAUD 115200
#endif

#ifndef AQI_BRINGUP_STEP_MS
#define AQI_BRINGUP_STEP_MS 1000
#endif

#ifndef AQI_STATUS_INTERVAL_MS
#define AQI_STATUS_INTERVAL_MS 5000
#endif

// --- Validation -------------------------------------------------------------
static_assert(AQI_LED_COUNT > 0 && AQI_LED_COUNT <= 256, "AQI_LED_COUNT must be 1..256");
static_assert(AQI_LED_RGBW == 0 || AQI_LED_RGBW == 1, "AQI_LED_RGBW must be 0 or 1");
static_assert(AQI_LED_BRIGHTNESS >= 0 && AQI_LED_BRIGHTNESS <= 255,
              "AQI_LED_BRIGHTNESS must be 0..255");
static_assert(AQI_BRINGUP_STEP_MS > 0 && AQI_STATUS_INTERVAL_MS > 0,
              "timer intervals must be non-zero");
static_assert(AQI_I2C_TIMEOUT_MS > 0, "AQI_I2C_TIMEOUT_MS must be non-zero");
static_assert(AQI_MAX_SENSOR_OPERATION_US > 0,
              "AQI_MAX_SENSOR_OPERATION_US must be non-zero");

// ESP32-C3: GPIO 0-21 exist; 18/19 are the native USB D-/D+ used for Serial and flashing.
#define AQI_PIN_IS_USABLE(pin) ((pin) >= 0 && (pin) <= 21 && (pin) != 18 && (pin) != 19)
static_assert(AQI_PIN_IS_USABLE(AQI_LED_PIN), "AQI_LED_PIN is not a usable ESP32-C3 GPIO");
static_assert(AQI_PIN_IS_USABLE(AQI_I2C_SDA_PIN) && AQI_PIN_IS_USABLE(AQI_I2C_SCL_PIN),
              "I2C pins are not usable ESP32-C3 GPIOs");
static_assert(AQI_LED_PIN != AQI_I2C_SDA_PIN && AQI_LED_PIN != AQI_I2C_SCL_PIN &&
                  AQI_I2C_SDA_PIN != AQI_I2C_SCL_PIN,
              "LED and I2C pins must be distinct");
