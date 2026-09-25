#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include "globals.h"
#include "html_template.h"

// ---------- Web helpers / handlers ----------
void noCache() {
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, proxy-revalidate");
  server.sendHeader("Pragma", "no-cache");
  server.sendHeader("Expires", "0");
}
void sendHTML(const String& s) {
  noCache();
  server.send(200, "text/html; charset=utf-8", s);
}
void sendJSON(const JsonDocument& j) {
  String response;
  serializeJson(j, response);
  server.send(200, "application/json; charset=utf-8", response);
}

void sendJSONOk() {
  noCache();
  server.send(200, "application/json; charset=utf-8", "{\"ok\":true}");
}

void handleRoot() {
  noCache();
  server.send_P(200, "text/html; charset=utf-8", HTML);
}

void handleStatus() {
  JsonDocument doc;

  // 1. Basic System Info
  doc["fw"] = FW_VERSION;
  doc["now"] = isoTs();
  doc["device_name"] = cfg.device_name;

  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["connected"] = wifiConnected;
  if (wifiConnected) {
    wifi["rssi"] = WiFi.RSSI();
    wifi["ip"] = WiFi.localIP().toString();
    wifi["ssid"] = cfg.wifi_ssid;
  } else {
    wifi["ap_mode"] = apMode;
  }

  doc["batt_v"] = cur_battV;
  doc["batt_pct"] = cur_battPct;
  doc["batt_type"] = batt_sensor_type;
  doc["heap"] = ESP.getFreeHeap();
  doc["mode"] = apEnabled ? (apMode ? "AP" : (wifiConnected ? "WiFi" : "Offline")) : "Offline";

  doc["rtc_ok"] = rtc_ok;
  doc["sd_ok"] = (SD.cardType() != CARD_NONE);
  doc["ds18_ok"] = ds18_ok;
  doc["ds18_en"] = cfg.ds18_enabled;
  doc["logging_enabled"] = cfg.logging_enabled;

  // 3. DS18 Food Temp
  if (cfg.ds18_enabled && ds18_ok && !isnan(ds18C_last)) {
    doc["ds18"] = ds18C_last;
  } else {
    doc["ds18"] = (char*)NULL;
  }
  doc["ds18_debug"]["lastGoodC"] = ds18C_last;

  // 4. Scales
  JsonArray scalesArr = doc["scales"].to<JsonArray>();
  JsonArray scaleStatus = doc["scale_status"].to<JsonArray>();

  for (int i = 0; i < 4; i++) {
    if (cfg.scale_enabled[i]) {
      scalesArr.add(cur_mass[i]);
      scaleStatus.add(true);
    } else {
      scalesArr.add((char*)NULL);
      scaleStatus.add(false);
    }
  }
  doc["units"] = cfg.scale_units;

  // 5. Doors
  JsonArray doorsArr = doc["doors"].to<JsonArray>();
  JsonArray doorsEn = doc["d_en"].to<JsonArray>();

  for (int i = 0; i < 2; i++) {
    doorsArr.add(cur_door_open[i]);
    doorsEn.add(cfg.door_enabled[i]);
  }

  // 7. Health / Anomalies
  JsonObject health = doc["health"].to<JsonObject>();
  JsonArray h_cut = health["cut"].to<JsonArray>();

  for (int i = 0; i < 4; i++) {
    h_cut.add(sysHealth.scale_disconnected[i]);
  }
  health["rtc"] = sysHealth.rtc_failure;
  health["sd"]  = sysHealth.sd_failure;

  sendJSON(doc);
}

void ensureServerState() {
  if (!serverStarted && apEnabled) {
    server.begin();
    serverStarted = true;
  }
}

int valOr(const String& s, int def) {
  return s.length() ? s.toInt() : def;
}
float fvalOr(const String& s, float def) {
  return s.length() ? s.toFloat() : def;
}
String svalOr(const String& s, const String& def) {
  return s.length() ? s : def;
}
bool bval(const String& s) {
  return s == "on" || s == "true" || s == "1";
}

float fToCField(const String& s, float fallbackC) {
  if (!s.length()) return fallbackC;
  float f = s.toFloat();
  return (f - 32.0f) * 5.0f / 9.0f;
}

