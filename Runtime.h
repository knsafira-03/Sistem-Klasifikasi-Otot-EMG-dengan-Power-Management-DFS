#pragma once

// [INTEGRASI] Penghubung program utama, akuisisi, Serial dan OLED.
#include "DataTypes.h"

#include "freertos/queue.h"

extern QueueHandle_t reportQueue;
extern QueueHandle_t displayQueue;

void beginEmg();
void pollSerialReport();
void fatal(const char *message);
void initOLED();
void oledTask(void *parameter);
void printPacket(const Packet &p);
void processSerialDiagnosticCommand();
