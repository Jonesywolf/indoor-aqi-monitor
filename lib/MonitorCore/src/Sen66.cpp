#include "Sen66.h"

#include "BringUp.h"

namespace aqi {
namespace {

const uint16_t kUnknownUnsigned = 0xFFFF;
const int16_t kUnknownSigned = 0x7FFF;

void setMeasurement(Sen66Measurement &target, uint16_t raw, uint16_t unknown,
                    float divisor, uint32_t now) {
    target.valid = raw != unknown;
    if (target.valid) {
        target.value = static_cast<float>(raw) / divisor;
        target.updatedAt = now;
    }
}

void setMeasurement(Sen66Measurement &target, int16_t raw, int16_t unknown,
                    float divisor, uint32_t now) {
    target.valid = raw != unknown;
    if (target.valid) {
        target.value = static_cast<float>(raw) / divisor;
        target.updatedAt = now;
    }
}

}  // namespace

Sen66Monitor::Sen66Monitor(Sen66Transport &transport)
    : transport_(transport),
      state_(Sen66State::Backoff),
      event_(Sen66Event::None),
      lastError_(0),
      stateSince_(0),
      lastPoll_(0),
      nextPollDelay_(kFirstReadDelayMs),
      lastSampleAt_(0),
      hasSample_(false) {
    for (uint8_t i = 0; i < kSen66MetricCount; ++i) {
        measurements_[i].value = 0.0f;
        measurements_[i].updatedAt = 0;
        measurements_[i].valid = false;
    }
}

void Sen66Monitor::begin(uint32_t now) {
    reset(now);
}

void Sen66Monitor::update(uint32_t now) {
    if (state_ == Sen66State::Backoff) {
        if (elapsed(now, stateSince_, kRetryBackoffMs)) {
            reset(now);
        }
        return;
    }

    if (state_ == Sen66State::Settling) {
        if (!elapsed(now, stateSince_, kResetSettleMs)) {
            return;
        }
        const int16_t error = transport_.startMeasurement();
        if (error != 0) {
            fail(now, error);
            return;
        }
        state_ = Sen66State::WarmingUp;
        stateSince_ = now;
        lastPoll_ = now;
        nextPollDelay_ = kFirstReadDelayMs;
        event_ = Sen66Event::MeasurementStarted;
        return;
    }

    if (!elapsed(now, lastPoll_, nextPollDelay_)) {
        return;
    }
    lastPoll_ = now;
    nextPollDelay_ = kPollIntervalMs;

    bool ready = false;
    const int16_t readyError = transport_.dataReady(ready);
    if (readyError != 0) {
        fail(now, readyError);
        return;
    }
    if (!ready) {
        return;
    }

    Sen66RawReadings readings = {};
    const int16_t readError = transport_.read(readings);
    if (readError != 0) {
        fail(now, readError);
        return;
    }
    accept(readings, now);
}

bool Sen66Monitor::takeEvent(Sen66Event &event) {
    if (event_ == Sen66Event::None) {
        return false;
    }
    event = event_;
    event_ = Sen66Event::None;
    return true;
}

const Sen66Measurement &Sen66Monitor::measurement(Sen66Metric metric) const {
    return measurements_[static_cast<uint8_t>(metric)];
}

Sen66Measurement &Sen66Monitor::mutableMeasurement(Sen66Metric metric) {
    return measurements_[static_cast<uint8_t>(metric)];
}

bool Sen66Monitor::isAvailable(Sen66Metric metric, uint32_t now) const {
    const Sen66Measurement &value = measurement(metric);
    return value.valid && !elapsed(now, value.updatedAt, kStaleAfterMs);
}

bool Sen66Monitor::hasAvailableMeasurement(uint32_t now) const {
    for (uint8_t i = 0; i < kSen66MetricCount; ++i) {
        if (isAvailable(static_cast<Sen66Metric>(i), now)) {
            return true;
        }
    }
    return false;
}

void Sen66Monitor::reset(uint32_t now) {
    const int16_t error = transport_.reset();
    if (error != 0) {
        fail(now, error);
        return;
    }
    state_ = Sen66State::Settling;
    stateSince_ = now;
    event_ = Sen66Event::ResetSent;
}

void Sen66Monitor::fail(uint32_t now, int16_t error) {
    lastError_ = error;
    state_ = Sen66State::Backoff;
    stateSince_ = now;
    for (uint8_t i = 0; i < kSen66MetricCount; ++i) {
        measurements_[i].valid = false;
    }
    event_ = Sen66Event::Error;
}

void Sen66Monitor::accept(const Sen66RawReadings &raw, uint32_t now) {
    setMeasurement(mutableMeasurement(Sen66Metric::Pm1), raw.pm1, kUnknownUnsigned, 10.0f, now);
    setMeasurement(mutableMeasurement(Sen66Metric::Pm2p5), raw.pm2p5, kUnknownUnsigned, 10.0f,
                   now);
    setMeasurement(mutableMeasurement(Sen66Metric::Pm4), raw.pm4, kUnknownUnsigned, 10.0f, now);
    setMeasurement(mutableMeasurement(Sen66Metric::Pm10), raw.pm10, kUnknownUnsigned, 10.0f,
                   now);
    setMeasurement(mutableMeasurement(Sen66Metric::Co2), raw.co2, kUnknownUnsigned, 1.0f, now);
    setMeasurement(mutableMeasurement(Sen66Metric::Temperature), raw.temperature,
                   kUnknownSigned, 200.0f, now);
    setMeasurement(mutableMeasurement(Sen66Metric::Humidity), raw.humidity, kUnknownSigned, 100.0f,
                   now);
    setMeasurement(mutableMeasurement(Sen66Metric::VocIndex), raw.vocIndex, kUnknownSigned, 10.0f,
                   now);
    setMeasurement(mutableMeasurement(Sen66Metric::NoxIndex), raw.noxIndex, kUnknownSigned, 10.0f,
                   now);

    hasSample_ = true;
    lastSampleAt_ = now;

    bool anyValid = false;
    for (uint8_t i = 0; i < kSen66MetricCount; ++i) {
        anyValid = anyValid || measurements_[i].valid;
    }
    state_ = anyValid ? Sen66State::Measuring : Sen66State::WarmingUp;
    event_ = Sen66Event::DataReceived;
}

const char *sen66StateName(Sen66State state) {
    switch (state) {
        case Sen66State::Settling:
            return "settling";
        case Sen66State::WarmingUp:
            return "warming";
        case Sen66State::Measuring:
            return "measuring";
        case Sen66State::Backoff:
            return "backoff";
    }
    return "unknown";
}

const char *sen66MetricName(Sen66Metric metric) {
    switch (metric) {
        case Sen66Metric::Pm1:
            return "pm1";
        case Sen66Metric::Pm2p5:
            return "pm2.5";
        case Sen66Metric::Pm4:
            return "pm4";
        case Sen66Metric::Pm10:
            return "pm10";
        case Sen66Metric::Co2:
            return "co2";
        case Sen66Metric::Temperature:
            return "temperature";
        case Sen66Metric::Humidity:
            return "humidity";
        case Sen66Metric::VocIndex:
            return "voc_index";
        case Sen66Metric::NoxIndex:
            return "nox_index";
        case Sen66Metric::Count:
            break;
    }
    return "unknown";
}

const char *sen66MetricUnit(Sen66Metric metric) {
    switch (metric) {
        case Sen66Metric::Pm1:
        case Sen66Metric::Pm2p5:
        case Sen66Metric::Pm4:
        case Sen66Metric::Pm10:
            return "ug/m3";
        case Sen66Metric::Co2:
            return "ppm";
        case Sen66Metric::Temperature:
            return "C";
        case Sen66Metric::Humidity:
            return "%";
        case Sen66Metric::VocIndex:
        case Sen66Metric::NoxIndex:
            return "";
        case Sen66Metric::Count:
            break;
    }
    return "";
}

}  // namespace aqi
