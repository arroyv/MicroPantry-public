/*******************************************************
 * MicroPantryFreedge – ESP32-S3 Feather + Adalogger
 *******************************************************/

#include "globals.h"
#include "config.h"
#include "sensors.h"
#include "logging.h"
#include "web_server.h"
#include "azure_iot.h"

#define WDT_TIMEOUT 60  // 60 seconds
Config cfg;
RTC_PCF8523 rtc_pcf;
HX711 scales[4];
WebServer server(80);
DNSServer dnsServer;

unsigned long lastLogTime = 0;
uint32_t lastWifiRetry = 0;
// [FIX] Global SD Flag
bool sdStarted = false;
// [FIX] NTP Fail Counter
RTC_DATA_ATTR int ntpFailCount = 0;

// --- RTC Memory: scale pre-snapshot state (survives light sleep, lost on power cycle) ---
RTC_DATA_ATTR float    rtc_pre_mass[4]      = { NAN, NAN, NAN, NAN };
RTC_DATA_ATTR bool     rtc_pre_captured[4]  = { false, false, false, false };
RTC_DATA_ATTR bool     rtc_door_was_open[2] = { false, false };
RTC_DATA_ATTR uint32_t rtc_settle_start     = 0;
RTC_DATA_ATTR int      rtc_settle_door_idx  = -1;


void handleDoorLogic(int doorIdx, int pin, volatile bool &evtFlag, uint32_t &lastCheck, bool &curState) {
  // 1. Quick Check: Did the ISR fire?
  if (!evtFlag) return;

  uint32_t now = millis();

  // 2. Debounce: suppress for 500ms after a valid event, but KEEP the flag
  // armed — a fast open→close inside the window would otherwise lose its
  // closing edge and leave the door state wedged "open". Once the window
  // passes, the retained flag triggers a fresh physical-state read below.
  if (now - lastCheck < 500) {
    return;
  }

  if (cfg.door_enabled[doorIdx]) {
    // 3. Read the PHYSICAL state (3 samples, majority vote to reject noise)
    int highs = 0;
    for (int i = 0; i < 3; i++) { highs += (digitalRead(pin) == HIGH); delayMicroseconds(500); }
    bool physicalState = (highs >= 2);
    // 4. Only act if state actually CHANGED
    if (physicalState != curState) {
      curState = physicalState;
      logEvent("DOOR" + String(doorIdx + 1), physicalState ? "OPEN" : "CLOSED");
      Serial.printf("-> Door %d %s.\n", doorIdx + 1, physicalState ? "Opened" : "Closed");

      if (physicalState == true) {
        // Door OPENED: if a settle from the previous close is still pending,
        // that cycle's delta is unmeasurable — cancel it so it can't fire
        // mid-open and pair a garbage post against the new pre-snapshot.
        if (rtc_settle_door_idx >= 0) {
          logEvent("ANCHOR_SKIP", "D" + String(rtc_settle_door_idx + 1) +
                   " settle canceled by D" + String(doorIdx + 1) + " open");
          rtc_settle_door_idx = -1;
          rtc_settle_start    = 0;
        }
        // Capture pre-weight snapshot
        Serial.println(">> [Anchor] Door open — snapping pre-weight...");
        if (cfg.plugged_in_mode) {
          // EMA has been running continuously — use current value directly
          for (int i = 0; i < 4; i++) {
            rtc_pre_mass[i]     = cur_mass[i];
            rtc_pre_captured[i] = !isnan(cur_mass[i]);
          }
          rtc_door_was_open[doorIdx] = true;
          Serial.printf("   Pre (EMA): %.2f / %.2f / %.2f / %.2f\n",
                        cur_mass[0], cur_mass[1], cur_mass[2], cur_mass[3]);
        } else {
          float snap[4];
          if (takeBurstSnapshot(snap)) {
            for (int i = 0; i < 4; i++) {
              rtc_pre_mass[i]     = snap[i];
              rtc_pre_captured[i] = !isnan(snap[i]);
            }
            rtc_door_was_open[doorIdx] = true;
            Serial.printf("   Pre: %.2f / %.2f / %.2f / %.2f\n", snap[0], snap[1], snap[2], snap[3]);
          } else {
            Serial.println("X [Anchor] Pre-snapshot failed");
          }
        }
      } else {
        // Door CLOSED: start settle timer; post-burst happens in loop after settle elapses
        rtc_door_was_open[doorIdx] = false;
        rtc_settle_door_idx        = doorIdx;
        rtc_settle_start           = millis();  // elapsed-time form is rollover-safe
        keepAwakeStart             = millis();  // extend awake window to cover settle + burst
        Serial.printf(">> [Anchor] Door close — settle timer started (%lu ms)\n", cfg.scale_settle_ms);
      }
      pendingDoorUpload = true;
    }
  } else {
    curState = false;  // Force closed if disabled
  }

  evtFlag = false;  // Reset interrupt flag
  lastCheck = now;
}