void handleConfigPost() {
  // 1. Capture Old State (Only needed for Doors now)
  bool old_d1 = cfg.door_enabled[0];
  bool old_d2 = cfg.door_enabled[1];

#define SET_PW(key) \
  if (server.arg(#key).length() > 0) { cfg.key = server.arg(#key); }
#define SET_S(key) cfg.key = svalOr(server.arg(#key), cfg.key)
#define SET_I(key) cfg.key = valOr(server.arg(#key), cfg.key)
#define SET_F(key) cfg.key = fvalOr(server.arg(#key), cfg.key)
#define SET_B(key) cfg.key = bval(server.arg(#key))

  // Only update connection string if user provided a real value (not the masked placeholder)
  if (server.hasArg("azure_cs")) {
    String cs = server.arg("azure_cs");
    if (cs.length() > 0 && cs.indexOf("****") == -1) {
      cfg.azure_connection_string = cs;
    }
  }
  cfg.azure_enable = bval(server.arg("azure_en"));

  SET_S(device_name);
  SET_F(gps_lat);
  SET_F(gps_lon);
  SET_PW(wifi_pass);
  SET_S(wifi_ssid);

  cfg.internet_enabled = bval(server.arg("net_en"));
  SET_I(log_interval_sec);

  // [NEW] Parse Sleep Duration from UI (Seconds) -> Config (Milliseconds)
  if (server.arg("sleep_sec").length() > 0) {
    float s = server.arg("sleep_sec").toFloat();
    if (s < 1.0) s = 1.0;  // Prevent 0 or negative
    cfg.sleep_duration_ms = (int)(s * 1000);
  }

  cfg.scale_enabled[0] = bval(server.arg("s1_en"));
  cfg.scale_enabled[1] = bval(server.arg("s2_en"));
  cfg.scale_enabled[2] = bval(server.arg("s3_en"));
  cfg.scale_enabled[3] = bval(server.arg("s4_en"));

  cfg.door_enabled[0] = bval(server.arg("d1_en"));
  cfg.door_enabled[1] = bval(server.arg("d2_en"));

  SET_S(scale_units);
  SET_B(ds18_enabled);

  esp_task_wdt_reset();

  cfg.serial_enabled = bval(server.arg("serial_en"));
  SET_B(plugged_in_mode);

  applySerialState();

  if (!saveConfig()) {
    // Do NOT reboot — rebooting would discard the in-memory settings too.
    // The old config file is untouched (atomic save), so nothing was lost.
    logEvent("CONFIG_ERR", "Config save failed (SD?)");
    sendHTML(F("<html><head><meta http-equiv='refresh' content='8;url=/'></head><body><h1>SAVE FAILED</h1><p>Could not write to SD card. Check the card and try again. Settings are active in memory but will be lost on reboot.</p></body></html>"));
    return;
  }

  sendHTML(F("<html><head><meta http-equiv='refresh' content='5;url=/'></head><body><h1>Saved! Rebooting...</h1><p>Redirecting in 5s...</p></body></html>"));

  delay(1000);
  ESP.restart();
}


void handleConfigGet() {
  JsonDocument d;

  d["device_name"] = cfg.device_name;
  d["net_en"] = cfg.internet_enabled;
  d["gps_lat"] = cfg.gps_lat;
  d["gps_lon"] = cfg.gps_lon;
  d["wifi_ssid"] = cfg.wifi_ssid;
  d["log_interval_sec"] = cfg.log_interval_sec;

  // [NEW] Send current Sleep Duration (Converted to Seconds for UI)
  d["sleep_sec"] = cfg.sleep_duration_ms / 1000.0;

  d["s1_en"] = cfg.scale_enabled[0];
  d["s2_en"] = cfg.scale_enabled[1];
  d["s3_en"] = cfg.scale_enabled[2];
  d["s4_en"] = cfg.scale_enabled[3];

  d["d1_en"] = cfg.door_enabled[0];
  d["d2_en"] = cfg.door_enabled[1];

  d["scale_units"] = cfg.scale_units;
  d["ds18_enabled"] = cfg.ds18_enabled;

  d["serial_en"] = cfg.serial_enabled;
  d["plugged_in_mode"] = cfg.plugged_in_mode;

  d["logging_enabled"] = cfg.logging_enabled;

  // Mask the SharedAccessKey in the GET response to avoid exposing credentials
  if (cfg.azure_connection_string.length() > 0) {
    int keyStart = cfg.azure_connection_string.indexOf("SharedAccessKey=");
    if (keyStart >= 0) {
      d["azure_cs"] = cfg.azure_connection_string.substring(0, keyStart + 16) + "****";
    } else {
      d["azure_cs"] = cfg.azure_connection_string;
    }
  } else {
    d["azure_cs"] = "";
  }
  d["azure_en"] = cfg.azure_enable;
  sendJSON(d);
}


void handleTare() {
  // Check if already busy
  if (isCalibrating || triggerTareAll) {
    server.send(409, "application/json", "{\"err\":\"busy\"}");
    return;
  }

  // 1. Check if we are targeting one scale or all
  int idx = -1;
  if (server.hasArg("idx")) {
    idx = server.arg("idx").toInt();
  }

  // 2. Set the Flags for the Main Loop
  // Set index BEFORE the flag to avoid race condition on dual-core ESP32
  triggerTareIndex = idx;
  __asm__ __volatile__("" ::: "memory");  // compiler memory barrier
  triggerTareAll = true;  // This acts as the "Start Button" for the loop

  // 3. Reply Instantly! (This fixes the TypeError)
  server.send(200, "text/plain", "Command Received. Taring started in background...");
}

void handleCalibrate() {
  if (isCalibrating) {
    server.send(409, "application/json", "{\"err\":\"busy\"}");
    return;
  }
  isCalibrating = true;  // STOP LOGGING
  float known = server.arg("known").toFloat();
  int idx = server.arg("idx").toInt();
  if (known <= 0 || idx < 0 || idx >= 4) {
    isCalibrating = false;
    server.send(400, "application/json", "{\"err\":\"invalid\"}");
    return;
  }
  // Ensure scale hardware is initialized (may have been skipped if uncalibrated)
  {
    int dout[] = { SCALE_1_DOUT, SCALE_2_DOUT, SCALE_3_DOUT, SCALE_4_DOUT };
    int sck[]  = { SCALE_1_SCK, SCALE_2_SCK, SCALE_3_SCK, SCALE_4_SCK };
    scales[idx].begin(dout[idx], sck[idx]);
  }
  scales[idx].power_up();
  esp_task_wdt_reset();

  // Wait for HX711 wake (needs ~400ms after power_down)
  bool ready = false;
  uint32_t startWait = millis();
  while (millis() - startWait < 600) {
    if (scales[idx].is_ready()) {
      ready = true;
      break;
    }
    esp_task_wdt_reset();
    delay(10);
  }
  if (!ready) {
    scales[idx].power_down();
    isCalibrating = false;
    server.send(503, "application/json", "{\"err\":\"scale not ready\"}");
    return;
  }

  // Discard first 2 settling readings (HX711 is noisy after wake)
  for (int k = 0; k < 2; k++) {
    if (scales[idx].wait_ready_timeout(200)) {
      scales[idx].read();
    }
    esp_task_wdt_reset();
  }

  // Collect offset-subtracted readings for trimmed mean.
  // get_value(1) = read() - offset, so cal factor is correct whether or not tare was done.
  long readings[10];
  int successCount = 0;
  unsigned long cycleStart = millis();
  for (int i = 0; i < 10; i++) {
    if (millis() - cycleStart > 3000) break;
    esp_task_wdt_reset();
    if (apEnabled) handleNetwork();
    if (scales[idx].wait_ready_timeout(200)) {
      long r = scales[idx].get_value(1);
      if (abs(r) < 2000000) {  // Reject ADC spikes
        readings[successCount++] = r;
      }
    }
  }
  scales[idx].power_down();

  if (successCount < 5) {
    isCalibrating = false;
    server.send(503, "application/json", "{\"err\":\"not enough valid readings (" + String(successCount) + "/5)\"}");
    return;
  }

  // Sort for trimmed mean
  for (int i = 0; i < successCount - 1; i++) {
    for (int j = 0; j < successCount - 1 - i; j++) {
      if (readings[j] > readings[j + 1]) {
        long temp = readings[j];
        readings[j] = readings[j + 1];
        readings[j + 1] = temp;
      }
    }
  }
  int trim = successCount / 3;
  long sum = 0;
  int count = 0;
  for (int i = trim; i < successCount - trim; i++) { sum += readings[i]; count++; }
  long reading = (count > 0) ? (sum / count) : 0;

  // Guard: reject near-zero readings (nothing on scale or disconnected)
  if (abs(reading) < 1000) {
    isCalibrating = false;
    server.send(400, "application/json", "{\"err\":\"reading too low — is the known weight on the scale?\"}");
    return;
  }

  float cal = (float)reading / known;

  // Guard: reject zero/degenerate calibration factors
  if (cal == 0.0f || !isfinite(cal)) {
    isCalibrating = false;
    server.send(500, "application/json", "{\"err\":\"calibration factor invalid\"}");
    return;
  }

  cfg.hx711_cals[idx] = cal;
  scales[idx].set_scale(cal);
  saveConfig();

  // Snap display to the known weight immediately instead of waiting for EMA to converge
  cur_mass[idx] = known;
  current_weights[idx] = known;

  isCalibrating = false;  // RESUME LOGGING
  server.send(200, "text/plain", "Calibration OK (" + String(successCount) + " samples, factor=" + String(cal, 2) + ")");
}

void handleLogsList() {
  JsonDocument d;
  JsonArray a = d["files"].to<JsonArray>();
  File r = SD.open(LOG_DIR);
  if (r) {
    File e;
    while ((e = r.openNextFile())) {
      if (!e.isDirectory()) a.add(String(e.name()));
      e.close();
    }
    r.close();
  }
  sendJSON(d);
}

void handleDownload() {
  String f = server.arg("f");
  // Sanitize: strip path separators to prevent directory traversal
  // Only allow filenames within the logs directory
  int lastSlash = f.lastIndexOf('/');
  if (lastSlash >= 0) f = f.substring(lastSlash + 1);
  int lastBackslash = f.lastIndexOf('\\');
  if (lastBackslash >= 0) f = f.substring(lastBackslash + 1);
  if (f.indexOf("..") >= 0 || f.length() == 0) {
    server.send(400, "text/plain", "Invalid filename");
    return;
  }
  f = String(LOG_DIR) + "/" + f;
  if (!SD.exists(f)) {
    server.send(404, "text/plain", "Not found");
    return;
  }
  File file = SD.open(f, FILE_READ);
  if (!file) {
    server.send(500, "text/plain", "Open failed");
    return;
  }
  // Extract just the filename (strip path) for Content-Disposition
  String basename = f;
  int slashPos = basename.lastIndexOf('/');
  if (slashPos >= 0) basename = basename.substring(slashPos + 1);
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + basename + "\"");
  server.streamFile(file, "text/csv");
  file.close();
}

void handleToggleLogging() {
  cfg.logging_enabled = !cfg.logging_enabled;
  saveConfig();
  sendJSONOk();
}
void handleFactoryReset() {
  // Wipe old config (may have stale/extra fields from older firmware)
  if (SD.exists(CONFIG_PATH)) SD.remove(CONFIG_PATH);
  // Reset in-memory config to struct defaults and write a clean file
  cfg = Config{};
  saveConfig();
  sendJSONOk();
  delay(500);
  ESP.restart();
}

void handleSetTime() {
  // Fix: Check for 'time' (Manual) OR 'epoch' (Phone Browser)
  String tStr = "";
  if (server.hasArg("time")) tStr = server.arg("time");
  else if (server.hasArg("epoch")) tStr = server.arg("epoch");

  if (tStr.length() > 0) {
    time_t t = tStr.toInt();
    // Basic sanity check (Must be after year 2001)
    if (t > MIN_VALID_EPOCH) {
      setRTCFromEpoch(t);  // Guards with rtc_ok internally
      // Also set ESP32 system clock so time(NULL) is correct immediately
      struct timeval tv = { .tv_sec = t, .tv_usec = 0 };
      settimeofday(&tv, NULL);
      Serial.println("✓ Time Synced from Phone/Browser: " + String(t));
    }
  }
  sendJSONOk();
}

void handleStartAP() {
  apEnabled = true;
  applyNetMode();
  sendJSONOk();
}
void handleStopAP() {
  // 1. Update State
  apEnabled = false;
  cfg.ap_mode_persistent = false;  // Ensure it stays off next boot
  saveConfig();

  // 2. Send Response
  sendJSONOk();

  // 3. CRITICAL DELAY: Allow WiFi buffer to send the "OK" packet
  // and SD card to finish internal operations.
  unsigned long start = millis();
  while (millis() - start < 500) {
    server.handleClient();  // Keep pumping the server
    delay(10);
  }

  // 4. Kill Network
  server.stop();
  serverStarted = false;
  dnsServer.stop();
  WiFi.mode(WIFI_OFF);
  apMode = false;

  Serial.println("[Web] AP Stopped via Dashboard. Saved to Config.");
}

// ---------- /debug – Detailed system diagnostics ----------
void handleDebug() {
  JsonDocument doc;

  // Timing
  doc["uptime_ms"] = millis();
  doc["reset_reason"] = getResetReason();
  doc["fw"] = FW_VERSION;
  doc["now"] = isoTs();
  doc["ntp_fail_count"] = ntpFailCount;

  // Memory
  doc["heap_free"] = ESP.getFreeHeap();
  doc["heap_min"] = ESP.getMinFreeHeap();
  doc["cpu_mhz"] = getCpuFrequencyMhz();

  // WiFi
  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["connected"] = wifiConnected;
  wifi["rssi"] = WiFi.RSSI();
  wifi["ip"] = WiFi.localIP().toString();
  wifi["mac"] = WiFi.macAddress();
  wifi["ap_mode"] = apMode;
  wifi["ap_enabled"] = apEnabled;

  // Battery
  JsonObject batt = doc["batt"].to<JsonObject>();
  batt["voltage"] = cur_battV;
  batt["pct"] = cur_battPct;
  batt["sensor_type"] = batt_sensor_type;

  // SD Card
  JsonObject sd = doc["sd"].to<JsonObject>();
  bool sdOk = (SD.cardType() != CARD_NONE);
  sd["ok"] = sdOk;
  if (sdOk) {
    const char* types[] = {"NONE", "MMC", "SD", "SDHC", "UNKNOWN"};
    int t = SD.cardType();
    sd["type"] = (t >= 0 && t <= 3) ? types[t] : types[4];
    sd["size_mb"] = (uint32_t)(SD.cardSize() / (1024 * 1024));
  }

  // RTC
  JsonObject rtc = doc["rtc"].to<JsonObject>();
  rtc["ok"] = rtc_ok;
  rtc["is_pcf"] = rtc_is_pcf;

  // Health (all flags)
  JsonObject health = doc["health"].to<JsonObject>();
  health["rtc_failure"] = sysHealth.rtc_failure;
  health["ntp_failure"] = sysHealth.ntp_failure;
  health["time_critical"] = sysHealth.time_critical;
  health["wifi_dropout"] = sysHealth.wifi_dropout;
  JsonArray scaleDis = health["scale_disconnected"].to<JsonArray>();
  for (int i = 0; i < 4; i++) scaleDis.add(sysHealth.scale_disconnected[i]);

  // Config summary
  JsonObject conf = doc["config"].to<JsonObject>();
  conf["log_interval_sec"] = cfg.log_interval_sec;
  conf["sleep_ms"] = cfg.sleep_duration_ms;
  conf["internet"] = cfg.internet_enabled;
  conf["azure"] = cfg.azure_enable;
  conf["serial"] = cfg.serial_enabled;
  conf["logging"] = cfg.logging_enabled;
  conf["ds18"] = cfg.ds18_enabled;
  JsonArray scEn = conf["scales"].to<JsonArray>();
  for (int i = 0; i < 4; i++) scEn.add(cfg.scale_enabled[i]);
  JsonArray dEn = conf["doors"].to<JsonArray>();
  for (int i = 0; i < 2; i++) dEn.add(cfg.door_enabled[i]);

  sendJSON(doc);
}

// ---------- /selftest – Quick pass/fail sensor check ----------
void handleSelfTest() {
  JsonDocument doc;
  doc["timestamp"] = isoTs();
  JsonArray tests = doc["tests"].to<JsonArray>();
  int passCount = 0;
  int failCount = 0;

  // Helper lambda-style macro
  #define TEST(name, pass, detail) { \
    JsonObject t = tests.add<JsonObject>(); \
    t["name"] = name; \
    t["pass"] = (pass); \
    t["detail"] = detail; \
    if (pass) passCount++; else failCount++; \
  }

  // 1. SD Card
  {
    bool ok = (SD.cardType() != CARD_NONE);
    String det = ok ? ("Mounted, " + String((uint32_t)(SD.cardSize() / (1024 * 1024))) + " MB") : "Not detected";
    TEST("SD Card", ok, det);
  }

  // 2. RTC
  {
    String det = rtc_ok ? ("PCF8523, " + isoTs()) : "Not responding";
    TEST("RTC", rtc_ok, det);
  }

  // 4. DS18B20
  {
    if (!cfg.ds18_enabled) {
      TEST("DS18B20", true, "Disabled by config");
    } else {
      bool ok = ds18_ok && !isnan(ds18C_last);
      String det = ok ? (String(ds18C_last, 1) + " C") : (ds18_ok ? "No valid reading" : "Not detected");
      TEST("DS18B20", ok, det);
    }
  }

  // 5. Scales (one test per enabled scale)
  for (int i = 0; i < 4; i++) {
    String label = "Scale " + String(i + 1);
    if (!cfg.scale_enabled[i]) {
      TEST(label, true, "Disabled");
    } else {
      bool ok = !sysHealth.scale_disconnected[i] && !isnan(cur_mass[i]);
      String det = ok ? (String(cur_mass[i], 1) + " " + cfg.scale_units) : "Disconnected or error";
      TEST(label, ok, det);
    }
  }

  // 6. Battery
  {
    bool ok = (batt_sensor_type > 0 && batt_sensor_type <= 2 && cur_battV > 2.0);
    const char* sensorNames[] = {"None", "MAX17048", "LC709203F"};
    int safeIdx = (batt_sensor_type >= 0 && batt_sensor_type <= 2) ? batt_sensor_type : 0;
    String det = ok
      ? (String(sensorNames[safeIdx]) + ", " + String(cur_battV, 2) + "V " + String(cur_battPct, 0) + "%")
      : "No battery sensor detected";
    TEST("Battery", ok, det);
  }

  // 7. WiFi
  {
    bool ok = wifiConnected;
    String det = ok ? ("Connected, " + String(WiFi.RSSI()) + " dBm") : "Not connected";
    TEST("WiFi", ok, det);
  }

  #undef TEST

  doc["pass_count"] = passCount;
  doc["fail_count"] = failCount;
  doc["all_pass"] = (failCount == 0);

  sendJSON(doc);
}

