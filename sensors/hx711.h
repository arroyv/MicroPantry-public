#ifndef SENSOR_HX711_H
#define SENSOR_HX711_H

#include "../globals.h"

// [CONFIG] Cloud Sampling Settings
#define CLOUD_SAMPLE_COUNT 15
#define CLOUD_SETTLE_DISCARD 2   // Skip first N readings after HX711 wake (noisy)
#define CLOUD_OUTLIER_LIMIT 2000000.0  // ADC spike threshold (same as AP mode)
#define CLOUD_NEGATIVE_FLOOR -2.0      // Readings below this flag scale as suspect
// Note: DEADBAND_LIMIT removed for Cloud Mode (handled in SQL)
#define DEADBAND_LIMIT_AP 0.20    // Keep for Dashboard visual stability
#define AP_SPIKE_LIMIT_LB 1000.0  // Reject single-sample readings above this weight (lbs)

// --- HELPER: SORTING ---
void sortArray(float* a, int n) {
  for (int i = 1; i < n; ++i) {
    float key = a[i];
    int j = i - 1;
    while (j >= 0 && a[j] > key) {
      a[j + 1] = a[j];
      j = j - 1;
    }
    a[j + 1] = key;
  }
}

// --- SMART TARE (Used by Dashboard Button) ---
long getSmartOffset(int idx) {
  if (idx < 0 || idx >= 4) return 0;
  if (!cfg.scale_enabled[idx]) return 0;

  scales[idx].power_up();
  unsigned long wakeStart = millis();
  while (millis() - wakeStart < 100) {
    if (apEnabled) handleNetwork();
    esp_task_wdt_reset();
    delay(10);
  }

  long readings[10];
  int successCount = 0;
  unsigned long cycleStart = millis();

  for (int i = 0; i < 10; i++) {
    if (millis() - cycleStart > 3000) break;
    esp_task_wdt_reset();
    if (apEnabled) handleNetwork();

    if (scales[idx].wait_ready_timeout(200)) {
      readings[successCount++] = scales[idx].read();  // Pack contiguously
    }
  }
  scales[idx].power_down();

  if (successCount < 5) return 0;

  // Sort only the valid entries
  for (int i = 0; i < successCount - 1; i++) {
    for (int j = 0; j < successCount - 1 - i; j++) {
      if (readings[j] > readings[j + 1]) {
        long temp = readings[j];
        readings[j] = readings[j + 1];
        readings[j + 1] = temp;
      }
    }
  }
  // Trimmed mean: discard top and bottom ~33%
  int trim = successCount / 3;
  long sum = 0;
  int count = 0;
  for (int i = trim; i < successCount - trim; i++) { sum += readings[i]; count++; }
  return (count > 0) ? (sum / count) : 0;
}

void applySmartTare(int idx) {
  if (idx < 0 || idx >= 4) return;
  // Skip tare on uncalibrated scales — offset is meaningless without a cal factor
  if (isnan(cfg.hx711_cals[idx])) {
    Serial.println("X Smart Tare SKIPPED Scale " + String(idx + 1) + " (uncalibrated)");
    return;
  }
  long offset = getSmartOffset(idx);
  if (offset != 0) {
    scales[idx].set_offset(offset);
    cfg.hx711_offsets[idx] = offset;
    current_weights[idx] = 0.0;
    cur_mass[idx] = 0.0;
    saveConfig();
    Serial.println("✓ Smart Tare Applied to Scale " + String(idx + 1));
  } else {
    Serial.println("X Smart Tare SKIPPED Scale " + String(idx + 1));
  }
}

