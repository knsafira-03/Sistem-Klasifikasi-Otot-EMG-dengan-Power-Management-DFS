// [INTEGRASI] Format laporan dan aba-aba; tidak mengubah keputusan.
#include "Runtime.h"
#include "ContractLed.h"
#include "esp_pm.h"
#include <stdio.h>

void processSerialDiagnosticCommand() {
  while (Serial.available()) {
    const int command = Serial.read();

    if (command == 'P' || command == 'p') {
      Serial.println("\n=== PM DIAGNOSTIC DUMP ===");
      Serial.println("Pengujian berakhir. Reset sebelum uji fungsi/daya berikutnya.");

      const esp_err_t result = esp_pm_dump_locks(stdout);
      Serial.printf("esp_pm_dump_locks: %s\n", esp_err_to_name(result));
      Serial.println("=== END PM DIAGNOSTIC DUMP ===");
    }
  }
}

void printPacket(const Packet &p) {
  static int previousPhase = -1;

  if ((int)p.phase != previousPhase) {
    previousPhase = (int)p.phase;

    Serial.printf(
      "\n>>> FASE: %s\n",
      PHASE_NAMES[p.phase]
    );

    switch (p.phase) {
      case WARMUP:
        Serial.println(
          "Tetap RELAKS. Persiapan dan kalibrasi dimulai."
        );
        break;

      case DC_CAL:
      case BASELINE:
        Serial.println(
          "Tetap RELAKS; jangan mengubah pemasangan."
        );
        break;

      case BPF_SETTLE:
      case ANC_SETTLE:
        Serial.println(
          "Settling filter. Tetap RELAKS."
        );
        break;

      case MONITOR:
        Serial.println(
          "Monitoring aktif. Status berasal dari RMS."
        );
        break;

      case WAIT_CLEAN:
        Serial.println(
          "ADC menyentuh batas. Window dibatalkan."
        );
        Serial.println(
          "Klasifikasi berhenti sementara. "
          "Tunggu 1 s tanpa clipping (8 hop)."
        );
        break;

      case HARD_ERROR:
        Serial.println(
          "Kesalahan terkunci. Periksa penyebab lalu RESET."
        );
        break;
    }
  }

  Serial.printf(
    "\n[GABUNGAN] Hop=%lu Phase=%s t=%.3fs"
    " Fs=%.3f dt=%lu/%luus"
    " Missed=%lu Gap=%lu Drop=%lu Rail=%lu\n",
    (unsigned long)p.number,
    PHASE_NAMES[p.phase],
    p.phaseWindows * HOP_SECONDS,
    p.fs,
    (unsigned long)p.dtMin,
    (unsigned long)p.dtMax,
    (unsigned long)p.missed,
    (unsigned long)p.gaps,
    (unsigned long)p.dropped,
    (unsigned long)p.rails
  );

  Serial.printf(
    "ADC_HOP=%u/%.3f/%u Offset=%.4f RecoveryCount=%lu\n",
    (unsigned)p.rawMin,
    p.rawMean,
    (unsigned)p.rawMax,
    p.offset,
    (unsigned long)p.recoveryCount
  );

  Serial.printf(
    "LED=%s Sumber=%s\n",
    ledInisiasi(p) || ledDeteksi(p) ? "ON" : "OFF",
    ledInisiasi(p) ? "INISIASI" : ledDeteksi(p) ? "EMG" : "-"
  );
  Serial.printf(
    "AkhirHop_msSejakBoot=%llu\n",
    (unsigned long long)p.endMs
  );
  if (p.marked) {
    Serial.printf("SampelPenanda=%llu ",
                  (unsigned long long)p.markerSample);
    Serial.printf("MarkerManual_msSejakBoot=%llu\n",
                  (unsigned long long)p.markerMs);
  }

  if (p.hardFaults) {
    Serial.print("STATUS=ERROR_RESET Penyebab:");

    if (p.hardFaults & FAULT_TIMING) {
      Serial.print(" TIMING");
    }
    if (p.hardFaults & FAULT_NUMERIC) {
      Serial.print(" NUMERIC");
    }
    if (p.hardFaults & FAULT_BASELINE) {
      Serial.print(" BASELINE_DEGENERATE");
    }

    Serial.println();
    return;
  }

  if (p.phase == WAIT_CLEAN) {
    Serial.printf(
      "STATUS=GANGGUAN_SINYAL WindowBad=%u"
      " CleanWindows=%lu/%lu\n",
      (unsigned)p.windowBad,
      (unsigned long)p.phaseWindows,
      (unsigned long)CLEAN_WINDOWS
    );
    return;
  }

  if (p.hasBpf || p.hasAnc) {
    Serial.printf("SlidingSamples=%llu..%llu N=%lu RawMean150=%.3f\n",
                  (unsigned long long)p.windowStart,
                  (unsigned long long)p.windowEnd,
                  (unsigned long)WINDOW_SIZE, p.windowRawMean);
  }

  if (p.hasBpf) {
    Serial.printf("BPF_RMS=%.4f ", p.bpfRms);
  }

  if (p.hasAnc) {
    Serial.printf("ANC_RMS=%.4f ", p.ancRms);
  }

  if (p.hasBpf || p.hasAnc) Serial.println();

  if (p.phase == BASELINE || p.baselineReady) {
    Serial.printf(
      "BaselineN=%lu Mean=%.4f SD=%.4f"
      " Tlow=%.4f Thigh=%.4f Ready=%u\n",
      (unsigned long)p.baselineN,
      p.baselineMean,
      p.baselineSD,
      p.low,
      p.high,
      (unsigned)p.baselineReady
    );
  }

  if (p.classified) {
    Serial.printf(
      "Zone=%s Status=%s\n",
      STATE_NAMES[p.zone],
      STATE_NAMES[p.status]
    );
  } else {
    Serial.printf(
      "Status=%s\n",
      p.recovering ? "PEMULIHAN" : "WAIT"
    );
  }
}
