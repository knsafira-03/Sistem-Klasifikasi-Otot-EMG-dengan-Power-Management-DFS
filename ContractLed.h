#pragma once

// [HARIS] Pisahkan penanda inisiasi dari hasil klasifikasi.
#include "DataTypes.h"

inline bool ledInisiasi(const Packet &p) {
  return p.phase <= BASELINE && !p.marked &&
         !p.windowBad && !p.hardFaults && !p.recovering;
}

inline bool ledDeteksi(const Packet &p) {
  return p.classified && p.baselineReady && p.hasAnc &&
         !p.windowBad && !p.hardFaults && !p.recovering &&
         p.phase == MONITOR &&
         p.status == CONTRACT;
}

class ContractLed {
  bool lit = false;
public:
  void begin() {
    pinMode(PIN_LED_CONTRACT, OUTPUT);
    digitalWrite(PIN_LED_CONTRACT, HIGH);
    lit = true;
  }

  void set(bool on) {
    if (on == lit) return;
    digitalWrite(PIN_LED_CONTRACT, on ? HIGH : LOW);
    lit = on;
  }

  void off() { set(false); }

  void update(const Packet &p) {
    set(ledInisiasi(p) || ledDeteksi(p));
  }
};
