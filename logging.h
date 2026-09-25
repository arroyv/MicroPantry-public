#ifndef LOGGING_H
#define LOGGING_H

#include "globals.h"
#include <ArduinoJson.h>

// ---------- CSV Logging ----------
String logPath() {
  // 1. Use RTC if available (most reliable)
  if (rtc_ok) {
    DateTime now = rtc_pcf.now();
    return String(LOG_DIR) + "/" + String(now.year()) + two(now.month()) + two(now.day()) + ".csv";
  }
  // 2. Fall back to system time (NTP) if RTC is down
  time_t sysTime = time(NULL);
  if (sysTime > MIN_VALID_EPOCH) {
    struct tm* t = gmtime(&sysTime);
    char buf[16];
    snprintf(buf, sizeof(buf), "%04d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
    return String(LOG_DIR) + "/" + String(buf) + ".csv";
  }
  // 3. TOTAL FAILURE FALLBACK: Use a generic "Emergency" file
  return String(LOG_DIR) + "/emergency_no_time.csv";
}

void ensureHeader(File& f) {
  // Column names match the Azure JSON telemetry fields
  f.println(F("ts,ds18C,mass1,mass2,mass3,mass4,s1_err,s2_err,s3_err,s4_err,battV,battPct,rssi,mem,doorMask,ntpErr,pre1,pre2,pre3,pre4,delta1,delta2,delta3,delta4,anchor_age,drift_mask"));
}

void writeLog() {
  if (!ensureSD()) return;
  String p = logPath();

  if (!SD.exists(p)) {
    File f = SD.open(p, FILE_WRITE);
    if (f) {
      ensureHeader(f);
      f.close();
    } else {
      sysHealth.sd_failure = true;  // triggers re-init on next ensureSD()
      return;
    }
  }

  File f = SD.open(p, FILE_APPEND);
  if (!f) {
    sysHealth.sd_failure = true;
    return;
  }
  {
    // 1. Timestamp
    f.print(isoTs());
    f.print(',');

    // 2. Product Temp
    f.print(isnan(cur_ds18C) ? 0.0 : cur_ds18C, 2);
    f.print(',');

    // 5. Scales (Weights)
    for (int i = 0; i < 4; i++) {
      f.print(isnan(cur_mass[i]) ? 0.0 : cur_mass[i], 2);
      f.print(',');
    }

    // 6. Scale Errors (Disconnects)
    for (int i = 0; i < 4; i++) {
      f.print(sysHealth.scale_disconnected[i] ? 1 : 0);
      f.print(',');
    }

    // 8. System Stats
    f.print(cur_battV, 2);
    f.print(',');
    f.print(cur_battPct, 0);
    f.print(',');
    f.print(WiFi.RSSI());
    f.print(',');
    f.print(ESP.getFreeHeap());
    f.print(',');

    // 9. Door Mask (0=Closed, 1=Door1, 2=Door2, 3=Both)
    int doorMask = (cur_door_open[0] ? 1 : 0) + (cur_door_open[1] ? 2 : 0);
    f.print(doorMask);
    f.print(',');

    // 10. NTP Error Flag
    f.print(sysHealth.ntp_failure ? 1 : 0);
    f.print(',');

    // 11. Pre-door snapshots (0 if not available)
    for (int i = 0; i < 4; i++) {
      f.print((has_pending_delta && !isnan(pre_mass_pending[i])) ? pre_mass_pending[i] : 0.0f, 2);
      f.print(',');
    }

    // 12. Deltas (0 if not available)
    for (int i = 0; i < 4; i++) {
      f.print((has_pending_delta && !isnan(delta_mass_pending[i])) ? delta_mass_pending[i] : 0.0f, 2);
      f.print(',');
    }

    // 13. Anchor age (seconds since last confirmed door cycle; -1 = clock unsynced)
    f.print(anchorAgeSec());
    f.print(',');

    // 14. Drift mask (bitmask: bit0=S1, bit1=S2, bit2=S3, bit3=S4)
    int driftMask = 0;
    for (int i = 0; i < 4; i++) if (drift_alert[i]) driftMask |= (1 << i);
    // A zero-byte write means the card died mid-file (open can succeed from
    // FatFs cache even with no card) — flag it so ensureSD() re-inits.
    if (f.println(driftMask) == 0) sysHealth.sd_failure = true;

    f.close();

    // Console Output
    String scaleStr = String(cur_mass[0], 1) + "/" + String(cur_mass[1], 1) + "/" + String(cur_mass[2], 1) + "/" + String(cur_mass[3], 1);
    Serial.printf("Logged: %s,%s\n", isoTs().c_str(), scaleStr.c_str());
  }
}

void logEvent(const String& eventType, const String& details) {
  if (!ensureSD()) return;
  String p = "/events.log";
  File f = SD.open(p, FILE_APPEND);
  if (f) {
    f.print(isoTs());
    f.print(',');
    f.print(eventType);
    f.print(',');
    if (f.println(details) == 0) sysHealth.sd_failure = true;
    f.close();
  } else {
    sysHealth.sd_failure = true;
  }
  Serial.println("[EVENT] " + eventType + ": " + details);
}

void pollLogging(uint32_t now) {
  if (isCalibrating) return;
  readBattery();
  if (cfg.logging_enabled) {
    writeLog();
  }
  debugPrintHuman();
}

void debugPrintHuman() {
  if (!cfg.serial_enabled) return;

  Serial.print("[");
  Serial.print(isoTs());
  Serial.print("] ");

  Serial.printf("Food[%.1fC] ", cur_ds18C);

  Serial.print("Mass[");
  for (int i = 0; i < 4; i++) {
    if (sysHealth.scale_disconnected[i]) Serial.print("--");
    else Serial.print(cur_mass[i], 1);
    if (i < 3) Serial.print("/");
  }
  Serial.print("] ");

  Serial.printf("Bat[%.2fV %.0f%%] ", cur_battV, cur_battPct);
  Serial.println();
}

#endif