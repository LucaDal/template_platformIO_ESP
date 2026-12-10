#include "DeviceRuntime.h"
#include <Arduino.h>

DeviceRuntime device;

void setup() {
#ifdef DEBUG
    Serial.begin(115200);
#endif
    device.begin();
}

void loop() {
    device.loop();
}
