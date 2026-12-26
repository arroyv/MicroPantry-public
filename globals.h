#ifndef GLOBALS_H
#define GLOBALS_H

// ---------- Libraries ----------
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <RTClib.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <WiFiClientSecure.h>
#include <ESPmDNS.h>
#include "HX711.h"
#include <OneWire.h>
#include <DallasTemperature.h>
#include <time.h>
#include <sys/time.h>
#include <esp_task_wdt.h>
#include <esp_system.h>
#include <esp_pm.h>
#include "Adafruit_MAX1704X.h"
#include "Adafruit_LC709203F.h"

// ---------- Version ----------
#define FW_VERSION "3.0.0-public"
#define MIN_VALID_YEAR 2024
#define MIN_VALID_EPOCH 1700000000UL  // ~Nov 2023: any epoch below this means the clock is unsynced
// ---------- Enums ----------
enum NetMode {
  AP_ONLY,
  STA_ONLY,
  AUTO
};

// ---------- HARDWARE CONFIGURATION ----------
#if defined(CONFIG_IDF_TARGET_ESP32C6)
// Seeed XIAO ESP32C6, bare-board test. GPIO 12/13 are USB on this chip.
#define PIN_SD_CS 21
#define PIN_ONEWIRE 2
#define PIN_DOOR_1 1
#define PIN_DOOR_2 17
#define PIN_BOOT_BUTTON 9
#else
// Adafruit ESP32-S3 Feather
#define PIN_SD_CS 10
#define PIN_ONEWIRE 12
#define PIN_DOOR_1 11
#define PIN_DOOR_2 13
#define PIN_BOOT_BUTTON 0
#endif

// Scales (Dout, Sck)
#define SCALE_1_DOUT 5
#define SCALE_1_SCK 6
#define SCALE_2_DOUT 18
#define SCALE_2_SCK 17
#define SCALE_3_DOUT 16
#define SCALE_3_SCK 15
#define SCALE_4_DOUT 14
#define SCALE_4_SCK 8

// ---------- Paths ----------
extern const char* CONFIG_PATH;
extern const char* LOG_DIR;
extern const char* SENT_DIR;
extern const char* ALERT_DIR;

// ---------- Config Struct ----------
struct Config {
  bool internet_enabled = false;
  String wifi_ssid = "";
  String wifi_pass = "";
  String device_name = "PantryLogger";
  float gps_lat = NAN;
  float gps_lon = NAN;

  int sleep_duration_ms = 10000;
  bool ap_mode_persistent = false;
  bool plugged_in_mode = false;

  bool logging_enabled = true;
  int log_interval_sec = 300;

  int num_scales = 4;
  float hx711_cals[4] = { NAN, NAN, NAN, NAN };
  long hx711_offsets[4] = { 0, 0, 0, 0 };
  bool scale_enabled[4] = { true, false, false, false };
  String scale_units = "lb";

  bool door_enabled[2] = { true, false };  // Door 2 defaults off (floating pin)

  bool ds18_enabled = false;
  bool serial_enabled = true;

  int ds18_interval_sec = 10;
  int scale_interval_sec = 2;

  String azure_connection_string = "";
  bool azure_enable = false;

  // --- Scale Anchor & Drift Settings ---
  uint32_t scale_settle_ms = 45000;        // ms to wait after door close before post-burst
  float drift_threshold_lb = 1.0;          // flag drift if reading deviates > this from anchor
  uint32_t anchor_stale_sec = 86400;       // anchor age (seconds) before flagging stale (24h)
  uint32_t scale_health_interval_ms = 1800000;  // 30 min between periodic health-check reads
};

// ---------- Extern Global Variable Declarations ----------
extern Config cfg;
extern RTC_PCF8523 rtc_pcf;
extern HX711 scales[4];
extern OneWire oneWire;
extern DallasTemperature ds18b20;
extern DeviceAddress ds18_cached_addr;
extern bool ds18_addr_valid;
extern int ds18_fail_count;
extern WebServer server;
extern DNSServer dnsServer;

extern bool rtc_is_pcf;
extern bool rtc_ok;
#define wifiConnected (WiFi.status() == WL_CONNECTED)
extern bool isCalibrating;
extern void syncTimeNTP();
extern bool apMode;
extern bool serverStarted;
extern bool cur_door_open[2];
extern bool ds18_ok;

extern volatile bool door1_evt;
extern volatile bool door2_evt;
extern volatile bool ap_btn_evt;
void IRAM_ATTR onApButtonChange();
extern uint32_t lastDoor1Check;
extern uint32_t lastDoor2Check;

extern bool apButtonState;
extern bool apEnabled;
extern const int AP_BUTTON_PIN;

extern float cur_ds18C;
extern float cur_battV;
extern String resetReason;
extern float cur_mass[4];
extern float current_weights[4];
extern bool ds18_busy;
extern uint32_t ds18_last_good_ms;
extern float ds18C_last;
extern uint32_t ds18_conversion_started_ms;
extern bool ds18_conversion_pending;

