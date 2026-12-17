#include <Arduino.h>
#include "Runtime.h"

void setup() {
    beginEmg();
}

void loop() {
    pollSerialReport();
}

extern "C" void app_main() {
    initArduino();

    setup();

    while (true) {
        loop();
        vTaskDelay(1);
    }
}