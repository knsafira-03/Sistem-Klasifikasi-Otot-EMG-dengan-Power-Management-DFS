#pragma once

// [INTEGRASI] Semua pin, parameter dan durasi pengujian.

#include <Arduino.h>
#include "esp_arduino_version.h"
#include "freertos/FreeRTOS.h"

#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "Pilih board ESP32-S3."
#endif

#if ESP_ARDUINO_VERSION_MAJOR != 3
#error "Kode membutuhkan Arduino-ESP32 3.x."
#endif

// ================= [INTEGRASI] KONFIGURASI =================

constexpr uint8_t PIN_EMG = 4;
// [HARIS] LED eksternal aktif HIGH: GPIO5 -> 330 ohm -> LED -> GND.
constexpr uint8_t PIN_LED_CONTRACT = 5;

// Tombol 2 pin: GPIO6 -> tombol -> GND, pull-up internal.
constexpr uint8_t PIN_PHASE_BUTTON = 6;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;
constexpr uint32_t BUTTON_HOLD_MS = 3000;

constexpr int OLED_SDA = 8;
constexpr int OLED_SCL = 9;
constexpr uint8_t OLED_ADDRESS = 0x3C;

// Statistik waktu komputasi berjalan selama 1 jam sejak sampel pertama.
constexpr uint64_t COMPUTATION_STATS_DURATION_US = 3600ULL * 1000000ULL;

constexpr uint32_t PERIOD_US = 1000;
// [ANNA-ADAPTASI] Buffer dan sliding window dari kode Anna.
constexpr uint32_t BUFFER_SIZE = 512;
constexpr uint32_t WINDOW_SIZE = 150;
constexpr uint32_t OVERLAP = 25;
constexpr uint32_t STEP = WINDOW_SIZE - OVERLAP;
constexpr double HOP_SECONDS = STEP * PERIOD_US / 1000000.0;
constexpr uint32_t FIVE_SECOND_HOPS = 5000000UL / (STEP * PERIOD_US);
constexpr uint32_t BASELINE_WINDOWS = FIVE_SECOND_HOPS;
static_assert(WINDOW_SIZE <= BUFFER_SIZE && OVERLAP < WINDOW_SIZE,
              "Konfigurasi sliding window invalid.");
static_assert(1000000UL % (STEP * PERIOD_US) == 0,
              "Durasi fase harus kelipatan step.");

constexpr uint8_t PERSISTENCE = 3;

// Parameter awal pengujian, belum dinyatakan optimal.
// [HARIS] Laju adaptasi dan regularisasi epsilon-NLMS.
constexpr double MU = 0.020;
constexpr double EPSILON = 0.001;
constexpr double K_LOW = 2.0;
constexpr double K_HIGH = 4.0;

// Parameter awal pemulihan, bukan ketentuan dari paper.
constexpr uint32_t CLEAN_WINDOWS = 1000000UL / (STEP * PERIOD_US);
constexpr uint32_t BPF_SETTLE_WINDOWS = CLEAN_WINDOWS;
constexpr uint32_t ANC_SETTLE_WINDOWS = 2 * CLEAN_WINDOWS;

// [HARIS] 20 sampel per siklus referensi 50 Hz pada Fs 1000 Hz.
constexpr int REF_N = 20;


#if CONFIG_FREERTOS_UNICORE
constexpr BaseType_t ADC_CORE = 0;
#else
constexpr BaseType_t ADC_CORE = 1;
#endif

constexpr BaseType_t OLED_CORE = 0;
