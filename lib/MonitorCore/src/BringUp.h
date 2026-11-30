#pragma once

// Hardware-independent bring-up logic shared by the firmware and the test suite.
// No Arduino headers here: everything is driven by caller-supplied millisecond timestamps.

#include <stdint.h>

namespace aqi {

struct Rgbw {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t w;
};

inline bool operator==(const Rgbw &a, const Rgbw &b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.w == b.w;
}

// Rollover-safe: correct across the 32-bit millis() wrap (~49.7 days).
inline bool elapsed(uint32_t now, uint32_t since, uint32_t interval) {
    return static_cast<uint32_t>(now - since) >= interval;
}

class IntervalTimer {
public:
    explicit IntervalTimer(uint32_t intervalMs) : interval_(intervalMs), last_(0) {}

    void start(uint32_t now) { last_ = now; }

    // Re-arms from `now` rather than `last + interval`, so a long stall yields one
    // event instead of a burst of catch-up events.
    bool due(uint32_t now) {
        if (!elapsed(now, last_, interval_)) {
            return false;
        }
        last_ = now;
        return true;
    }

private:
    uint32_t interval_;
    uint32_t last_;
};

uint8_t scaleChannel(uint8_t value, uint8_t brightness);

// Applies brightness to an unscaled source color and adapts it to the pixel format.
// RGB pixels have no white channel, so white is folded into R/G/B (saturating).
Rgbw renderColor(const Rgbw &source, uint8_t brightness, bool hasWhiteChannel);

// Diagnostic sequence: solid red, green, blue, white, off, then a single-pixel chase
// across every configured LED so count and wiring order can be checked by eye.
class BringUpPattern {
public:
    static const uint16_t kSolidSteps = 5;

    BringUpPattern(uint16_t ledCount, uint32_t stepMs);

    void begin(uint32_t now);
    // Returns true when the step changed and the LEDs should be redrawn.
    bool update(uint32_t now);

    uint16_t step() const { return step_; }
    uint16_t stepCount() const { return static_cast<uint16_t>(kSolidSteps + ledCount_); }
    uint16_t ledCount() const { return ledCount_; }
    const char *stepName() const;
    // Unscaled color for a pixel in the current step; out-of-range pixels are off.
    Rgbw pixelColor(uint16_t index) const;

private:
    uint16_t ledCount_;
    uint16_t step_;
    IntervalTimer timer_;
};

// Tracks the longest loop iteration between status reports.
class LoopStats {
public:
    LoopStats() : worst_(0) {}
    void record(uint32_t durationUs) {
        if (durationUs > worst_) {
            worst_ = durationUs;
        }
    }
    // Returns the worst duration since the previous call and resets it.
    uint32_t takeWorst() {
        uint32_t worst = worst_;
        worst_ = 0;
        return worst;
    }

private:
    uint32_t worst_;
};

}  // namespace aqi
