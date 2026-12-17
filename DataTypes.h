#pragma once

// [INTEGRASI] Phase = protokol; Zone = RMS; Status = hasil persistensi.
#include "Config.h"

#include <limits.h>

enum Phase : uint8_t {
  WARMUP,
  DC_CAL,
  BPF_SETTLE,
  ANC_SETTLE,
  BASELINE,
  MONITOR,
  WAIT_CLEAN,
  HARD_ERROR
};

static const char *const PHASE_NAMES[] = {
  "STABILISASI",
  "KALIBRASI_DC",
  "SETTLE_BPF",
  "SETTLE_ANC",
  "BASELINE_RMS",
  "MONITOR",
  "TUNGGU_BERSIH",
  "ERROR_RESET"
};

enum State : uint8_t {
  WAIT,
  RELAX,
  TRANSITION,
  CONTRACT
};

static const char *const STATE_NAMES[] = {
  "WAIT", "RELAX", "TRANSITION", "CONTRACT"
};

enum HardFault : uint8_t {
  FAULT_TIMING = 1,
  FAULT_NUMERIC = 2,
  FAULT_BASELINE = 4
};
struct WindowData {
  uint32_t n = 0;
  uint32_t intervals = 0;
  uint32_t dtMin = UINT32_MAX;
  uint32_t dtMax = 0;
  uint64_t dtSum = 0;

  uint32_t missed = 0;
  uint32_t gaps = 0;
  uint32_t rails = 0;

  uint16_t rawMin = 4095;
  uint16_t rawMax = 0;

  double rawSum = 0;

  bool bad = false;
};

// Salinan data untuk Serial dan OLED.
struct Packet {
  uint32_t number;
  // Frekuensi CPU aktual saat snapshot hop dibuat.
  uint32_t cpuFreqMhz;
  // Waktu eksekusi processor.sample() seluruh sampel + processor.finish().
  // Akuisisi ADC dan waktu tunggu antar-sampel tidak dihitung.
  uint32_t computationUs;
  // Ringkasan satu jam, hanya untuk hop dengan klasifikasi valid.
  uint32_t computationMinUs;
  uint32_t computationMaxUs;
  double computationAvgUs;
  uint32_t computationCount;
  bool computationStatsDone;
  Phase phase;
  uint32_t phaseWindows;

  uint32_t missed;
  uint32_t gaps;
  uint32_t rails;
  uint32_t dropped;
  uint32_t recoveryCount;

  uint32_t dtMin;
  uint32_t dtMax;
  double fs;

  uint16_t rawMin;
  uint16_t rawMax;
  double rawMean;

  double offset;
  double bpfRms;
  double ancRms;

  // [ANNA-ADAPTASI] Rentang sampel absolut sliding window, nomor mulai 1.
  uint64_t windowStart, windowEnd;
  double windowRawMean;

  double baselineMean;
  double baselineSD;
  double low;
  double high;
  uint32_t baselineN;

  uint8_t hardFaults;

  bool marked;
  bool resetHint;
  uint64_t endMs;
  uint64_t markerSample;
  uint64_t markerMs;
  bool windowBad;
  bool hasBpf;
  bool hasAnc;
  bool classified;
  bool baselineReady;
  bool recovering;

  State zone;
  State status;
};