// ============================================================
//  Individual Functional Test Endpoints (/test/*)
// ============================================================

// /test/sd – Write a temp file, read it back, verify, delete
void handleTestSD() {
  JsonDocument doc;
  doc["test"] = "sd";

  bool mounted = (SD.cardType() != CARD_NONE);
  if (!mounted) {
    doc["pass"] = false;
    doc["detail"] = "SD card not mounted";
    sendJSON(doc);
    return;
  }

  const char* testPath = "/_test_probe.tmp";
  const char* testData = "MicroPantry-SD-OK";

  // Write
  File fw = SD.open(testPath, FILE_WRITE);
  if (!fw) {
    doc["pass"] = false;
    doc["detail"] = "Failed to open file for writing";
    sendJSON(doc);
    return;
  }
  fw.print(testData);
  fw.close();

  // Read back
  File fr = SD.open(testPath, FILE_READ);
  if (!fr) {
    SD.remove(testPath);
    doc["pass"] = false;
    doc["detail"] = "Failed to open file for reading";
    sendJSON(doc);
    return;
  }
  String readBack = fr.readString();
  fr.close();

  // Cleanup
  SD.remove(testPath);

  bool match = (readBack == testData);
  doc["pass"] = match;
  doc["detail"] = match ? "Write/read/delete cycle OK" : ("Mismatch: wrote '" + String(testData) + "', read '" + readBack + "'");
  sendJSON(doc);
}

