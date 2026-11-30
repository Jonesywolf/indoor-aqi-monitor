#pragma once

#include <stdint.h>

#include "Sen66.h"

class Sen66Controller : public aqi::Sen66Transport {
public:
    void begin();
    static bool isAddressNack(int16_t error);

    int16_t reset() override;
    int16_t startMeasurement() override;
    int16_t dataReady(bool &ready) override;
    int16_t read(aqi::Sen66RawReadings &readings) override;

private:
    int16_t sendCommand(uint16_t command);
};