extern Adafruit_MAX17048 maxlipo;
extern Adafruit_LC709203F lc;
extern int batt_sensor_type;
extern float cur_battPct;

extern uint32_t lastDebugPrint;
extern unsigned long lastSensorTime;

extern bool triggerTareAll;
extern int triggerTareIndex;

extern void sendAzureTelemetry(bool isEvent);
extern void applySerialState();

extern RTC_DATA_ATTR int ntpFailCount;

// --- RTC Memory: survives light sleep, lost on power cycle ---
extern RTC_DATA_ATTR float    rtc_pre_mass[4];       // pre-door-open weight snapshot
extern RTC_DATA_ATTR bool     rtc_pre_captured[4];   // valid flag per shelf
extern RTC_DATA_ATTR bool     rtc_door_was_open[2];  // last known door state across sleep
extern RTC_DATA_ATTR uint32_t rtc_settle_start;      // millis() at door close (settle window start)
extern RTC_DATA_ATTR int      rtc_settle_door_idx;   // -1 = no settle pending

// --- Scale Anchor State: persisted to SD, survives power cycle ---
extern float    anchor_mass[4];
extern bool     anchor_valid[4];
extern uint32_t anchor_ts;
extern bool     anchor_stale;
extern bool     drift_alert[4];

// --- Pending delta (set after post-close burst, read by azure/logging) ---
extern float pre_mass_pending[4];
extern float delta_mass_pending[4];
extern bool  has_pending_delta;

extern uint32_t keepAwakeStart;
// Door awake window tracks the configurable settle time + burst margin (~13s for 4 scales @ 15 samples)
#define KEEP_AWAKE_DOOR_MS   (cfg.scale_settle_ms + 13000UL)
#define KEEP_AWAKE_NORMAL_MS 10000   // non-door awake window
extern bool pendingDoorUpload;
extern uint32_t lastDoorUploadTime;
#define MIN_DOOR_UPLOAD_GAP_MS 10000  // Minimum 10s between door event uploads

struct SystemHealth {
  bool scale_disconnected[4];
  int scale_fail_count[4];
  bool scale_suspect[4];      // True if reading below negative floor (needs recal)
  int scale_sample_count[4];  // Valid samples collected in last burst read
  bool rtc_failure;
  bool wifi_dropout;
  bool ntp_failure;
  bool time_critical;
  bool sd_failure;
};

extern SystemHealth sysHealth;

// ---------- Helper Function Prototypes ----------
String two(int v);
void ensureDir(const char* p);
bool ensureSD();
DateTime nowFromRTC();
String isoTs();
String yyyymmdd();
void setRTCFromEpoch(time_t t);
float c_to_f(float c);
void applyPollingRates();
String getResetReason();
void checkTimeHealth();

// ---------- Module Function Prototypes ----------
bool saveConfig();
bool loadConfig();

const int* getSDCandidates();
bool initSDProbe(int& picked_cs);
void initRTC();
void initSensors();
void initDS18();
bool initScale();
void initDoors();
void initBattery();
void pollSensors(uint32_t now, bool forceRead = false);
void pollSensorsNoScales(uint32_t now);
void pollDS18(uint32_t now);
void pollScales(uint32_t now);
bool takeBurstSnapshot(float out_mass[4]);
void checkScaleDrift();
bool loadScaleAnchor();
void saveScaleAnchor();

void readBattery();
void applySmartTare(int idx);
void pollLogging(uint32_t now);
void sendRealtimeTelemetry();
String logPath();
void ensureHeader(File& f);
void writeLog();
void debugPrintHuman();

void initWebServer();
void handleNetwork();
void applyNetMode();
void ensureServerState();
void noCache();
void sendHTML(const String& s);
void sendJSON(const JsonDocument& j);
void sendJSONOk();
void handleRoot();
void handleStatus();
void handleConfigGet();
void handleConfigPost();
void handleTare();
void handleCalibrate();
void handleLogsList();
void handleDownload();
void handleSetTime();
void handleToggleLogging();
void handleFactoryReset();
void handleStartAP();
void handleStopAP();
void handleDebug();
void handleSelfTest();
void handleTestSD();
void handleTestRTC();
void handleTestDoor();
void handleTestScale();
void handleTestConfig();
void handleTestWifi();
void connectWiFiTry(const String& ssid, const String& pass, uint32_t ms);
const char* apPassOrNull();
int valOr(const String& s, int def);
float fvalOr(const String& s, float def);
String svalOr(const String& s, const String& def);
bool bval(const String& s);
float fToCField(const String& s, float fallbackC);

extern void sendAzureTelemetry(bool isEvent);
void logEvent(const String& eventType, const String& details);

// Anchor age in seconds, or -1 when unknowable (anchor saved with unsynced
// clock, or our clock is currently unsynced) — avoids uint32 underflow garbage.
static inline long anchorAgeSec() {
  time_t nowT = time(NULL);
  if (anchor_ts == 0 || nowT < (time_t)MIN_VALID_EPOCH) return -1;
  return (long)((uint32_t)nowT - anchor_ts);
}

#endif  // GLOBALS_H