// /test/rtc – Read time, validate sanity, check drift
void handleTestRTC() {
  JsonDocument doc;
  doc["test"] = "rtc";

  if (!rtc_ok || !rtc_is_pcf) {
    doc["pass"] = false;
    doc["detail"] = "RTC not initialized";
    sendJSON(doc);
    return;
  }

  DateTime now = rtc_pcf.now();
  doc["year"] = now.year();
  doc["month"] = now.month();
  doc["day"] = now.day();
  doc["hour"] = now.hour();
  doc["minute"] = now.minute();
  doc["second"] = now.second();
  doc["iso"] = isoTs();

  bool yearOk = (now.year() >= MIN_VALID_YEAR && now.year() <= 2099);
  bool monthOk = (now.month() >= 1 && now.month() <= 12);
  bool dayOk = (now.day() >= 1 && now.day() <= 31);

  // Check against system time if NTP is synced
  time_t sysTime = time(NULL);
  bool ntpSynced = (sysTime > MIN_VALID_EPOCH);
  int drift = 0;
  if (ntpSynced) {
    drift = abs((int)(now.unixtime() - sysTime));
    doc["drift_sec"] = drift;
    doc["ntp_synced"] = true;
  } else {
    doc["ntp_synced"] = false;
  }

  bool pass = yearOk && monthOk && dayOk;
  if (ntpSynced && drift > 60) pass = false;

  doc["pass"] = pass;
  String detail = yearOk ? "Time valid" : "Year out of range";
  if (ntpSynced) detail += ", drift=" + String(drift) + "s";
  doc["detail"] = detail;
  sendJSON(doc);
}

