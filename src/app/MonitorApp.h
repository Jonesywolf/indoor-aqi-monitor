#pragma once

#include "BringUp.h"
#include "hal/LedController.h"

// Milestone 1 orchestration: LED diagnostic pattern plus periodic Serial status.
// Each subsystem runs on its own millis() timer; loop() never delays.
class MonitorApp {
public:
    MonitorApp();
    void begin();
    void loop();

private:
    void printConfig();
    void printStatus(uint32_t now);

    LedController leds_;
    aqi::BringUpPattern pattern_;
    aqi::IntervalTimer statusTimer_;
    aqi::LoopStats loopStats_;
};
