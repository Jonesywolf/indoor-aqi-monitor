#pragma once

#include <stdint.h>

namespace aqi {

enum class Sen66Metric : uint8_t {
    Pm1,
    Pm2p5,
    Pm4,
    Pm10,
    Co2,
    Temperature,
    Humidity,
    VocIndex,
    NoxIndex,
    Count,
};

static const uint8_t kSen66MetricCount = static_cast<uint8_t>(Sen66Metric::Count);

struct Sen66RawReadings {
    uint16_t pm1;
    uint16_t pm2p5;
    uint16_t pm4;
    uint16_t pm10;
    int16_t humidity;
    int16_t temperature;
    int16_t vocIndex;
    int16_t noxIndex;
    uint16_t co2;
};

struct Sen66Measurement {
    float value;
    uint32_t updatedAt;
    bool valid;
};

enum class Sen66State : uint8_t {
    Settling,
    WarmingUp,
    Measuring,
    Backoff,
};

enum class Sen66Event : uint8_t {
    None,
    ResetSent,
    MeasurementStarted,
    DataReceived,
    Error,
};

class Sen66Transport {
public:
    virtual ~Sen66Transport() {}
    virtual int16_t reset() = 0;
    virtual int16_t startMeasurement() = 0;
    virtual int16_t dataReady(bool &ready) = 0;
    virtual int16_t read(Sen66RawReadings &readings) = 0;
};

class Sen66Monitor {
public:
    explicit Sen66Monitor(Sen66Transport &transport);

    void begin(uint32_t now);
    void update(uint32_t now);

    Sen66State state() const { return state_; }
    int16_t lastError() const { return lastError_; }
    bool takeEvent(Sen66Event &event);
    const Sen66Measurement &measurement(Sen66Metric metric) const;
    bool isAvailable(Sen66Metric metric, uint32_t now) const;
    bool hasAvailableMeasurement(uint32_t now) const;
    bool hasSample() const { return hasSample_; }
    uint32_t lastSampleAt() const { return lastSampleAt_; }

    static const uint32_t kResetSettleMs = 1200;
    static const uint32_t kFirstReadDelayMs = 1100;
    static const uint32_t kPollIntervalMs = 250;
    static const uint32_t kRetryBackoffMs = 5000;
    static const uint32_t kStaleAfterMs = 3000;

private:
    void reset(uint32_t now);
    void fail(uint32_t now, int16_t error);
    void accept(const Sen66RawReadings &readings, uint32_t now);
    Sen66Measurement &mutableMeasurement(Sen66Metric metric);

    Sen66Transport &transport_;
    Sen66Measurement measurements_[kSen66MetricCount];
    Sen66State state_;
    Sen66Event event_;
    int16_t lastError_;
    uint32_t stateSince_;
    uint32_t lastPoll_;
    uint32_t nextPollDelay_;
    uint32_t lastSampleAt_;
    bool hasSample_;
};

const char *sen66StateName(Sen66State state);
const char *sen66MetricName(Sen66Metric metric);
const char *sen66MetricUnit(Sen66Metric metric);

}  // namespace aqi
