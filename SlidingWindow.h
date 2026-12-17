#pragma once

// [ANNA-ADAPTASI] Buffer 512; RMS 150 sampel; pembaruan tiap 125 sampel.
#include "Config.h"

#include <math.h>

struct SlidingBuffer {
  uint16_t raw[BUFFER_SIZE]{};
  double filtered[BUFFER_SIZE]{};
  double residual[BUFFER_SIZE]{};
  uint32_t writeIndex = 0;
  uint32_t count = 0;

  void reset() {
    writeIndex = 0;
    count = 0;  // Data lama tidak boleh ikut RMS setelah recovery.
  }

  uint32_t pushRaw(uint16_t value) {
    const uint32_t slot = writeIndex;
    raw[slot] = value;
    filtered[slot] = NAN;
    residual[slot] = NAN;
    writeIndex = (writeIndex + 1) % BUFFER_SIZE;
    if (count < BUFFER_SIZE) ++count;
    return slot;
  }

  // Adaptasi getWindow(): baca 150 sampel terakhir dengan indeks modulo.
  // RMS dihitung dari hasil DSP yang disimpan, tanpa mengulang adaptasi ANC.
  bool getWindow(double &bpfRms, double &ancRms, double &rawMean,
                 bool &bpfReady, bool &ancReady) const {
    bpfReady = ancReady = false;
    if (count < WINDOW_SIZE) return false;
    bpfReady = ancReady = true;
    double bpfSumSq = 0, ancSumSq = 0, rawSum = 0;
    const uint32_t start = (writeIndex + BUFFER_SIZE - WINDOW_SIZE) % BUFFER_SIZE;
    for (uint32_t i = 0; i < WINDOW_SIZE; ++i) {
      const uint32_t j = (start + i) % BUFFER_SIZE;
      rawSum += raw[j];
      if (isfinite(filtered[j])) bpfSumSq += filtered[j] * filtered[j];
      else bpfReady = false;
      if (isfinite(residual[j])) ancSumSq += residual[j] * residual[j];
      else ancReady = false;
    }
    rawMean = rawSum / WINDOW_SIZE;
    if (bpfReady) bpfRms = sqrt(bpfSumSq / WINDOW_SIZE);
    if (ancReady) ancRms = sqrt(ancSumSq / WINDOW_SIZE);
    return true;
  }
};