// --- BURST SNAPSHOT (non-destructive — caller decides what to do with results) ---
bool takeBurstSnapshot(float out_mass[4]) {
  bool anySuccess = false;
  for (int i = 0; i < 4; i++) {
    out_mass[i] = NAN;
    if (!cfg.scale_enabled[i] || isnan(cfg.hx711_cals[i])) continue;

    scales[i].power_up();
    if (apEnabled) delay(20);

    bool ready = false;
    if (apEnabled) {
      uint32_t ws = millis();
      while (millis() - ws < 600) {
        if (scales[i].is_ready()) { ready = true; break; }
        handleNetwork(); esp_task_wdt_reset(); delay(1);
      }
    } else {
      ready = scales[i].wait_ready_timeout(600);
    }

    if (ready) {
      for (int k = 0; k < CLOUD_SETTLE_DISCARD; k++) {
        if (scales[i].wait_ready_timeout(150)) scales[i].get_units(1);
        esp_task_wdt_reset();
      }
      float samples[CLOUD_SAMPLE_COUNT];
      int vc = 0;
      for (int k = 0; k < CLOUD_SAMPLE_COUNT + 3 && vc < CLOUD_SAMPLE_COUNT; k++) {
        if (scales[i].wait_ready_timeout(150)) {
          float v = scales[i].get_units(1);
          if (abs(v) < CLOUD_OUTLIER_LIMIT) samples[vc++] = v;
        }
        esp_task_wdt_reset();
      }
      if (vc >= 5) {
        sortArray(samples, vc);
        int trim = vc / 3;
        float sum = 0; int cnt = 0;
        for (int k = trim; k <= vc - trim - 1; k++) { sum += samples[k]; cnt++; }
        if (cnt > 0) { out_mass[i] = sum / cnt; anySuccess = true; }
      }
    }
    scales[i].power_down();
  }
  return anySuccess;
}

// --- DRIFT CHECK (compares cur_mass against SD anchor, logs alert if exceeded) ---
void checkScaleDrift() {
  for (int i = 0; i < 4; i++) {
    if (!cfg.scale_enabled[i] || !anchor_valid[i]) continue;
    if (isnan(cur_mass[i]) || isnan(anchor_mass[i])) continue;
    float drift = abs(cur_mass[i] - anchor_mass[i]);
    if (drift > cfg.drift_threshold_lb) {
      if (!drift_alert[i]) {
        drift_alert[i] = true;
        logEvent("SCALE_DRIFT", "S" + String(i + 1) + " drift=" + String(drift, 2) + cfg.scale_units);
      }
    } else {
      drift_alert[i] = false;
    }
  }
}

// --- SCALE ANCHOR PERSISTENCE (checksummed binary file on SD) ---
const char* SCALE_ANCHOR_FILE = "/scale_anchor.bin";

struct ScaleAnchorData {
  float    mass[4];
  bool     valid[4];
  float    cal[4];     // calibration mirror — recovery copy if config.json is lost
  long     offset[4];
  uint32_t ts;
  uint8_t  checksum;  // XOR of all preceding bytes
};

bool loadScaleAnchor() {
  if (!ensureSD()) return false;
  if (!SD.exists(SCALE_ANCHOR_FILE)) return false;
  File f = SD.open(SCALE_ANCHOR_FILE, FILE_READ);
  if (!f || f.size() != sizeof(ScaleAnchorData)) { if (f) f.close(); return false; }
  ScaleAnchorData d;
  f.read((uint8_t*)&d, sizeof(d));
  f.close();
  uint8_t chk = 0;
  for (size_t i = 0; i < sizeof(d) - 1; i++) chk ^= ((uint8_t*)&d)[i];
  if (chk != d.checksum) {
    Serial.println("X [Anchor] Checksum mismatch — discarding");
    SD.remove(SCALE_ANCHOR_FILE);
    return false;
  }
  memcpy(anchor_mass,  d.mass,  sizeof(anchor_mass));
  memcpy(anchor_valid, d.valid, sizeof(anchor_valid));
  anchor_ts = d.ts;
  // Calibration recovery: if config lost its cal factors (SD corruption /
  // factory default) but the anchor mirror has them, surface the values so
  // the user can restore without a physical recalibration. Not auto-applied.
  for (int i = 0; i < 4; i++) {
    if (isnan(cfg.hx711_cals[i]) && !isnan(d.cal[i])) {
      Serial.printf("!! [Anchor] Scale %d cal missing from config — anchor mirror has cal=%.2f offset=%ld\n",
                    i + 1, d.cal[i], d.offset[i]);
      logEvent("CAL_RECOVERY", "S" + String(i + 1) + " cal=" + String(d.cal[i], 2) +
               " off=" + String(d.offset[i]));
    }
  }
  return true;
}

