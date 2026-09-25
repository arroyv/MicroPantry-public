#ifndef SENSOR_DS18B20_H
#define SENSOR_DS18B20_H

#include "../globals.h"

void initDS18() {
  if (!cfg.ds18_enabled) {
    ds18_ok = false;
    return;
  }
  ds18b20.begin();
  if (ds18b20.getDeviceCount() > 0 && ds18b20.getAddress(ds18_cached_addr, 0)) {
    ds18_ok = true;
    ds18b20.setResolution(ds18_cached_addr, 10);
    ds18b20.setWaitForConversion(false);
    // Prime the conversion pipeline so first pollDS18() reads real data
    ds18b20.requestTemperatures();
  } else {
    ds18_ok = false;
  }
}

void pollDS18(uint32_t now) {
  if (!cfg.ds18_enabled || !ds18_ok) return;

  ds18b20.requestTemperatures();
  float t = ds18b20.getTempC(ds18_cached_addr);
  // Exclude exact error values of 85.0 (Startup Bug) and -127 (Unplugged)
  if (t > -127.0 && t != 85.0 && t < 85.0) {
    cur_ds18C = t;
    ds18C_last = t;
    ds18_fail_count = 0;
  } else {
    cur_ds18C = NAN;
    ds18_fail_count++;
    // After 5 consecutive bad reads, re-scan the bus (sensor may have been swapped)
    if (ds18_fail_count >= 5) {
      Serial.println("⚠ DS18 re-scanning...");
      ds18b20.begin();
      if (ds18b20.getDeviceCount() > 0 && ds18b20.getAddress(ds18_cached_addr, 0)) {
        ds18b20.setResolution(ds18_cached_addr, 10);
        ds18_fail_count = 0;
      } else {
        ds18_ok = false;  // Give up until next reboot
      }
    }
  }
}

#endif
