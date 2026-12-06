#pragma once

// Copy to include/config.local.h (gitignored) to override defaults from config.h and pins.h
// without editing tracked files. Wi-Fi/MQTT credentials will go here in Milestone 4.

// Example: final 2x2 WS2812B matrix
// #define AQI_LED_RGBW 0
// #define AQI_LED_COUNT 4
// #define AQI_LED_PIN 3

// Example: dimmer LEDs
// #define AQI_LED_BRIGHTNESS 8
// #define AQI_LED_FALLBACK_BRIGHTNESS 2
// #define AQI_LED_DARK_BRIGHTNESS 0

// Example: run the bring-up color/white/chase instead of status LEDs
// #define AQI_LED_DIAGNOSTIC 1

// Optional thresholds for moderate, elevated, poor, and very poor:
// #define AQI_CO2_THRESHOLDS 800, 1000, 1400, 2000
// #define AQI_VOC_THRESHOLDS 150, 200, 300, 400
// #define AQI_NOX_THRESHOLDS 10, 50, 100, 200