void saveScaleAnchor() {
  if (!ensureSD()) return;
  ScaleAnchorData d;
  memcpy(d.mass,  anchor_mass,  sizeof(d.mass));
  memcpy(d.valid, anchor_valid, sizeof(d.valid));
  memcpy(d.cal,    cfg.hx711_cals,    sizeof(d.cal));
  memcpy(d.offset, cfg.hx711_offsets, sizeof(d.offset));
  // Unsynced clock (dead RTC + no NTP): write ts=0 so readers can tell the
  // timestamp is unknown, instead of a tiny epoch that defeats the stale check.
  time_t nowT = time(NULL);
  d.ts = (nowT >= (time_t)MIN_VALID_EPOCH) ? (uint32_t)nowT : 0;
  uint8_t chk = 0;
  for (size_t i = 0; i < sizeof(d) - 1; i++) chk ^= ((uint8_t*)&d)[i];
  d.checksum = chk;
  if (SD.exists(SCALE_ANCHOR_FILE)) SD.remove(SCALE_ANCHOR_FILE);
  File f = SD.open(SCALE_ANCHOR_FILE, FILE_WRITE);
  if (f) {
    if (f.write((uint8_t*)&d, sizeof(d)) != sizeof(d)) sysHealth.sd_failure = true;
    f.close();
  } else {
    sysHealth.sd_failure = true;
  }
  Serial.println("✓ [Anchor] Saved to SD");
}

bool initScale() {
  int d[4] = { SCALE_1_DOUT, SCALE_2_DOUT, SCALE_3_DOUT, SCALE_4_DOUT };
  int s[4] = { SCALE_1_SCK, SCALE_2_SCK, SCALE_3_SCK, SCALE_4_SCK };
  for (int i = 0; i < 4; i++) {
    if (cfg.scale_enabled[i]) {
      if (isnan(cfg.hx711_cals[i])) {
        Serial.printf("⚠ Scale %d enabled but uncalibrated, skipping\n", i + 1);
        cur_mass[i] = NAN;
        continue;
      }
      scales[i].begin(d[i], s[i]);
      scales[i].set_scale(cfg.hx711_cals[i]);
      if (cfg.hx711_offsets[i] != 0) scales[i].set_offset(cfg.hx711_offsets[i]);
      if (cfg.plugged_in_mode) {
        scales[i].power_up();  // Stay on — eliminates 600ms startup delay per poll
      } else {
        scales[i].power_down();
      }
    }
  }
  return true;
}