// A "Smart Delay" that keeps WiFi and Azure alive while waiting
void safeWait(int ms) {
  uint32_t start = millis();
  while (millis() - start < ms) {
    if (apEnabled) handleNetwork();
    esp_task_wdt_reset();
    delay(10);
  }
}



// [NEW] Dynamically Start/Stop Serial
void applySerialState() {
  if (cfg.serial_enabled) {
    // Only start if not already started.
    // (Safe to call begin() multiple times on ESP32, it just re-inits)
    Serial.begin(115200);
    delay(100);
    // Print a test message so we know it worked
    if (Serial) Serial.println("\n\n[SYSTEM] Serial Debug Enabled");
  } else {
    // Print goodbye before cutting the line
    if (Serial) Serial.println("[SYSTEM] Serial Debug Disabling...");
    delay(50);
    Serial.end();  // Disconnects USB CDC
  }
}

void performCloudBurst(bool isEvent) {
  if (!cfg.internet_enabled) {
    Serial.println("[Cloud] Skip: internet disabled");
    return;
  }

  // 1. Connect WiFi (Only if needed)
  if (!wifiConnected && !apEnabled && cfg.wifi_ssid.length() > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(cfg.wifi_ssid.c_str(), cfg.wifi_pass.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - t0 < 4000)) {
      delay(100);
      esp_task_wdt_reset();
    }
  }

  // 2. Send Data
  if (!wifiConnected) {
    Serial.println("[Cloud] Skip: WiFi not connected");
  }
  if (wifiConnected) {
    // Sync time if lost (needed for SSL)
    if (time(NULL) < MIN_VALID_EPOCH) {
      syncTimeNTP();
      if (time(NULL) < MIN_VALID_EPOCH) {
        ntpFailCount++;
        Serial.println("X NTP Failed. Count: " + String(ntpFailCount));
        // [FIX] Hard Reboot if we cannot get time repeatedly (likely stuck stack)
        if (ntpFailCount > 5) {
          Serial.println("XXX NTP Critical Fail. Rebooting.");
          delay(100);
          ESP.restart();
        }
      } else {
        ntpFailCount = 0;  // Reset on success
      }
    }

    if (cfg.azure_enable) {
      sendAzureTelemetry(isEvent);
    }
  }

  // If we are in High Power Mode (timer active), STAY ONLINE.
  // Plugged-in mode never disconnects WiFi between telemetry calls.
  if (!apEnabled && !cfg.plugged_in_mode) {
    uint32_t activeAwakeMs = (rtc_settle_door_idx >= 0) ? KEEP_AWAKE_DOOR_MS : KEEP_AWAKE_NORMAL_MS;
    if ((millis() - keepAwakeStart) < activeAwakeMs) {
      esp_task_wdt_reset();
    } else {
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);
    }
  }
}

