#include <Arduino.h>

#include "app/MonitorApp.h"

static MonitorApp app;

void setup() {
    app.begin();
}

void loop() {
    app.loop();
}
