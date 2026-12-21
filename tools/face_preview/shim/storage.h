#pragma once
// Harness stand-in for the NVS-backed Storage
#include <Arduino.h>
#include "config.h"
class Storage {
public:
    uint8_t getHappiness() { return _h; }
    void setHappiness(uint8_t v) { _h = v; }
    uint8_t getEyeStyle() { return 0; }
private:
    uint8_t _h = 75;
};
