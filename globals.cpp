#include "globals.h"
#include <Arduino.h>

// Variable Definitions
uint32_t keepAwakeStart = 0;
bool pendingDoorUpload = false;
uint32_t lastDoorUploadTime = 0;
SystemHealth sysHealth = {0}; 
const char* CONFIG_PATH = "/config.json";
const char* LOG_DIR = "/logs";
const char* SENT_DIR = "/sent";
const char* ALERT_DIR = "/alerts";

bool apEnabled = false;
bool rtc_is_pcf = false;
bool rtc_ok = false;
bool ds18_ok = false;
DeviceAddress ds18_addr;
bool isCalibrating = false;
bool apMode = false;
bool serverStarted = false;

const int AP_BUTTON_PIN = PIN_BOOT_BUTTON;  
bool apButtonState = HIGH;    

OneWire oneWire(PIN_ONEWIRE); 
DallasTemperature ds18b20(&oneWire);  
DeviceAddress ds18_cached_addr;
bool ds18_addr_valid = false;
int ds18_fail_count = 0;

float cur_mass[4] = { NAN, NAN, NAN, NAN };
float current_weights[4] = { NAN, NAN, NAN, NAN };  // NAN seeds EMA from first real read
bool cur_door_open[2] = { false, false };

// Scale anchor state (SD-persisted, survives power cycle)
float    anchor_mass[4]  = { NAN, NAN, NAN, NAN };
bool     anchor_valid[4] = { false, false, false, false };
uint32_t anchor_ts       = 0;
bool     anchor_stale    = false;
bool     drift_alert[4]  = { false, false, false, false };

// Pending delta (set after post-close burst, cleared after upload)
float pre_mass_pending[4]   = { NAN, NAN, NAN, NAN };
float delta_mass_pending[4] = { NAN, NAN, NAN, NAN };
bool  has_pending_delta      = false;

float cur_ds18C = NAN;
float ds18C_last = NAN;
bool ds18_busy = false;
uint32_t ds18_last_good_ms = 0;
uint32_t ds18_conversion_started_ms = 0;
bool ds18_conversion_pending = false;

float cur_battV = 0.0;
String resetReason = "Power On";
uint32_t lastDebugPrint = 0;
unsigned long lastSensorTime = 0; 

Adafruit_MAX17048 maxlipo;
Adafruit_LC709203F lc;
int batt_sensor_type = 0; 
float cur_battPct = 0.0; 

volatile bool door1_evt = false;
volatile bool door2_evt = false;
volatile bool ap_btn_evt = false;

void IRAM_ATTR onApButtonChange() {
  ap_btn_evt = true;
}
uint32_t lastDoor1Check = 0;
uint32_t lastDoor2Check = 0;

bool triggerTareAll = false;
int triggerTareIndex = -1;

// Helper Functions
void checkTimeHealth() {
  // [FIX #5] Throttle to 1x/sec -- avoids redundant I2C reads every loop iteration
  static uint32_t lastTimeHealthCheck = 0;
  uint32_t ms = millis();
  if (ms - lastTimeHealthCheck < 1000) return;
  lastTimeHealthCheck = ms;

  if (rtc_ok) {
    DateTime now = rtc_pcf.now();
    sysHealth.rtc_failure = (now.year() < MIN_VALID_YEAR);
  } else {
    sysHealth.rtc_failure = true;
  }

  time_t systemTime = time(NULL);
  sysHealth.ntp_failure = (systemTime < MIN_VALID_EPOCH); 

  if (sysHealth.rtc_failure && sysHealth.ntp_failure) {
     sysHealth.time_critical = true;
  } else {
     sysHealth.time_critical = false;
  }
}

float c_to_f(float c) {
  if (isnan(c)) return NAN;
  return (c * 9.0f / 5.0f) + 32.0f;
}

String two(int v) {
  if (v < 10) return "0" + String(v);
  return String(v);
}

String isoTs() {
  char buf[21];
  if (rtc_ok) {
    DateTime now = rtc_pcf.now();
    snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
             now.year(), now.month(), now.day(),
             now.hour(), now.minute(), now.second());
    return String(buf);
  }
  // Fall back to NTP system time if RTC is down
  time_t sysTime = time(NULL);
  if (sysTime > MIN_VALID_EPOCH) {
    struct tm* t = gmtime(&sysTime);
    snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
             t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
             t->tm_hour, t->tm_min, t->tm_sec);
    return String(buf);
  }
  return "1970-01-01T00:00:00Z";
}

String yyyymmdd() {
  if (rtc_ok) {
    DateTime now = rtc_pcf.now();
    return String(now.year()) + two(now.month()) + two(now.day());
  }
  time_t sysTime = time(NULL);
  if (sysTime > MIN_VALID_EPOCH) {
    struct tm* t = gmtime(&sysTime);
    char buf[9];
    snprintf(buf, sizeof(buf), "%04d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
    return String(buf);
  }
  return "19700101";
}

void setRTCFromEpoch(time_t t) {
  if (!rtc_ok) return;  // Don't attempt I2C write if RTC failed init
  DateTime dt(t);
  rtc_pcf.adjust(dt);
}

void ensureDir(const char* p) {
  if (!SD.exists(p)) SD.mkdir(p);
}

bool ensureSD() {
  // SD.cardType() is cached from the last successful begin() — it cannot
  // detect a card that died in place. Callers set sysHealth.sd_failure when
  // an actual open/write fails; that flag forces a re-init attempt here.
  if (SD.cardType() != CARD_NONE && !sysHealth.sd_failure) return true;
  Serial.println("⚠ SD lost, attempting re-init...");
  extern bool sdStarted;
  SD.end();  // release the stale mount — begin() often fails without this
  sdStarted = SD.begin(PIN_SD_CS);
  sysHealth.sd_failure = !sdStarted;
  return sdStarted;
}

String getResetReason() {
  esp_reset_reason_t r = esp_reset_reason();
  switch (r) {
    case ESP_RST_POWERON: return "Power On";
    case ESP_RST_SW: return "Software Reset";
    case ESP_RST_PANIC: return "Crash/Panic";
    case ESP_RST_INT_WDT: return "Watchdog (Interrupt)";
    case ESP_RST_TASK_WDT: return "Watchdog (Task)";
    case ESP_RST_WDT: return "Watchdog (Other)";
    case ESP_RST_DEEPSLEEP: return "Deep Sleep Wake";
    case ESP_RST_BROWNOUT: return "Brownout";
    case ESP_RST_SDIO: return "SDIO Reset";
    default: return "Unknown (" + String(r) + ")";
  }
}

void syncTimeNTP() {
  if (WiFi.status() != WL_CONNECTED) return;
  configTime(0, 0, "pool.ntp.org");

  // Poll for up to 4 seconds for NTP response (configTime is async)
  for (int i = 0; i < 40; i++) {
    time_t now = time(nullptr);
    if (now > MIN_VALID_EPOCH) {
      if (rtc_ok && rtc_is_pcf) rtc_pcf.adjust(DateTime(now));
      Serial.println("✓ Time synced via NTP");
      return;
    }
    delay(100);
    esp_task_wdt_reset();
  }
  Serial.println("⚠ NTP timeout (will retry next cycle)");
}