// /test/door – Read physical pin states + ISR flags
void handleTestDoor() {
  JsonDocument doc;
  doc["test"] = "door";
  JsonArray doors = doc["doors"].to<JsonArray>();

  int pins[] = { PIN_DOOR_1, PIN_DOOR_2 };
  volatile bool* evts[] = { &door1_evt, &door2_evt };
  bool* states[] = { &cur_door_open[0], &cur_door_open[1] };

  bool allOk = true;
  for (int i = 0; i < 2; i++) {
    JsonObject d = doors.add<JsonObject>();
    d["door"] = i + 1;
    d["enabled"] = cfg.door_enabled[i];
    d["pin"] = pins[i];
    d["pin_state"] = digitalRead(pins[i]) == HIGH ? "HIGH" : "LOW";
    d["tracked_state"] = *states[i] ? "OPEN" : "CLOSED";
    d["pending_isr"] = *evts[i];
    d["pass"] = true;  // Default pass; overridden below for enabled doors
    if (cfg.door_enabled[i]) {
      // Verify pin reads consistently (3 reads, 1ms apart)
      int reads[3];
      for (int r = 0; r < 3; r++) {
        reads[r] = digitalRead(pins[i]);
        delay(1);
      }
      bool stable = (reads[0] == reads[1] && reads[1] == reads[2]);
      d["signal_stable"] = stable;
      if (!stable) allOk = false;
      d["pass"] = stable;
    }
  }

  doc["pass"] = allOk;
  doc["detail"] = allOk ? "All door pins stable" : "Unstable signal detected (check wiring)";
  sendJSON(doc);
}

