#pragma once

#include "AirQuality.h"
#include "BringUp.h"
#include "StatusLight.h"
#include "hal/AmbientLightController.h"
#include "hal/LedController.h"
#include "hal/Sen66Controller.h"

class MonitorApp {
public:
    MonitorApp();
    void begin();
    void loop();

private:
    void updateStatusLight(uint32_t now);
    void printConfig();
    void handleSensorEvent(uint32_t now);
    void printMeasurements(uint32_t now);
    void printStatus(uint32_t now);

    LedController leds_;
    Sen66Controller sen66Transport_;
    aqi::Sen66Monitor sen66_;
    aqi::Pm25Window pm25_;
    aqi::IndoorStatusPolicy indoorPolicy_;
    aqi::IndoorStatus indoor_ = {aqi::IndoorLevel::NotReady, aqi::Sen66Metric::Count};
    AmbientLightController ambientLight_;
    aqi::AmbientBrightness ambientBrightness_;
    aqi::BringUpPattern pattern_;
    aqi::IntervalTimer statusTimer_;
    aqi::LoopStats loopStats_;
    aqi::Rgbw lastColor_ = {};
    uint32_t lightSince_ = 0;
};