void pollScales(uint32_t now) {
  for (int i = 0; i < 4; i++) {
    if (!cfg.scale_enabled[i]) continue;

    // [STRATEGY 0: PLUGGED-IN MODE]
    // Scales stay powered on permanently (powered up at init), so skip
    // the 600ms startup wait and use a short 150ms ready timeout instead.
    // Median-of-3 prefilter kills single-sample spikes before the EMA sees them.
    if (cfg.plugged_in_mode && !apEnabled) {
      // Self-heal: if the chip isn't responding it may have been powered down
      // (e.g. the AP branch ran while AP was toggled on, then off again) —
      // power it back up once and allow the full 600ms cold-start wait.
      if (!scales[i].wait_ready_timeout(150)) {
        scales[i].power_up();
        scales[i].wait_ready_timeout(600);
      }
      float s[3];
      int n = 0;
      for (int k = 0; k < 3; k++) {
        if (scales[i].wait_ready_timeout(150)) s[n++] = scales[i].get_units(1);
        esp_task_wdt_reset();
      }
      if (n > 0) {
        sortArray(s, n);
        float val = (n == 3) ? s[1] : (n == 2) ? (s[0] + s[1]) * 0.5f : s[0];
        if (abs(val) > AP_SPIKE_LIMIT_LB) {
          sysHealth.scale_fail_count[i]++;
          if (sysHealth.scale_fail_count[i] >= 3) {
            sysHealth.scale_disconnected[i] = true;
            cur_mass[i] = NAN;
          }
        } else {
          sysHealth.scale_fail_count[i] = 0;
          sysHealth.scale_disconnected[i] = false;
          // Slower than AP mode (0.4): we poll 4x faster, so settling time
          // stays similar while noise is averaged down harder.
          float alpha = 0.15;
          if (isnan(current_weights[i])) current_weights[i] = val;
          current_weights[i] = (alpha * val) + ((1.0 - alpha) * current_weights[i]);
          cur_mass[i] = (abs(current_weights[i]) < DEADBAND_LIMIT_AP) ? 0.0f : current_weights[i];
        }
      } else {
        sysHealth.scale_fail_count[i]++;
        if (sysHealth.scale_fail_count[i] >= 3) sysHealth.scale_disconnected[i] = true;
      }
      // No power_down — scales stay on in plugged-in mode
      continue;
    }

    scales[i].power_up();

    // [FIX] Give the HX711 chip a moment to actually register the pin change
    if (!apEnabled) delay(20);

    // [CRITICAL TIMING FIX]
    // Waking from power_down, HX711 takes exactly 400ms to produce the first reading.
    // We must wait at least 500-600ms here, otherwise it will instantly timeout!
    int timeout = 600;

    // [FIX #1] Yield to web server during scale wait in AP mode
    // Instead of blocking wait_ready_timeout(), poll is_ready() and service network
    bool scaleReady = false;
    if (apEnabled) {
      uint32_t waitStart = millis();
      while ((millis() - waitStart) < (uint32_t)timeout) {
        if (scales[i].is_ready()) { scaleReady = true; break; }
        handleNetwork();
        esp_task_wdt_reset();
        delay(1);
      }
    } else {
      scaleReady = scales[i].wait_ready_timeout(timeout);
    }

    if (scaleReady) {

      // [STRATEGY 1: DASHBOARD MODE]
      if (apEnabled) {
        float val = scales[i].get_units(1);

        if (abs(val) > AP_SPIKE_LIMIT_LB) {
          sysHealth.scale_fail_count[i]++;
          if (sysHealth.scale_fail_count[i] >= 3) {
            sysHealth.scale_disconnected[i] = true;
            cur_mass[i] = NAN;
          }
          // Skip this reading but don't immediately mark disconnected
        } else {
          sysHealth.scale_fail_count[i] = 0;
          sysHealth.scale_disconnected[i] = false;

          float alpha = 0.4;
          if (isnan(current_weights[i])) current_weights[i] = val;

          current_weights[i] = (alpha * val) + ((1.0 - alpha) * current_weights[i]);

          if (abs(current_weights[i]) < DEADBAND_LIMIT_AP) cur_mass[i] = 0.0;
          else cur_mass[i] = current_weights[i];
        }
      }

      // [STRATEGY 2: CLOUD/BURST MODE]
      else {
        // Phase 1: Discard settling readings (HX711 first samples after wake are noisy)
        for (int k = 0; k < CLOUD_SETTLE_DISCARD; k++) {
          if (scales[i].wait_ready_timeout(150)) {
            scales[i].get_units(1);  // read and throw away
          }
          esp_task_wdt_reset();
        }

        // Phase 2: Collect real samples with outlier rejection
        float samples[CLOUD_SAMPLE_COUNT];
        int validCount = 0;
        int totalAttempts = CLOUD_SAMPLE_COUNT + 3;  // extra attempts to compensate for rejected outliers
        for (int k = 0; k < totalAttempts && validCount < CLOUD_SAMPLE_COUNT; k++) {
          if (scales[i].wait_ready_timeout(150)) {
            float val = scales[i].get_units(1);
            // Reject ADC spikes (disconnected/noise)
            if (abs(val) < CLOUD_OUTLIER_LIMIT) {
              samples[validCount++] = val;
            }
          }
          esp_task_wdt_reset();
        }

        if (validCount >= 5) {
          sortArray(samples, validCount);
          int trim = validCount / 3;
          int startIdx = trim;
          int endIdx = validCount - trim - 1;
          float sum = 0;
          int items = 0;
          for (int k = startIdx; k <= endIdx; k++) {
            sum += samples[k];
            items++;
          }
          float finalVal = (items > 0) ? (sum / items) : 0.0;

          sysHealth.scale_fail_count[i] = 0;
          sysHealth.scale_disconnected[i] = false;

          // Flag suspect if reading is significantly negative (needs recalibration)
          sysHealth.scale_suspect[i] = (finalVal < CLOUD_NEGATIVE_FLOOR);
          sysHealth.scale_sample_count[i] = validCount;

          cur_mass[i] = finalVal;
          current_weights[i] = finalVal;

        } else {
          sysHealth.scale_fail_count[i]++;
          if (sysHealth.scale_fail_count[i] >= 3) {
            sysHealth.scale_disconnected[i] = true;
          }
          sysHealth.scale_sample_count[i] = validCount;
        }
      }

    } else {
      sysHealth.scale_fail_count[i]++;
      if (sysHealth.scale_fail_count[i] >= 3) {
        sysHealth.scale_disconnected[i] = true;
      }
    }

    scales[i].power_down();  // Always power down after poll (prevents stuck-on drain in AP mode)
  }
}

#endif
