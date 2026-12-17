// [INTEGRASI] Akuisisi 1000 Hz dan antrean snapshot nonblocking.
#include "Runtime.h"
#include "Processor.h"
#include "ContractLed.h"
#include "PhaseButton.h"
#include "DFS.h"
#include "esp32-hal-cpu.h"

static ContractLed contractLed;
#include "esp_timer.h"
#include "freertos/task.h"

static hw_timer_t *sampleTimer = nullptr;
static TaskHandle_t adcTaskHandle = nullptr;
QueueHandle_t reportQueue = nullptr;
QueueHandle_t displayQueue = nullptr;

// [HARIS] Tabel referensi satu siklus; dipakai oleh task ADC saja.
static double refSin[REF_N];
static double refCos[REF_N];

void fatal(const char *message) {
  contractLed.off();
  Serial.println(message);
  PhaseButton button;
  for (;;) {
    if (button.poll(digitalRead(PIN_PHASE_BUTTON) == LOW, millis(), false) ==
        ButtonEvent::Restart) {
      ESP.restart();
    }
    delay(10);
  }
}

void ARDUINO_ISR_ATTR sampleISR() {
  BaseType_t woken = pdFALSE;
  vTaskNotifyGiveFromISR(adcTaskHandle, &woken);

  if (woken == pdTRUE) {
    portYIELD_FROM_ISR();
  }
}

void acquire(void *parameter) {
  (void)parameter;

  // Buffer berada di memori statis agar tidak memenuhi stack task.
  static Processor processor;
  PhaseButton button;
  WindowData w;

  uint32_t number = 0;
  uint32_t dropped = 0;
  int referenceIndex = 0;
  int64_t previousUs = 0;

  // Statistik ringkas di RAM; tidak menyimpan data setiap hop.
  uint64_t hopComputeUs = 0;
  int64_t statsStartUs = 0;
  uint64_t computationSumUs = 0;
  uint32_t computationCount = 0;
  uint32_t computationMinUs = UINT32_MAX;
  uint32_t computationMaxUs = 0;
  bool computationStatsDone = false;

  for (;;) {
    const uint32_t pending =
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (!pending) continue;

    const int64_t nowUs = esp_timer_get_time();
    if (w.n == 0) {
      hopComputeUs = 0;
      if (statsStartUs == 0) statsStartUs = nowUs;
    }
    const uint16_t raw = analogRead(PIN_EMG);

    referenceIndex =
      (referenceIndex + pending % REF_N) % REF_N;

    w.missed += pending - 1;

    bool timingFault = pending > 1;

    if (previousUs) {
      const uint32_t dt =
        (uint32_t)(nowUs - previousUs);

      ++w.intervals;
      w.dtSum += dt;

      if (dt < w.dtMin) w.dtMin = dt;
      if (dt > w.dtMax) w.dtMax = dt;

      if (dt >= 2 * PERIOD_US) {
        ++w.gaps;
        timingFault = true;
      }
    }

    previousUs = nowUs;

    ++w.n;
    w.rawSum += raw;

    if (raw < w.rawMin) w.rawMin = raw;
    if (raw > w.rawMax) w.rawMax = raw;

    if (timingFault) {
      w.bad = true;
      processor.fail(FAULT_TIMING);
    }

    const int64_t sampleComputeStartUs = esp_timer_get_time();
    processor.sample(
      raw,
      refSin[referenceIndex],
      refCos[referenceIndex],
      w
    );
    hopComputeUs += (uint32_t)(esp_timer_get_time() - sampleComputeStartUs);

    // Padamkan segera pada sampel invalid, tanpa menunggu akhir hop.
    if (w.bad || processor.hardFaults || processor.recovering) {
      contractLed.off();
    }

    const uint64_t nowMs = (uint64_t)nowUs / 1000;
    const ButtonEvent event = button.poll(
      digitalRead(PIN_PHASE_BUTTON) == LOW,
      (uint32_t)nowMs,
      processor.readyForMark() && !w.bad
    );
    if (event == ButtonEvent::Restart) {
      contractLed.off();
      ESP.restart();
    }
    if (event == ButtonEvent::Mark) processor.markEvent(nowMs);

    if (w.n == STEP) {
      const int64_t finishComputeStartUs = esp_timer_get_time();
      Packet p = processor.finish(
        w, ++number, dropped
      );
      hopComputeUs += (uint32_t)(esp_timer_get_time() - finishComputeStartUs);

      const int64_t hopEndUs = esp_timer_get_time();
      const uint32_t hopComputeUs32 =
        hopComputeUs > UINT32_MAX ? UINT32_MAX : (uint32_t)hopComputeUs;
      p.cpuFreqMhz = getCpuFrequencyMhz();
      p.computationUs = hopComputeUs32;

      if (!computationStatsDone && statsStartUs != 0 &&
          (uint64_t)(hopEndUs - statsStartUs) <= COMPUTATION_STATS_DURATION_US) {
        if (p.classified && !p.windowBad) {
          computationSumUs += hopComputeUs;
          ++computationCount;
          if (hopComputeUs32 < computationMinUs) computationMinUs = hopComputeUs32;
          if (hopComputeUs32 > computationMaxUs) computationMaxUs = hopComputeUs32;
        }
      } else if (!computationStatsDone && statsStartUs != 0) {
        computationStatsDone = true;
      }

      p.computationCount = computationCount;
      p.computationAvgUs = computationCount
        ? (double)computationSumUs / computationCount : 0.0;
      p.computationMinUs = computationCount ? computationMinUs : 0;
      p.computationMaxUs = computationCount ? computationMaxUs : 0;
      p.computationStatsDone = computationStatsDone;

      // [HARIS] Kontrol langsung dari task akuisisi, tidak bergantung Serial/OLED.
      p.endMs = nowMs;
      p.resetHint = button.resetHint((uint32_t)nowMs);
      contractLed.update(p);

      // Snapshot terbaru, tidak menunggu OLED.
      xQueueOverwrite(displayQueue, &p);

      if (xQueueSend(reportQueue, &p, 0) != pdTRUE) {
        ++dropped;
      }

      w = WindowData{};
    }
  }
}

