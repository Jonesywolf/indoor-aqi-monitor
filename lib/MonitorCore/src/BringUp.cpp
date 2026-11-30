#include "BringUp.h"

namespace aqi {

namespace {
const Rgbw kOff = {0, 0, 0, 0};
const Rgbw kSolid[BringUpPattern::kSolidSteps] = {
    {255, 0, 0, 0},  // red
    {0, 255, 0, 0},  // green
    {0, 0, 255, 0},  // blue
    {0, 0, 0, 255},  // white (dedicated channel on RGBW, mixed on RGB)
    {0, 0, 0, 0},    // off
};
const char *const kSolidNames[BringUpPattern::kSolidSteps] = {
    "red", "green", "blue", "white", "off",
};
const Rgbw kChase = {0, 0, 0, 255};

uint8_t saturatingAdd(uint8_t a, uint8_t b) {
    unsigned sum = static_cast<unsigned>(a) + b;
    return static_cast<uint8_t>(sum > 255 ? 255 : sum);
}
}  // namespace

uint8_t scaleChannel(uint8_t value, uint8_t brightness) {
    return static_cast<uint8_t>((static_cast<unsigned>(value) * brightness + 127) / 255);
}

Rgbw renderColor(const Rgbw &source, uint8_t brightness, bool hasWhiteChannel) {
    Rgbw adapted = source;
    if (!hasWhiteChannel) {
        adapted.r = saturatingAdd(adapted.r, adapted.w);
        adapted.g = saturatingAdd(adapted.g, adapted.w);
        adapted.b = saturatingAdd(adapted.b, adapted.w);
        adapted.w = 0;
    }
    Rgbw out = {
        scaleChannel(adapted.r, brightness),
        scaleChannel(adapted.g, brightness),
        scaleChannel(adapted.b, brightness),
        scaleChannel(adapted.w, brightness),
    };
    return out;
}

BringUpPattern::BringUpPattern(uint16_t ledCount, uint32_t stepMs)
    : ledCount_(ledCount), step_(0), timer_(stepMs) {}

void BringUpPattern::begin(uint32_t now) {
    step_ = 0;
    timer_.start(now);
}

bool BringUpPattern::update(uint32_t now) {
    if (!timer_.due(now)) {
        return false;
    }
    step_ = static_cast<uint16_t>((step_ + 1) % stepCount());
    return true;
}

const char *BringUpPattern::stepName() const {
    return step_ < kSolidSteps ? kSolidNames[step_] : "chase";
}

Rgbw BringUpPattern::pixelColor(uint16_t index) const {
    if (index >= ledCount_) {
        return kOff;
    }
    if (step_ < kSolidSteps) {
        return kSolid[step_];
    }
    return index == step_ - kSolidSteps ? kChase : kOff;
}

}  // namespace aqi
