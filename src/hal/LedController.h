#pragma once

#include <stdint.h>

#include "BringUp.h"

// Thin wrapper around the addressable LED driver. Pixel format and color order come from
// config.h, so swapping SK6812 RGBW for WS2812B RGB needs no application changes.
class LedController {
public:
    void begin();
    void setBrightness(uint8_t brightness) { brightness_ = brightness; }
    uint8_t brightness() const { return brightness_; }
    uint16_t count() const;
    bool hasWhiteChannel() const;
    const char *formatName() const;

    // Renders unscaled source colors through the brightness cap and pushes one frame.
    void show(const aqi::BringUpPattern &pattern);
    void show(const aqi::Rgbw &color);
    void clear();

private:
    uint8_t brightness_ = 0;
};
