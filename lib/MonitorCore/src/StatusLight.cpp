#include "StatusLight.h"

#include <cmath>

namespace aqi {

Rgbw statusColor(IndoorLevel level, uint32_t sinceChangeMs) {
    const Rgbw off = {};
    const uint32_t phase = sinceChangeMs % 2048;
    switch (level) {
        case IndoorLevel::Good: return {0, 255, 0, 0};
        case IndoorLevel::Moderate: return {255, 255, 0, 0};
        case IndoorLevel::Elevated: return {255, 128, 0, 0};
        case IndoorLevel::Poor: return {255, 0, 0, 0};
        case IndoorLevel::VeryPoor: return {180, 0, 255, 0};
        case IndoorLevel::NotReady: return phase < 1024 ? Rgbw{0, 255, 255, 0} : off;
        case IndoorLevel::NoSensor: return phase < 256 ? Rgbw{0, 0, 255, 0} : off;
        case IndoorLevel::Fault:
            return (phase < 256 || (phase >= 512 && phase < 768)) ? Rgbw{255, 0, 255, 0} : off;
    }
    return off;
}

AmbientBrightness::AmbientBrightness(uint8_t cap, uint8_t minimum, uint8_t fallback)
    : cap_(cap), minimum_(minimum < cap ? minimum : cap),
      fallback_(fallback < cap ? fallback : cap) {}

uint8_t AmbientBrightness::update(const LuxReading &sample, uint32_t now) {
    if (!sample.valid || !std::isfinite(sample.lux) || sample.lux < 0.0f ||
        elapsed(now, sample.updatedAt, kStaleAfterMs)) {
        hasSample_ = false;
        return fallback_;
    }
    if (!hasSample_ || sample.updatedAt != lastAt_) {
        if (!hasSample_ || elapsed(sample.updatedAt, lastAt_, kStaleAfterMs)) {
            filtered_ = sample.lux;
            band_ = 0;
        } else {
            filtered_ += (sample.lux - filtered_) * 0.25f;
        }
        hasSample_ = true;
        lastAt_ = sample.updatedAt;

        constexpr float enter[] = {5.0f, 50.0f};
        constexpr float exit[] = {4.0f, 40.0f};
        while (band_ < 2 && filtered_ >= enter[band_]) {
            ++band_;
        }
        while (band_ > 0 && filtered_ < exit[band_ - 1]) {
            --band_;
        }
    }
    return band_ == 0 ? minimum_ : (band_ == 1 ? (minimum_ + cap_) / 2 : cap_);
}

}  // namespace aqi
