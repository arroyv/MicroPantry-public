#ifndef SENSORS_H
#define SENSORS_H

// WARNING: Sensor .h files contain implementations (not just declarations).
// They must only be included from ONE compilation unit (this file, via .ino).
// Including them from a second .cpp will cause duplicate symbol linker errors.

#include "globals.h"

// --- Individual sensor modules ---
#include "sensors/ds18b20.h"
#include "sensors/hx711.h"
#include "sensors/doors.h"
#include "sensors/battery.h"

// --- Unified init ---
void initSensors() {
  Wire.setClock(100000);
  initDS18();
  initBattery();
  initScale();
  initDoors();
}

// --- Health-only polling (no scale reads — used for periodic wakes) ---
void pollSensorsNoScales(uint32_t now) {
  checkTimeHealth();
  pollDS18(now);
  readBattery();
}

// --- Unified polling ---
void pollSensors(uint32_t now, bool forceRead) {
  checkTimeHealth();

  // Heavy read: DS18 + Scales on interval or when forced
  bool heavyRead = forceRead || (apEnabled
    ? (now - lastSensorTime >= 2000)
    : cfg.plugged_in_mode
      ? (now - lastSensorTime >= 500)
      : (now - lastSensorTime >= (cfg.log_interval_sec * 1000UL)));

  if (heavyRead) {
    lastSensorTime = now;
    esp_task_wdt_reset();
    pollDS18(now);
    pollScales(now);
  }
}

#endif