// /test/scale – Wake scale, take raw reading, verify ?idx=0-3
void handleTestScale() {
  JsonDocument doc;
  doc["test"] = "scale";

  int idx = 0;
  if (server.hasArg("idx")) idx = server.arg("idx").toInt();

  if (idx < 0 || idx >= 4) {
    doc["pass"] = false;
    doc["detail"] = "Invalid index. Use ?idx=0 through ?idx=3";
    sendJSON(doc);
    return;
  }

  doc["scale"] = idx + 1;

  if (!cfg.scale_enabled[idx]) {
    doc["pass"] = true;
    doc["detail"] = "Disabled by config";
    sendJSON(doc);
    return;
  }

  if (isCalibrating || triggerTareAll) {
    doc["pass"] = false;
    doc["detail"] = "Busy (calibration or tare in progress)";
    sendJSON(doc);
    return;
  }

  // Wake + read
  scales[idx].power_up();
  delay(20);
  esp_task_wdt_reset();

  bool ready = false;
  uint32_t t0 = millis();
  while (millis() - t0 < 600) {
    if (scales[idx].is_ready()) { ready = true; break; }
    delay(10);
    esp_task_wdt_reset();
  }

  if (!ready) {
    scales[idx].power_down();
    doc["pass"] = false;
    doc["detail"] = "HX711 not ready after 600ms";
    sendJSON(doc);
    return;
  }

  // Take 3 raw readings
  long readings[3];
  float units[3];
  bool hasCalibration = !isnan(cfg.hx711_cals[idx]) && cfg.hx711_cals[idx] != 0.0f;
  for (int i = 0; i < 3; i++) {
    if (scales[idx].wait_ready_timeout(200)) {
      readings[i] = scales[idx].read();
      units[i] = hasCalibration ? (readings[i] - cfg.hx711_offsets[idx]) / cfg.hx711_cals[idx] : 0.0f;
    } else {
      readings[i] = 0;
      units[i] = 0;
    }
    esp_task_wdt_reset();
  }

  scales[idx].power_down();

  // Check for disconnected (wild values)
  bool disconnected = (abs(readings[0]) > 2000000 || abs(readings[1]) > 2000000);

  // Check stability (readings within 5% of each other)
  float spread = abs(units[2] - units[0]);
  float avg = (units[0] + units[1] + units[2]) / 3.0;
  bool stable = (avg == 0) || (spread / abs(avg) < 0.05) || (spread < 0.1);

  JsonArray rawArr = doc["raw_readings"].to<JsonArray>();
  for (int i = 0; i < 3; i++) rawArr.add(readings[i]);
  JsonArray unitArr = doc["unit_readings"].to<JsonArray>();
  for (int i = 0; i < 3; i++) unitArr.add(units[i]);
  doc["cal_factor"] = cfg.hx711_cals[idx];
  doc["offset"] = cfg.hx711_offsets[idx];
  doc["units"] = cfg.scale_units;
  doc["stable"] = stable;

  bool pass = !disconnected && ready;
  doc["pass"] = pass;
  doc["detail"] = disconnected ? "Disconnected (wild ADC values)" :
                  (!stable ? ("Readings unstable, spread=" + String(spread, 2)) :
                  ("OK, avg=" + String(avg, 2) + " " + cfg.scale_units));
  sendJSON(doc);
}

