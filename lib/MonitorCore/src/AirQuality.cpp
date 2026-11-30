#include "AirQuality.h"

#include <cmath>

#include "BringUp.h"

namespace aqi {
namespace {

struct Breakpoint {
    uint16_t pmLow;
    uint16_t pmHigh;
    uint16_t aqiLow;
    uint16_t aqiHigh;
};

// EPA 2024 PM2.5 breakpoints, in tenths of a microgram per cubic meter.
constexpr Breakpoint kPmBreakpoints[] = {
    {0, 90, 0, 50},       {91, 354, 51, 100},   {355, 554, 101, 150},
    {555, 1254, 151, 200}, {1255, 2254, 201, 300}, {2255, 3254, 301, 500},
};
constexpr float kMaxPm25 = 1000.0f;
constexpr Sen66Metric kPollutants[] = {
    Sen66Metric::Pm2p5, Sen66Metric::Co2, Sen66Metric::VocIndex, Sen66Metric::NoxIndex,
};

bool validPm25(float concentration) {
    return std::isfinite(concentration) && concentration >= 0.0f && concentration <= kMaxPm25;
}

uint16_t truncateTenths(float concentration) {
    // Compare against a breakpoint in the same representation as the sensor value.
    const uint16_t tenths = static_cast<uint16_t>(concentration * 10.0f + 0.5f);
    return concentration < static_cast<float>(tenths) / 10.0f ? tenths - 1 : tenths;
}

Pm25AqiEstimate aqiForTenths(uint16_t tenths) {
    const Breakpoint *band = &kPmBreakpoints[5];
    for (const Breakpoint &candidate : kPmBreakpoints) {
        if (tenths <= candidate.pmHigh) {
            band = &candidate;
            break;
        }
    }
    const uint32_t span = band->pmHigh - band->pmLow;
    const uint32_t offset = static_cast<uint32_t>(band->aqiHigh - band->aqiLow) *
                            (tenths - band->pmLow);
    return {true, static_cast<uint16_t>(band->aqiLow + (offset + span / 2) / span)};
}

uint8_t severity(float value, uint8_t oldLevel, const SeverityThresholds &thresholds,
                 bool particulate) {
    while (oldLevel < 4 && value >= thresholds.enter[oldLevel]) {
        ++oldLevel;
    }
    while (oldLevel > 0) {
        const float entry = thresholds.enter[oldLevel - 1];
        const float exit = particulate ? entry - 1.0f : entry * 0.95f;
        if (value >= exit) {
            break;
        }
        --oldLevel;
    }
    return oldLevel;
}

}  // namespace

Pm25AqiEstimate pm25Aqi(float concentration) {
    return validPm25(concentration) ? aqiForTenths(truncateTenths(concentration))
                                    : Pm25AqiEstimate{false, 0};
}

void Pm25Window::reset() {
    sum_ = 0;
    head_ = 0;
    count_ = 0;
    fullWindow_ = false;
}

void Pm25Window::discardExpired(uint32_t now) {
    while (count_ && elapsed(now, times_[head_], kWindowMs)) {
        sum_ -= tenths_[head_];
        head_ = (head_ + 1) % kCapacity;
        --count_;
    }
}

void Pm25Window::add(float concentration, uint32_t now) {
    if (!validPm25(concentration)) {
        reset();
        return;
    }
    if (count_ && elapsed(now, lastAt_, Sen66Monitor::kStaleAfterMs)) {
        reset();
    }
    if (!count_) {
        firstAt_ = now;
    } else if (!elapsed(now, lastAt_, Sen66Monitor::kPollIntervalMs)) {
        return;
    }

    fullWindow_ = fullWindow_ || elapsed(now, firstAt_, kWindowMs);
    discardExpired(now);
    const uint16_t pos = (head_ + count_) % kCapacity;
    times_[pos] = lastAt_ = now;
    tenths_[pos] = truncateTenths(concentration);
    sum_ += tenths_[pos];
    ++count_;
}

Pm25AqiEstimate Pm25Window::estimate(uint32_t now) {
    if (!count_ || elapsed(now, lastAt_, Sen66Monitor::kStaleAfterMs)) {
        reset();
        return {false, 0};
    }
    fullWindow_ = fullWindow_ || elapsed(now, firstAt_, kWindowMs);
    if (!fullWindow_) {
        return {false, 0};
    }
    discardExpired(now);
    return aqiForTenths(static_cast<uint16_t>(sum_ / count_));
}

IndoorStatusPolicy::IndoorStatusPolicy(const SeverityThresholds &co2,
                                       const SeverityThresholds &voc,
                                       const SeverityThresholds &nox)
    : gasThresholds_{co2, voc, nox} {}

IndoorStatus IndoorStatusPolicy::update(const Sen66Monitor &sensor, uint32_t now) {
    constexpr SeverityThresholds pmThresholds = {{
        kPmBreakpoints[1].pmLow / 10.0f, kPmBreakpoints[2].pmLow / 10.0f,
        kPmBreakpoints[3].pmLow / 10.0f, kPmBreakpoints[4].pmLow / 10.0f,
    }};
    bool ready = true;
    uint8_t worst = 0;
    for (uint8_t i = 0; i < 4; ++i) {
        const Sen66Metric metric = kPollutants[i];
        const float value = sensor.measurement(metric).value;
        const bool valid = i == 0 ? validPm25(value)
                                   : std::isfinite(value) && value >= 1.0f &&
                                         (i == 1 || value <= 500.0f);
        if (!sensor.isAvailable(metric, now) || !valid) {
            ready = false;
            levels_[i] = 0;
            continue;
        }
        levels_[i] = severity(value, levels_[i], i == 0 ? pmThresholds : gasThresholds_[i - 1],
                              i == 0);
        if (levels_[i] > levels_[worst]) {
            worst = i;
        }
    }
    return ready ? IndoorStatus{static_cast<IndoorLevel>(levels_[worst]), kPollutants[worst]}
                 : IndoorStatus{IndoorLevel::NotReady, Sen66Metric::Count};
}

const char *indoorLevelName(IndoorLevel level) {
    switch (level) {
        case IndoorLevel::Good: return "good";
        case IndoorLevel::Moderate: return "moderate";
        case IndoorLevel::Elevated: return "elevated";
        case IndoorLevel::Poor: return "poor";
        case IndoorLevel::VeryPoor: return "very-poor";
        case IndoorLevel::NotReady: return "not-ready";
        case IndoorLevel::NoSensor: return "no-sensor";
        case IndoorLevel::Fault: return "fault";
    }
    return "unknown";
}

}  // namespace aqi
