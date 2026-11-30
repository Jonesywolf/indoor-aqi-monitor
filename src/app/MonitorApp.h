#pragma once

#include "BringUp.h"
#include "hal/LedController.h"
#include "hal/Sen66Controller.h"
#include "Sen66.h"

// LED diagnostic pattern and SEN66 telemetry run independently on millis() timers.
// The application loop itself never waits for a sensor state transition.
class MonitorApp {
public:
    MonitorApp();
    void begin();
    void loop();

private:
    void printConfig();
    void printSensorEvent(uint32_t now);
    void printMeasurements(uint32_t now);
    void printStatus(uint32_t now);

    LedController leds_;
    Sen66Controller sen66Transport_;
    aqi::Sen66Monitor sen66_;
    aqi::BringUpPattern pattern_;
    aqi::IntervalTimer statusTimer_;
    aqi::LoopStats loopStats_;
};
