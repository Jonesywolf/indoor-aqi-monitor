#pragma once

#include "AirQuality.h"
#include "BringUp.h"

namespace aqi {

Rgbw statusColor(IndoorLevel level, uint32_t sinceChangeMs);

struct LuxReading {
    float lux;
    uint32_t updatedAt;
    bool valid;
};

class AmbientBrightness {
public:
    AmbientBrightness(uint8_t cap, uint8_t minimum, uint8_t fallback);
    uint8_t update(const LuxReading &sample, uint32_t now);

    static constexpr uint32_t kStaleAfterMs = 3000;

private:
    const uint8_t cap_;
    const uint8_t minimum_;
    const uint8_t fallback_;
    bool hasSample_ = false;
    uint32_t lastAt_ = 0;
    float filtered_ = 0.0f;
    uint8_t band_ = 0;
};

}  // namespace aqi
