#pragma once

#include "Sen66.h"

namespace aqi {

struct Pm25AqiEstimate {
    bool available;
    uint16_t value;
};

Pm25AqiEstimate pm25Aqi(float concentration);

class Pm25Window {
public:
    static constexpr uint32_t kWindowMs = 600000;

    void add(float concentration, uint32_t now);
    void reset();
    Pm25AqiEstimate estimate(uint32_t now);

private:
    // The SEN66 monitor cannot accept readings faster than its poll interval.
    static constexpr uint16_t kCapacity = kWindowMs / Sen66Monitor::kPollIntervalMs;
    void discardExpired(uint32_t now);

    uint32_t times_[kCapacity];
    uint16_t tenths_[kCapacity];
    uint32_t firstAt_ = 0;
    uint32_t lastAt_ = 0;
    uint32_t sum_ = 0;
    uint16_t head_ = 0;
    uint16_t count_ = 0;
    bool fullWindow_ = false;
};

enum class IndoorLevel : uint8_t {
    Good,
    Moderate,
    Elevated,
    Poor,
    VeryPoor,
    NotReady,
    NoSensor,
    Fault,
};

struct IndoorStatus {
    IndoorLevel level;
    Sen66Metric cause;
};

struct SeverityThresholds {
    float enter[4];
};

constexpr bool validThresholds(const SeverityThresholds &thresholds, float max) {
    return thresholds.enter[0] > 0 && thresholds.enter[0] < thresholds.enter[1] &&
           thresholds.enter[1] < thresholds.enter[2] &&
           thresholds.enter[2] < thresholds.enter[3] && thresholds.enter[3] <= max;
}

class IndoorStatusPolicy {
public:
    IndoorStatusPolicy(const SeverityThresholds &co2, const SeverityThresholds &voc,
                       const SeverityThresholds &nox);
    IndoorStatus update(const Sen66Monitor &sensor, uint32_t now);

private:
    const SeverityThresholds gasThresholds_[3];
    uint8_t levels_[4] = {};
};

const char *indoorLevelName(IndoorLevel level);

}  // namespace aqi
