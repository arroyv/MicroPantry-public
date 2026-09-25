#ifndef SENSOR_BATTERY_H
#define SENSOR_BATTERY_H

#include "../globals.h"

// --- BATTERY HELPER ---
void readBattery() {
  if (batt_sensor_type == 1) {
    cur_battV = maxlipo.cellVoltage();
    cur_battPct = maxlipo.cellPercent();
  } else if (batt_sensor_type == 2) {
    cur_battV = lc.cellVoltage();
    cur_battPct = lc.cellPercent();
  }
}

void initBattery() {
  if (maxlipo.begin()) {
    batt_sensor_type = 1;
  } else if (lc.begin()) {
    batt_sensor_type = 2;
    lc.setPackSize(LC709203F_APA_500MAH);
  } else {
    batt_sensor_type = 0;
  }
  readBattery();
}

#endif
