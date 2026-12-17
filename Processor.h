#pragma once

// [INTEGRASI] sample(): tiap 1 ms; finish(): tiap hop; advancePhase(): protokol.
#include "DataTypes.h"
#include "SignalProcessing.h"
#include "SlidingWindow.h"
#include "Decision.h"

struct Processor {
  Phase phase = WARMUP;
  uint32_t phaseWindows = 0;
  uint32_t recoveryCount = 0;

  uint8_t hardFaults = 0;
  bool recovering = false;

  bool marked = false;
  uint64_t markerMs = 0;
  uint64_t markerSample = 0;
  uint64_t monitorStartSample = 0;

  bool readyForMark() const {
    return phase == MONITOR && baseline.ready && !recovering &&
           !hardFaults && !marked;
  }

  bool markEvent(uint64_t ms) {
    if (!readyForMark()) return false;
    marked = true;
    markerMs = ms;
    markerSample = totalSamples;
    return true;
  }

  double calSum = 0;
  double offset = 0;
  BandPassFilter bandpass;
  AdaptiveNoiseCanceller anc;

  SlidingBuffer sliding;
  uint64_t totalSamples = 0;
  BaselineStats baseline;
  Decision decision;



  void go(Phase next) {
    phase = next;
    phaseWindows = 0;
  }

  // [INTEGRASI] Batalkan riwayat window dan state DSP saat recovery.
  void resetDSP() {
    sliding.reset();
    bandpass.reset();
    anc.reset();
    decision.reset();
  }

  void restartPreparation() {
    baseline = BaselineStats{};
    calSum = 0;
    offset = 0;
    recovering = false;
    resetDSP();
    go(WARMUP);
  }

  void fail(uint8_t reason) {
    hardFaults |= reason;
    decision.reset();
    phase = HARD_ERROR;
  }

  void adcDisturbance() {
    if (phase == HARD_ERROR) return;

    if (phase != WAIT_CLEAN) {
      ++recoveryCount;
      resetDSP();
    }

    recovering = true;
    go(WAIT_CLEAN);
  }

  void sample(uint16_t raw, double s, double c,
              WindowData &w) {
    ++totalSamples;
    const uint32_t slot = sliding.pushRaw(raw);
    if (raw == 0 || raw == 4095) {
      ++w.rails;
      w.bad = true;
      adcDisturbance();
    }

    if (phase == HARD_ERROR ||
        phase == WAIT_CLEAN ||
        w.bad) {
      return;
    }

    if (phase == DC_CAL) {
      calSum += raw;
    }

    if (phase < BPF_SETTLE || phase > MONITOR) {
      return;
    }

    // [DASAR] DC tetap dan BPF kontinu: setiap sampel diproses satu kali.
    double d = (double)raw - offset;

    d = bandpass.process(d);

    if (!isfinite(d)) {
      w.bad = true;
      fail(FAULT_NUMERIC);
      return;
    }

    sliding.filtered[slot] = d;

    if (phase < ANC_SETTLE) return;

    // [HARIS] Detail estimasi dan update bobot berada di SignalProcessing.h.
    const double e = anc.process(d, s, c);
    if (!isfinite(e) || !anc.valid()) {
      w.bad = true;
      fail(FAULT_NUMERIC);
      return;
    }

    sliding.residual[slot] = e;
  }

