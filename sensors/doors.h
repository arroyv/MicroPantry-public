#ifndef SENSOR_DOORS_H
#define SENSOR_DOORS_H

#include "../globals.h"

// --- DOOR INTERRUPTS (ISRs) ---
void IRAM_ATTR onDoor1Change() {
  door1_evt = true;
}
void IRAM_ATTR onDoor2Change() {
  door2_evt = true;
}

void initDoors() {
  if (cfg.door_enabled[0]) {
    pinMode(PIN_DOOR_1, INPUT_PULLUP);
    delay(5); // let pullup settle before reading
    cur_door_open[0] = (digitalRead(PIN_DOOR_1) == HIGH);
    attachInterrupt(digitalPinToInterrupt(PIN_DOOR_1), onDoor1Change, CHANGE);
  }
  if (cfg.door_enabled[1]) {
    pinMode(PIN_DOOR_2, INPUT_PULLUP);
    delay(5);
    cur_door_open[1] = (digitalRead(PIN_DOOR_2) == HIGH);
    attachInterrupt(digitalPinToInterrupt(PIN_DOOR_2), onDoor2Change, CHANGE);
  }
}

#endif
