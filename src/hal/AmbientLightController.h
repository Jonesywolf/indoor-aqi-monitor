#pragma once

#include "StatusLight.h"

class AmbientLightController {
public:
    // Phase 3.5 will replace this stub with a timed VEML7700 reader.
    aqi::LuxReading read(uint32_t) const { return {0.0f, 0, false}; }
};
