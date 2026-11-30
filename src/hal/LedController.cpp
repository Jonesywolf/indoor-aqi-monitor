#include "hal/LedController.h"

#include <Adafruit_NeoPixel.h>

#include "config.h"

#ifndef AQI_LED_ORDER
#if AQI_LED_RGBW
#define AQI_LED_ORDER NEO_GRBW
#else
#define AQI_LED_ORDER NEO_GRB
#endif
#endif

// NeoPixel encodes the white offset in bits 6-7; RGB orders set it equal to the red offset.
static_assert(((((AQI_LED_ORDER) >> 6) & 3) != (((AQI_LED_ORDER) >> 4) & 3)) == (AQI_LED_RGBW != 0),
              "AQI_LED_ORDER channel count does not match AQI_LED_RGBW");

namespace {
Adafruit_NeoPixel strip(AQI_LED_COUNT, AQI_LED_PIN, AQI_LED_ORDER + NEO_KHZ800);
}

void LedController::begin() {
    strip.begin();
    clear();
}

uint16_t LedController::count() const {
    return AQI_LED_COUNT;
}

bool LedController::hasWhiteChannel() const {
    return AQI_LED_RGBW != 0;
}

const char *LedController::formatName() const {
    return AQI_LED_RGBW ? "RGBW" : "RGB";
}

void LedController::show(const aqi::BringUpPattern &pattern) {
    for (uint16_t i = 0; i < AQI_LED_COUNT; ++i) {
        aqi::Rgbw c = aqi::renderColor(pattern.pixelColor(i), brightness_, hasWhiteChannel());
        strip.setPixelColor(i, c.r, c.g, c.b, c.w);
    }
    strip.show();
}

void LedController::show(const aqi::Rgbw &color) {
    const aqi::Rgbw c = aqi::renderColor(color, brightness_, hasWhiteChannel());
    strip.fill(strip.Color(c.r, c.g, c.b, c.w));
    strip.show();
}

void LedController::clear() {
    strip.clear();
    strip.show();
}