// /test/config – Load config from SD, compare with in-memory
void handleTestConfig() {
  JsonDocument doc;
  doc["test"] = "config";

  bool sdOk = (SD.cardType() != CARD_NONE);
  if (!sdOk) {
    doc["pass"] = false;
    doc["detail"] = "SD card not mounted";
    sendJSON(doc);
    return;
  }

  bool fileExists = SD.exists(CONFIG_PATH);
  doc["file_exists"] = fileExists;
  if (!fileExists) {
    doc["pass"] = false;
    doc["detail"] = "Config file not found on SD";
    sendJSON(doc);
    return;
  }

  // Read the file and parse
  File f = SD.open(CONFIG_PATH, FILE_READ);
  if (!f) {
    doc["pass"] = false;
    doc["detail"] = "Failed to open config file";
    sendJSON(doc);
    return;
  }
  JsonDocument stored;
  DeserializationError err = deserializeJson(stored, f);
  f.close();

  if (err) {
    doc["pass"] = false;
    doc["detail"] = "JSON parse error: " + String(err.c_str());
    sendJSON(doc);
    return;
  }

  // Compare key fields
  JsonArray diffs = doc["diffs"].to<JsonArray>();
  int diffCount = 0;

  #define CMP_S(key, mem) { \
    String sv = stored[key] | ""; \
    if (sv != mem) { JsonObject d = diffs.add<JsonObject>(); d["field"] = key; d["disk"] = sv; d["mem"] = mem; diffCount++; } \
  }
  #define CMP_I(key, mem) { \
    int sv = stored[key] | 0; \
    if (sv != mem) { JsonObject d = diffs.add<JsonObject>(); d["field"] = key; d["disk"] = sv; d["mem"] = mem; diffCount++; } \
  }
  #define CMP_B(key, mem) { \
    bool sv = stored[key] | false; \
    if (sv != mem) { JsonObject d = diffs.add<JsonObject>(); d["field"] = key; d["disk"] = sv; d["mem"] = mem; diffCount++; } \
  }

  CMP_S("device_name", cfg.device_name);
  CMP_S("wifi_ssid", cfg.wifi_ssid);
  CMP_B("net_en", cfg.internet_enabled);
  CMP_I("log_interval_sec", cfg.log_interval_sec);
  CMP_I("sleep_ms", cfg.sleep_duration_ms);
  CMP_B("logging_enabled", cfg.logging_enabled);
  CMP_B("serial_en", cfg.serial_enabled);
  CMP_B("ds18_enabled", cfg.ds18_enabled);
  CMP_B("azure_en", cfg.azure_enable);

  #undef CMP_S
  #undef CMP_I
  #undef CMP_B

  doc["diff_count"] = diffCount;
  doc["pass"] = (diffCount == 0);
  doc["detail"] = (diffCount == 0) ? "Disk config matches memory" : (String(diffCount) + " field(s) differ");
  sendJSON(doc);
}

