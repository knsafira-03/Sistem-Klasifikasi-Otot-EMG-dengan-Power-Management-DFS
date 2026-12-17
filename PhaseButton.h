#pragma once

#include "Config.h"

enum class ButtonEvent { None, Mark, Restart };

// Dipanggil tanpa delay; tombol yang ditahan saat boot harus dilepas dahulu.
class PhaseButton {
  bool armed = false, raw = false, down = false, eligible = false;
  uint32_t changed = 0, since = 0;

public:
  bool resetHint(uint32_t ms) const {
    return armed && down && ms - since >= 600;
  }

  ButtonEvent poll(bool pressed, uint32_t ms, bool ready) {
    if (pressed != raw) {
      raw = pressed;
      changed = ms;
      if (pressed && !down) eligible = ready;
    }
    if (!ready) eligible = false;
    if (!armed) {
      if (!raw && ms - changed >= BUTTON_DEBOUNCE_MS) armed = true;
      return ButtonEvent::None;
    }
    if (raw != down && ms - changed >= BUTTON_DEBOUNCE_MS) {
      down = raw;
      if (down) since = changed;
      else if (changed - since >= BUTTON_HOLD_MS) return ButtonEvent::Restart;
      else if (eligible) return ButtonEvent::Mark;
    }
    if (raw && down && ms - since >= BUTTON_HOLD_MS) {
      armed = down = eligible = false;
      return ButtonEvent::Restart;
    }
    return ButtonEvent::None;
  }
};