  Packet finish(const WindowData &w,
                uint32_t number,
                uint32_t dropped) {
    Packet p{};

    p.number = number;
    p.missed = w.missed;
    p.gaps = w.gaps;
    p.rails = w.rails;
    p.dropped = dropped;
    p.recoveryCount = recoveryCount;

    p.dtMin = w.intervals ? w.dtMin : 0;
    p.dtMax = w.dtMax;
    p.fs = w.dtSum
      ? 1000000.0 * w.intervals / (double)w.dtSum
      : 0;

    p.rawMin = w.rawMin;
    p.rawMax = w.rawMax;
    p.rawMean = w.rawSum / w.n;

    if (phase == WAIT_CLEAN) {
      if (w.bad) {
        phaseWindows = 0;
      } else {
        ++phaseWindows;
      }
    } else if (phase != HARD_ERROR) {
      ++phaseWindows;
    }

    // [ANNA-ADAPTASI] Snapshot sliding window tiap STEP sampel baru.
    bool bpfReady = false, ancReady = false;
    const bool hasWindow = sliding.getWindow(
      p.bpfRms, p.ancRms, p.windowRawMean, bpfReady, ancReady
    );
    if (hasWindow) {
      p.windowEnd = totalSamples;
      p.windowStart = totalSamples - WINDOW_SIZE + 1;
    }
    p.hasBpf = !w.bad && bpfReady && phase >= BPF_SETTLE && phase <= MONITOR;
    p.hasAnc = !w.bad && ancReady && phase >= ANC_SETTLE && phase <= MONITOR;

    if ((p.hasBpf && !isfinite(p.bpfRms)) ||
        (p.hasAnc && !isfinite(p.ancRms))) {
      fail(FAULT_NUMERIC);
    }

    if (phase == DC_CAL && phaseWindows == FIVE_SECOND_HOPS) {
      offset = calSum / (double)(FIVE_SECOND_HOPS * STEP);
    }

    if (phase == BASELINE && p.hasAnc) {
      baseline.add(p.ancRms);

      if (baseline.n == BASELINE_WINDOWS &&
          !baseline.ready) {
        fail(FAULT_BASELINE);
      }
    }

    p.zone = WAIT;
    p.status = WAIT;

    p.classified =
      !w.bad &&
      !hardFaults &&
      phase == MONITOR &&
      p.windowStart > monitorStartSample &&
      baseline.ready &&
      p.hasAnc;

    if (p.classified) {
      p.zone =
        p.ancRms <= baseline.low ? RELAX :
        p.ancRms >= baseline.high ? CONTRACT :
        TRANSITION;

      p.status = decision.update(p.zone);
    }

    if (hardFaults) {
      p.hasBpf = false;
      p.hasAnc = false;
      p.classified = false;
      p.zone = WAIT;
      p.status = WAIT;
    }

    // Packet menggambarkan window yang baru selesai.
    p.phase = phase;
    p.phaseWindows = phaseWindows;
    p.hardFaults = hardFaults;
    p.windowBad = w.bad || hardFaults;
    p.recovering = recovering;
    p.marked = marked;
    p.markerMs = markerMs;
    p.markerSample = markerSample;

    p.offset = offset;
    p.baselineMean = baseline.mean;
    p.baselineSD = baseline.sd;
    p.low = baseline.low;
    p.high = baseline.high;
    p.baselineN = baseline.n;
    p.baselineReady = baseline.ready;

    advancePhase();  // Berlaku untuk sampel berikutnya, sesudah snapshot.
    return p;
  }

  // [INTEGRASI] Seluruh transisi protokol dan recovery ada di sini.
  void advancePhase() {
    // Perubahan fase berlaku untuk window berikutnya.
    switch (phase) {
      case WARMUP:
        if (phaseWindows >= FIVE_SECOND_HOPS) {
          calSum = 0;
          go(DC_CAL);
        }
        break;

      case DC_CAL:
        if (phaseWindows >= FIVE_SECOND_HOPS) {
          resetDSP();
          go(BPF_SETTLE);
        }
        break;

      case BPF_SETTLE:
        if (phaseWindows >= BPF_SETTLE_WINDOWS) {
          go(ANC_SETTLE);
        }
        break;

      case ANC_SETTLE:
        if (phaseWindows >= ANC_SETTLE_WINDOWS) {
          decision.reset();

          if (baseline.ready) {
            recovering = false;
            monitorStartSample = totalSamples;
            go(MONITOR);
          } else {
            baseline = BaselineStats{};
            go(BASELINE);
          }
        }
        break;

      case BASELINE:
        if (phaseWindows >= BASELINE_WINDOWS &&
            baseline.ready) {
          decision.reset();
          recovering = false;
          monitorStartSample = totalSamples;
          go(MONITOR);
        }
        break;

      case WAIT_CLEAN:
        if (phaseWindows >= CLEAN_WINDOWS) {
          if (baseline.ready) {
            // Pertahankan offset dan threshold sesi.
            resetDSP();
            recovering = true;
            go(BPF_SETTLE);
          } else {
            // Kalibrasi yang terputus dibuang.
            restartPreparation();
          }
        }
        break;

      case MONITOR:
      case HARD_ERROR:
        break;
    }

  }

};
