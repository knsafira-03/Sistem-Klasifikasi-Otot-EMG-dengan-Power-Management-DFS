// [INTEGRASI] Semua akses OLED saat monitoring dimiliki task OLED.
#include "Runtime.h"
#include "ContractLed.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "freertos/task.h"

static Adafruit_SSD1306 oled(128, 64, &Wire, -1, 400000UL, 400000UL);

void renderOLED(const Packet &p) {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextWrap(false);
  oled.setTextSize(1);
  oled.setCursor(0, 0);

  if (p.hardFaults) {
    oled.print("EMG - ERROR");

    oled.setTextSize(2);
    oled.setCursor(0, 16);
    oled.print("RESET");

    oled.setTextSize(1);
    oled.setCursor(0, 39);

    if (p.hardFaults & FAULT_TIMING) {
      oled.print("Timing terganggu");
    } else if (p.hardFaults & FAULT_NUMERIC) {
      oled.print("Error numerik");
    } else {
      oled.print("Baseline invalid");
    }

    oled.setCursor(0, 54);
    oled.print("Cek Serial Monitor");

  } else if (p.phase == WAIT_CLEAN) {
    oled.print("EMG - GANGGUAN");

    oled.setTextSize(2);
    oled.setCursor(0, 16);
    oled.print("TUNGGU");

    oled.setTextSize(1);
    oled.setCursor(0, 39);
    oled.print("Tanpa clipping: ");
    oled.print((unsigned long)p.phaseWindows);
    oled.print("/");
    oled.print((unsigned long)CLEAN_WINDOWS);

    oled.setCursor(0, 54);
    oled.print("Periksa kontak/daya");

  } else if (p.phase == MONITOR && !p.classified) {
    oled.print("MONITOR");
    oled.setCursor(0, 18); oled.print("Menunggu RMS valid");
  } else if (p.classified) {
    oled.print(p.marked ? "MONITOR: ADA TANDA" : "MONITOR: BELUM TANDA");

    oled.setTextSize(2);
    oled.setCursor(0, 15);
    oled.print(STATE_NAMES[p.status]);

    oled.setTextSize(1);
    oled.setCursor(0, 35);
    oled.print("RMS: ");
    oled.print(p.ancRms, 2);

    oled.setCursor(0, 45);
    oled.print("Tlow: ");
    oled.print(p.low, 2);

    oled.setCursor(0, 55);
    oled.print("Thigh: ");
    oled.print(p.high, 2);

  } else {
    oled.print(
      p.recovering ? "EMG - PEMULIHAN" : "EMG - PERSIAPAN"
    );

    oled.setCursor(0, 17);
    oled.print(PHASE_NAMES[p.phase]);

    oled.setCursor(0, 29);
    oled.print("Waktu: ");
    oled.print(p.phaseWindows * HOP_SECONDS, 1);
    oled.print(" s");

    oled.setCursor(0, 41);

    if (p.phase == BASELINE) {
      oled.print("Baseline: ");
      oled.print((unsigned long)p.baselineN);
      oled.print("/");
      oled.print((unsigned long)BASELINE_WINDOWS);
    } else if (p.hasAnc) {
      oled.print("RMS: ");
      oled.print(p.ancRms, 2);
    }

    oled.setCursor(0, 55);
    oled.print(ledInisiasi(p) ? "LED ON: INISIASI" : "LED OFF: tetap diam");
  }

  if (p.resetHint) {
    oled.fillRect(0, 53, 128, 11, SSD1306_BLACK);
    oled.setTextSize(1);
    oled.setCursor(0, 55); oled.print("TAHAN UNTUK RESET");
  }
  oled.display();
}

void oledTask(void *parameter) {
  (void)parameter;
  Packet p;

  for (;;) {
    if (xQueueReceive(
          displayQueue,
          &p,
          pdMS_TO_TICKS(1000)
        ) == pdTRUE) {
      renderOLED(p);
    } else {
      oled.clearDisplay();
      oled.setTextColor(SSD1306_WHITE);
      oled.setTextSize(1);
      oled.setCursor(0, 0);
      oled.print("EMG - DATA TIMEOUT");
      oled.setCursor(0, 20);
      oled.print("Cek Serial Monitor");
      oled.display();
    }
  }
}

void initOLED() {
  if (!Wire.begin(OLED_SDA, OLED_SCL, 400000)) {
    fatal("ERROR: I2C gagal.");
  }

  Wire.setTimeOut(20);

  Wire.beginTransmission(OLED_ADDRESS);

  if (Wire.endTransmission() != 0) {
    fatal("ERROR: OLED tidak merespons pada 0x3C.");
  }

  if (!oled.begin(
        SSD1306_SWITCHCAPVCC,
        OLED_ADDRESS,
        false,
        false
      )) {
    fatal("ERROR: alokasi OLED gagal.");
  }

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print("EMG ANNA + HARIS");
  oled.setCursor(0, 20);
  oled.print("LED ON: INISIASI");
  oled.display();
}