void setup() {

  // 1. Load Config FIRST (so we know if Serial is enabled)
  // [FIX] Initialize SD once here
  sdStarted = SD.begin(PIN_SD_CS);
  bool configLoaded = false;

  if (sdStarted) {
    configLoaded = loadConfig();
  }

  // 2. Apply Serial State
  applySerialState();
  // 3. Normal Boot
  if (cfg.serial_enabled) delay(1000);
  Serial.println("\n\n=== BOOT STARTING ===");
  Serial.print(">> [BOOT] Last Reset Reason: ");

  // [FIX] Store the reason in a variable so we can check it below
  String reason = getResetReason();
  Serial.println(reason);

  // [FIX] Initialize RTC variables on Cold Boot
  if (reason == "Power On") {
    ntpFailCount = 0;
  }

  // Any path into setup() means millis() restarted, so a settle timer armed
  // before the reset (crash/WDT/software) would fire as a phantom door cycle.
  // (RTC_DATA_ATTR skips initializers on non-power-on resets.)
  if (rtc_settle_door_idx >= 0) {
    Serial.println(">> [Anchor] Clearing stale settle state from before reset");
    rtc_settle_door_idx = -1;
    rtc_settle_start    = 0;
  }

  // [HARDWARE FIX] Slow down I2C to 100kHz for maximum stability
  Wire.begin();
  Wire.setClock(100000);

  // [1] Filesystem
  Serial.println(">> [1/5] Initializing SD Card...");
  if (sdStarted) {
    Serial.println("✓ SD mounted on Pin " + String(PIN_SD_CS));
    ensureDir(ALERT_DIR);
    ensureDir(LOG_DIR);
  } else {
    Serial.println("X SD Failed");
    sysHealth.sd_failure = true;
  }

  // [2] Config
  Serial.println(">> [2/5] Loading Configuration...");
  if (configLoaded) {
    Serial.println("✓ Config loaded.");
  } else {
    Serial.println("⚠ Config failed, using defaults");
  }

  // [3] RTC
  Serial.println(">> [3/5] Starting I2C & RTC...");
  if (rtc_pcf.begin()) {
    rtc_ok = true;
    rtc_is_pcf = true;
    // Set ESP32 system clock from RTC so time(NULL) works before NTP
    time_t rtcEpoch = rtc_pcf.now().unixtime();
    struct timeval tv = { .tv_sec = rtcEpoch, .tv_usec = 0 };
    settimeofday(&tv, NULL);
    Serial.println("✓ RTC Started");
  } else {
    Serial.println("X RTC Failed");
    sysHealth.rtc_failure = true;  // Flag immediately so first telemetry reflects reality
  }

  // [4] SENSORS
  Serial.println(">> [4/5] Starting Sensors...");
  initSensors();
  // Force one immediate poll so health flags reflect reality before first telemetry
  pollSensors(millis(), true);

  // [4b] SCALE ANCHOR — load persisted reference weights from SD
  Serial.println(">> [4b] Loading scale anchor...");
  if (sdStarted && loadScaleAnchor()) {
    Serial.println("✓ Scale anchor loaded");
    time_t bootT = time(NULL);
    if (anchor_ts == 0 || bootT < (time_t)MIN_VALID_EPOCH) {
      // Either the anchor was saved with an unsynced clock or ours is unsynced
      // now — age is unknowable, so treat the anchor as stale to be safe.
      anchor_stale = true;
      Serial.println("⚠ Scale anchor age unknown (clock unsynced) — treating as stale");
      logEvent("ANCHOR_STALE", "age unknown (clock unsynced)");
    } else {
      uint32_t anchorAge = (uint32_t)bootT - anchor_ts;
      anchor_stale = (anchorAge > cfg.anchor_stale_sec);
      if (anchor_stale) {
        Serial.println("⚠ Scale anchor stale (>" + String(cfg.anchor_stale_sec / 3600) + "h)");
        logEvent("ANCHOR_STALE", "age=" + String(anchorAge / 3600) + "h");
      }
    }
    // On hard power cycle: seed RTC pre-snapshots from anchor as best-effort baseline
    if (reason == "Power On" || reason == "Brownout") {
      for (int i = 0; i < 4; i++) {
        rtc_pre_mass[i]     = anchor_mass[i];
        rtc_pre_captured[i] = anchor_valid[i];
      }
      // (settle state already cleared unconditionally earlier in setup)
      Serial.println(">> [Anchor] Pre-snapshot seeded from anchor (power cycle recovery)");
      logEvent("ANCHOR_RECOVERY", "seeded from SD anchor");
    }
  } else {
    Serial.println("⚠ No scale anchor found (first boot or SD missing)");
  }

  // [5] NETWORK (Crash Fix Applied)
  Serial.println(">> [5/5] Starting Network...");

  // A. Load Preference
  apEnabled = cfg.ap_mode_persistent;
  // B. Register Web Routes (Safe to do anytime)
  initWebServer();
  // C. Apply Mode
  if (apEnabled) {
    Serial.println(">> AP Mode is ENABLED (Persistent). Starting WiFi...");
    applyNetMode();
    // Starts WiFi, AP, and calls ensureServerState()
  } else {
    Serial.println(">> AP Mode is DISABLED. Starting Offline.");
    // Eager non-blocking WiFi connect for cloud-burst mode
    if (cfg.internet_enabled && cfg.wifi_ssid.length() > 0) {
      WiFi.mode(WIFI_STA);
      WiFi.begin(cfg.wifi_ssid.c_str(), cfg.wifi_pass.c_str());
      Serial.println(">> WiFi started (non-blocking), will connect in background.");
    } else {
      WiFi.mode(WIFI_OFF);
    }
  }

  // D. Disable Persistence (Must happen AFTER mode is set to avoid S3 crash)
  WiFi.persistent(false);

  delay(500);
  // [FINAL] Watchdog
  Serial.println(">> [FINAL] Enabling Watchdog...");
  esp_task_wdt_config_t wdt_config = {
    .timeout_ms = WDT_TIMEOUT * 1000,
    .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
    .trigger_panic = true
  };
  // Framework pre-initializes WDT with ~5s timeout; init() fails if already running.
  // Use reconfigure() to actually apply our 60s timeout.
  if (esp_task_wdt_init(&wdt_config) == ESP_ERR_INVALID_STATE) {
    esp_task_wdt_reconfigure(&wdt_config);
  }
  esp_task_wdt_add(NULL);

  if (cfg.azure_enable) connectToAzure();

  // [NEW] Attach Interrupt to Boot Button (GPIO 0)
  pinMode(AP_BUTTON_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(AP_BUTTON_PIN), onApButtonChange, FALLING);

  // [FIX] S3 Sleep Wakeup Logic
  // Enable wakeup for GPIO 0 (Low Level)
  gpio_wakeup_enable((gpio_num_t)AP_BUTTON_PIN, GPIO_INTR_LOW_LEVEL);
  // [ADD THIS] Door Wakeup (Assuming Doors trigger on CHANGE or HIGH/LOW)
  // If your door switch pulls LOW when open, use GPIO_INTR_LOW_LEVEL.
  // If it goes HIGH, use GPIO_INTR_HIGH_LEVEL.
  if (cfg.door_enabled[0]) {
    gpio_wakeup_enable((gpio_num_t)PIN_DOOR_1, GPIO_INTR_ANYEDGE);  // or LOW_LEVEL
  }
  if (cfg.door_enabled[1]) {
    gpio_wakeup_enable((gpio_num_t)PIN_DOOR_2, GPIO_INTR_ANYEDGE);
  }
  esp_sleep_enable_gpio_wakeup();

  Serial.println("✓ Boot Complete. Entering Loop...");
  logEvent("SYSTEM", "Boot Complete");
}