// Inisialisasi perangkat, tabel referensi, task, lalu timer.
void beginEmg() {
  pinMode(PIN_PHASE_BUTTON, INPUT_PULLUP);
  contractLed.begin();
  Serial.begin(115200);
  delay(1500);

  // Inisialisasi Dynamic Frequency Scaling sebelum sampling dimulai.
  if (initDFS() != ESP_OK) {
    fatal("ERROR: DFS initialization failed.");
  }

  Serial.println(
    "\nEMG GABUNGAN ANNA + HARIS - VERSI 1.4 - PENANDA MANUAL GPIO6"
  );
  Serial.println(
    "RAW GPIO4 | Fs=1000 Hz | Buffer=512 | RMS=150 ms | Overlap=25 | Step=125"
  );
  Serial.printf(
    "Ref=50 Hz mu=%.3f epsilon=%.3f"
    " Klow=%.1f Khigh=%.1f\n",
    MU, EPSILON, K_LOW, K_HIGH
  );
  Serial.println("LED GPIO5: ON saat persiapan. Di MONITOR: ON untuk Status=CONTRACT valid.");
  Serial.println("Baseline=40 window / 5 s | Persistensi=3 keputusan");
  Serial.println(
    "OLED SDA=8 SCL=9 alamat=0x3C"
  );
  Serial.println(
    "Pemulihan: 1 s tanpa clipping + "
    "BPF 1 s + ANC 2 s."
  );
  Serial.println(
    "Tanpa clipping bukan jaminan sinyal bebas gangguan."
  );
  Serial.println(
    "Elektroda/pemasangan berubah: RESET dan kalibrasi ulang."
  );

  // [HARIS] Referensi sinus/cosinus 50 Hz untuk ANC.
  for (int i = 0; i < REF_N; ++i) {
    const double angle =
      6.2831853071795864769 * i / REF_N;

    refSin[i] = sin(angle);
    refCos[i] = cos(angle);
  }

  reportQueue = xQueueCreate(8, sizeof(Packet));
  displayQueue = xQueueCreate(1, sizeof(Packet));

  if (!reportQueue || !displayQueue) {
    fatal("ERROR: queue gagal dibuat.");
  }

  initOLED();

  analogReadResolution(12);
  analogSetPinAttenuation(PIN_EMG, ADC_11db);
  (void)analogRead(PIN_EMG);

  if (xTaskCreatePinnedToCore(
        oledTask,
        "EMG_OLED",
        4096,
        nullptr,
        1,
        nullptr,
        OLED_CORE
      ) != pdPASS) {
    fatal("ERROR: task OLED gagal dibuat.");
  }

  if (xTaskCreatePinnedToCore(
        acquire,
        "EMG_ADC",
        8192,
        nullptr,
        3,
        &adcTaskHandle,
        ADC_CORE
      ) != pdPASS) {
    fatal("ERROR: task ADC gagal dibuat.");
  }

  sampleTimer = timerBegin(1000000);

  if (!sampleTimer) {
    fatal("ERROR: timer gagal dibuat.");
  }

  timerStop(sampleTimer);
  timerAttachInterrupt(sampleTimer, &sampleISR);
  timerWrite(sampleTimer, 0);
  timerAlarm(sampleTimer, PERIOD_US, true, 0);
  timerStart(sampleTimer);
}

void pollSerialReport() {
  processSerialDiagnosticCommand();

  Packet p;

  if (xQueueReceive(
        reportQueue,
        &p,
        pdMS_TO_TICKS(1000)
      ) == pdTRUE) {
    printPacket(p);
  }
}
