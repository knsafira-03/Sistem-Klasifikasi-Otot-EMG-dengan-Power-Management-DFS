#pragma once

// [DASAR/HARIS] Implementasi BPF dan ANC; dipanggil sekali per sampel.
#include "Config.h"

#include <math.h>

struct Biquad {
  double b0, b1, b2, a1, a2;
  double z1, z2;

  double process(double x) {
    const double y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }

  void reset() {
    z1 = 0;
    z2 = 0;
  }
};

// [DASAR] Empat biquad kontinu; koefisien persis versi acuan.
struct BandPassFilter {
Biquad bpf[4] = {
    {
      0.5597939754, 1.1195879507, 0.5597939754,
      1.4727072982, 0.5512194162, 0, 0
    },
    {
      1, -2, 1,
      -1.7752257071, 0.7898310129, 0, 0
    },
    {
      1, 2, 1,
      1.7030669044, 0.7912205716, 0, 0
    },
    {
      1, -2, 1,
      -1.8945661106, 0.9097098305, 0, 0
    }
  };

  double process(double value) {
    for (int i = 0; i < 4; ++i) value = bpf[i].process(value);
    return value;
  }
  void reset() {
    for (int i = 0; i < 4; ++i) bpf[i].reset();
  }
};

// [HARIS] ANC epsilon-NLMS dengan dua referensi: sinus dan cosinus 50 Hz.
// Residual dihitung sebelum bobot diperbarui. Bukan algoritma ciptaan Haris.
struct AdaptiveNoiseCanceller {
  double ws = 0;
  double wc = 0;

  double process(double d, double s, double c) {
    const double estimate = ws * s + wc * c;
    const double e = d - estimate;
    const double step = MU * e / (EPSILON + s * s + c * c);
    ws += step * s;
    wc += step * c;
    return e;
  }
  bool valid() const { return isfinite(ws) && isfinite(wc); }
  void reset() { ws = 0; wc = 0; }
};
