#pragma once

// [DASAR/INTEGRASI] Baseline tetap, threshold dan persistensi.
#include "DataTypes.h"

#include <math.h>

struct BaselineStats {
  uint32_t n = 0;
  double mean = 0;
  double m2 = 0;
  double sd = 0;
  double low = 0;
  double high = 0;
  bool ready = false;

  void add(double value) {
    ++n;
    const double delta = value - mean;
    mean += delta / n;
    m2 += delta * (value - mean);

    if (n == BASELINE_WINDOWS) {
      sd = sqrt(fmax(0.0, m2 / (n - 1)));
      low = mean + K_LOW * sd;
      high = mean + K_HIGH * sd;

      ready =
        isfinite(mean) &&
        isfinite(sd) &&
        isfinite(low) &&
        isfinite(high) &&
        sd > 1e-6 &&
        high > low;
    }
  }
};

// [INTEGRASI] Tiga zona yang sama berurutan baru mengganti status stabil.
struct Decision {
  State candidate = WAIT;
  State stable = WAIT;
  uint8_t count = 0;

  State update(State zone) {
    if (candidate != zone) {
      candidate = zone;
      count = 1;
    } else if (count < PERSISTENCE) {
      ++count;
    }

    if (count >= PERSISTENCE) {
      stable = candidate;
    }

    return stable;
  }

  void reset() {
    candidate = WAIT;
    stable = WAIT;
    count = 0;
  }
};