void loop() {
  esp_task_wdt_reset();
  // ============================================================
  // [FIX] 0. Handle Web Commands (The missing link!)
  // ============================================================
  if (triggerTareAll) {
    Serial.println("\n>>> [CMD] Processing Tare Request...");
    if (triggerTareIndex == -1) {
      // Case A: Zero ALL Enabled Scales
      for (int i = 0; i < 4; i++) {
        if (cfg.scale_enabled[i]) {
          Serial.print("[CMD] Taring Scale ");
          Serial.print(i + 1);
          Serial.println("...");
          applySmartTare(i);
        }
      }
    } else {
      // Case B: Zero Specific Scale
      Serial.print("[CMD] Taring Scale ");
      Serial.print(triggerTareIndex + 1);
      Serial.println("...");
      applySmartTare(triggerTareIndex);
    }

    Serial.println(">>> [CMD] Tare Complete. Resuming Loop.");
    // Reset Flags
    triggerTareAll = false;
    triggerTareIndex = -1;
  }
  // ============================================================
  uint32_t now = millis();
  // [TRACE] Loop Start (Comment out to reduce spam if needed, but useful for now)
  // Serial.println("[TRACE] Loop...");
  // 1. POLL SENSORS
  pollSensors(now, false);

  // 2. Periodic Logging (includes scale read so cloud always has a current baseline)
  if (now - lastLogTime >= (cfg.log_interval_sec * 1000UL)) {
    lastLogTime = now;
    pollSensorsNoScales(now);
    pollScales(now);       // baseline read — catches vandalized doors, provides fallback weight
    checkScaleDrift();     // compare against anchor, flag if drifted
    pollLogging(now);
    performCloudBurst(false);
  }

  // 3. DOOR LOGIC (The Fix)
  // Check BOTH doors sequentially.
  // If both open at once, 'pendingDoorUpload' will be true,
  // and 'cur_door_open' will hold the correct state for BOTH.
  handleDoorLogic(0, PIN_DOOR_1, door1_evt, lastDoor1Check, cur_door_open[0]);
  handleDoorLogic(1, PIN_DOOR_2, door2_evt, lastDoor2Check, cur_door_open[1]);
  // 4. BATCH UPLOAD (with throttle to prevent bounce-flooding)
  // If either door triggered a change, send ONE update now — but rate-limited.
  // Per-door detection is independent (each has its own debounce timer),
  // so door 1 opening never blocks door 2 from being detected.
  // The throttle only limits how often we actually upload/log.
  if (pendingDoorUpload) {
    if (now - lastDoorUploadTime >= MIN_DOOR_UPLOAD_GAP_MS) {
      Serial.println(">> [DOOR] Batch Upload Triggered");
      // Trigger high-power mode only on actual uploads, not on every bounce
      keepAwakeStart = millis();
      // Force fresh sensor read so cloud upload has current values, not stale data
      pollSensors(now, true);
      // Always log door events to SD so data is preserved even without WiFi
      if (cfg.logging_enabled) writeLog();
      performCloudBurst(true);
      lastDoorUploadTime = now;
      pendingDoorUpload = false;
    }
    // else: too soon — keep pendingDoorUpload=true so the latest state
    // gets uploaded on the next eligible loop pass
  }
  // 4b. POST-CLOSE SETTLE CHECK — take post-burst once settle window has elapsed
  if (rtc_settle_door_idx >= 0 && (millis() - rtc_settle_start) >= cfg.scale_settle_ms) {
    Serial.println(">> [Anchor] Settle window elapsed — taking post-close snapshot...");
    float post[4];
    bool ok;
    if (cfg.plugged_in_mode) {
      memcpy(post, cur_mass, sizeof(post));  // EMA running continuously
      ok = true;
      Serial.println(">> [Anchor] Post-close: using EMA value");
    } else {
      ok = takeBurstSnapshot(post);
    }
    if (ok) {
      float delta[4];
      for (int i = 0; i < 4; i++) {
        cur_mass[i] = post[i];
        delta[i] = (rtc_pre_captured[i] && !isnan(rtc_pre_mass[i]) && !isnan(post[i]))
                     ? (post[i] - rtc_pre_mass[i]) : NAN;
        if (!isnan(post[i])) {
          anchor_mass[i]  = post[i];
          anchor_valid[i] = true;
          drift_alert[i]  = false;
        }
      }
      time_t settleT = time(NULL);
      anchor_ts    = (settleT >= (time_t)MIN_VALID_EPOCH) ? (uint32_t)settleT : 0;
      anchor_stale = false;
      saveScaleAnchor();
      memcpy(pre_mass_pending,   rtc_pre_mass, sizeof(pre_mass_pending));
      memcpy(delta_mass_pending, delta,        sizeof(delta_mass_pending));
      has_pending_delta = true;
      if (cfg.logging_enabled) writeLog();
      performCloudBurst(true);
      logEvent("DOOR_CYCLE", "Door" + String(rtc_settle_door_idx + 1) +
               " delta=" + String(delta[0], 2) + "/" + String(delta[1], 2) +
               "/" + String(delta[2], 2) + "/" + String(delta[3], 2));
    } else {
      Serial.println("X [Anchor] Post-close snapshot failed");
      logEvent("ANCHOR_ERR", "Post-close burst failed D" + String(rtc_settle_door_idx + 1));
    }
    // Clear settle state regardless of success
    rtc_settle_door_idx = -1;
    rtc_settle_start    = 0;
    has_pending_delta   = false;
    for (int i = 0; i < 4; i++) rtc_pre_captured[i] = false;
  }


   // 5. AP Button Logic (Fixed for Responsiveness)
  if (ap_btn_evt) {
    ap_btn_evt = false;
    static uint32_t lastApBtnAction = 0;
    // Debounce: ignore presses within 2 seconds of last action
    if (millis() - lastApBtnAction < 2000) {
      // Spurious/bounce — skip
    } else {
    lastApBtnAction = millis();
    Serial.println("[TRACE] Button Interrupt Fired");
    esp_task_wdt_reset();
    Serial.println("\n[BTN] Toggling AP Mode");

    apEnabled = !apEnabled;
    cfg.ap_mode_persistent = apEnabled;
    // AP toggles live even if the save fails — a failed save means the
    // setting won't survive a reboot, but the radio switches now either way.
    if (!saveConfig()) {
      Serial.println("X [BTN] Config save FAILED (SD?) — AP toggling anyway (won't persist)");
      logEvent("CONFIG_ERR", "AP toggle save failed");
    }
    applyNetMode();  // live radio + web server switch, no reboot needed
    Serial.printf("[BTN] AP Mode now %s\n", apEnabled ? "ON" : "OFF");
    } // end debounce else
  }

  // 6. Sleep Strategy
  if (apEnabled) {
    if (cfg.internet_enabled && !wifiConnected && cfg.wifi_ssid.length() > 0 && (now - lastWifiRetry > 20000)) {
      lastWifiRetry = now;
      WiFi.begin(cfg.wifi_ssid.c_str(), cfg.wifi_pass.c_str());
    }
    handleNetwork();
    delay(1);
  } else if (cfg.plugged_in_mode) {
    // Plugged-in: no sleep, no web server — fast loop with WiFi retry
    if (cfg.internet_enabled && !wifiConnected && cfg.wifi_ssid.length() > 0 && (now - lastWifiRetry > 20000)) {
      lastWifiRetry = now;
      WiFi.begin(cfg.wifi_ssid.c_str(), cfg.wifi_pass.c_str());
    }
    delay(1);
  } else {
    // [HIGH POWER MODE CHECK]
    // Use longer window when a settle timer is active (door event in progress)
    uint32_t activeAwakeMs = (rtc_settle_door_idx >= 0) ? KEEP_AWAKE_DOOR_MS : KEEP_AWAKE_NORMAL_MS;
    if ((millis() - keepAwakeStart) < activeAwakeMs) {
      // We are awake! Loop fast to catch new door events.
      delay(50);
      return;
    }
    // [BURST MODE SLEEP]

    // A. IF DEBUGGING: Just wait.
    // Keeps USB alive.
    if (cfg.serial_enabled) {
      Serial.println("[TRACE] 5. Fake Sleep (USB Active)...");
      Serial.print(cfg.sleep_duration_ms);
      // <--- USE VAR HERE
      Serial.println("ms...");
      // Use a safe delay loop that feeds the dog
      uint32_t sleepStart = millis();
      while (millis() - sleepStart < cfg.sleep_duration_ms) {
        esp_task_wdt_reset();
        // Break loop immediately if button OR DOORS are triggered!
        if (ap_btn_evt || door1_evt || door2_evt) break;
        delay(100);
      }

    }
    // B. IF DEPLOYED: Real Sleep. Saves Battery.
    else {
      // 2. Kill Radio
      if (WiFi.getMode() != WIFI_OFF) {
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        delay(10);
      }

      // 3. Configure Sleep
      esp_sleep_enable_timer_wakeup((uint64_t)cfg.sleep_duration_ms * 1000ULL);  // 3 seconds

      // 4. Protect Watchdog & Sleep
      esp_task_wdt_delete(NULL);

      esp_light_sleep_start();  // <--- CPU STOPS HERE

      esp_task_wdt_add(NULL);  // Start watching me again
      esp_task_wdt_reset();
    }
  }
}