// /test/wifi – Check connectivity, attempt DNS resolve
void handleTestWifi() {
  JsonDocument doc;
  doc["test"] = "wifi";

  doc["wifi_mode"] = (int)WiFi.getMode();
  doc["ap_mode"] = apMode;
  doc["ap_enabled"] = apEnabled;
  doc["sta_connected"] = wifiConnected;

  if (wifiConnected) {
    doc["rssi"] = WiFi.RSSI();
    doc["ip"] = WiFi.localIP().toString();
    doc["ssid"] = WiFi.SSID();

    // DNS resolve test
    IPAddress resolved;
    bool dnsOk = WiFi.hostByName("pool.ntp.org", resolved);
    doc["dns_resolve"] = dnsOk;
    if (dnsOk) doc["dns_result"] = resolved.toString();

    doc["pass"] = true;
    doc["detail"] = "Connected, RSSI=" + String(WiFi.RSSI()) + "dBm" + (dnsOk ? ", DNS OK" : ", DNS failed");
  } else {
    doc["pass"] = false;
    doc["detail"] = apEnabled ? "AP mode active but no STA connection" : "WiFi is off (offline/burst mode)";
  }

  sendJSON(doc);
}

void connectWiFiTry(const String& ssid, const String& pass, uint32_t ms) {
  WiFi.begin(ssid.c_str(), pass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < ms) {
    delay(200);
    esp_task_wdt_reset();
  }
}

const char* apPassOrNull() {
  return "pantry123";
}

void applyNetMode() {
  // 1. BURST MODE (Radio OFF)
  if (!apEnabled) {
    setCpuFrequencyMhz(80);  // Throttle CPU to save battery
    WiFi.disconnect(true);  // Disconnect from router
    WiFi.mode(WIFI_OFF);    // Turn off Radio completely

    Serial.println("[Pwr] Burst Mode: WiFi OFF, CPU 80MHz. Waiting for timer/event...");
    return;
  }

  // 2. CONFIG MODE (High Power / AP)
  setCpuFrequencyMhz(240);  // Full speed for responsive UI & fast TLS
  WiFi.setSleep(false);  // Force radio ON for stable AP performance

  String apName = cfg.device_name + "-" + String((uint32_t)ESP.getEfuseMac(), HEX).substring(6);
  WiFi.mode(WIFI_AP_STA);  // Dual Mode
  WiFi.softAP(apName.c_str(), apPassOrNull());

  delay(100);
  dnsServer.start(53, "*", WiFi.softAPIP());
  apMode = true;

  // Start web server BEFORE WiFi attempt so AP portal is responsive immediately
  ensureServerState();

  // Attempt to connect to home wifi too (for updates/time)
  // Use shorter timeout (5s) and service AP clients during the wait
  if (cfg.internet_enabled && cfg.wifi_ssid.length() > 0) {
    WiFi.begin(cfg.wifi_ssid.c_str(), cfg.wifi_pass.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 5000) {
      handleNetwork();  // Keep AP portal responsive while waiting
      esp_task_wdt_reset();
      delay(50);
    }
  }

  if (wifiConnected) {
    if (MDNS.begin(cfg.device_name.c_str())) {
      MDNS.addService("http", "tcp", 80);
    }
    syncTimeNTP();
    logEvent("WIFI", "Connected to " + cfg.wifi_ssid);
  }
}

void initWebServer() {
  server.on("/", handleRoot);
  server.on("/status", handleStatus);
  server.on("/config", HTTP_GET, handleConfigGet);
  server.on("/config", HTTP_POST, handleConfigPost);
  server.on("/toggle_logging", HTTP_POST, handleToggleLogging);
  server.on("/tare", HTTP_POST, handleTare);
  server.on("/calibrate", HTTP_POST, handleCalibrate);
  server.on("/logs", handleLogsList);
  server.on("/download", handleDownload);
  server.on("/set_time", HTTP_POST, handleSetTime);
  server.on("/factory_reset", HTTP_POST, handleFactoryReset);
  server.on("/start_ap", HTTP_POST, handleStartAP);
  server.on("/stop_ap", HTTP_POST, handleStopAP);
  server.on("/debug", handleDebug);
  server.on("/selftest", handleSelfTest);
  server.on("/test/sd", handleTestSD);
  server.on("/test/rtc", handleTestRTC);
  server.on("/test/door", handleTestDoor);
  server.on("/test/scale", handleTestScale);
  server.on("/test/config", handleTestConfig);
  server.on("/test/wifi", handleTestWifi);
  server.onNotFound(handleRoot);
  // ensureServerState();
}

void handleNetwork() {
  if (apEnabled) {
    if (apMode) dnsServer.processNextRequest();
    server.handleClient();
  }
}

#endif