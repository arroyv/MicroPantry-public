#ifndef CONFIG_H
#define CONFIG_H

#include "globals.h"

// ---------- Config load/save ----------
bool saveConfig() {
  if (!ensureSD()) return false;
  JsonDocument d;

  d["wifi_ssid"] = cfg.wifi_ssid;
  d["wifi_pass"] = cfg.wifi_pass;
  d["net_en"] = cfg.internet_enabled;
  d["logging_enabled"] = cfg.logging_enabled;
  d["device_name"] = cfg.device_name;

  // [NEW] Save AP Persistence
  d["ap_persistent"] = cfg.ap_mode_persistent;
  d["plugged_in"] = cfg.plugged_in_mode;

  // [NEW] Save sleep duration
  d["sleep_ms"] = cfg.sleep_duration_ms;

  d["gps_lat"] = cfg.gps_lat;
  d["gps_lon"] = cfg.gps_lon;

  d["log_interval_sec"] = cfg.log_interval_sec;

  // Scales
  d["num_scales"] = cfg.num_scales;
  JsonArray cals = d["hx711_cals"].to<JsonArray>();
  JsonArray offs = d["hx711_offsets"].to<JsonArray>();
  JsonArray ens = d["hx711_ens"].to<JsonArray>();

  for (int i = 0; i < 4; i++) {
    cals.add(cfg.hx711_cals[i]);
    offs.add(cfg.hx711_offsets[i]);
    ens.add(cfg.scale_enabled[i]);
  }
  d["scale_units"] = cfg.scale_units;

  // REPLACE the "Doors" block with this:
  JsonArray d_ens = d["door_ens"].to<JsonArray>();
  for (int i = 0; i < 2; i++) {
    d_ens.add(cfg.door_enabled[i]);
  }

  // Sensors
  d["ds18_interval_sec"] = cfg.ds18_interval_sec;
  d["scale_interval_sec"] = cfg.scale_interval_sec;

  // --- FIX 1: Save Alert Thresholds & Master Switches ---
  d["ds18_enabled"] = cfg.ds18_enabled;
  d["serial_en"] = cfg.serial_enabled;

  d["azure_cs"] = cfg.azure_connection_string;
  d["azure_en"] = cfg.azure_enable;

  // Scale anchor & drift settings
  d["scale_settle_ms"]        = cfg.scale_settle_ms;
  d["drift_thr"]              = cfg.drift_threshold_lb;
  d["anchor_stale_sec"]       = cfg.anchor_stale_sec;
  d["scale_health_ms"]        = cfg.scale_health_interval_ms;

  // Atomic write: write to a temp file and verify it parses BEFORE touching
  // the live config, so a failed/interrupted write can't destroy the only
  // copy of WiFi creds and calibration factors.
  const char* CONFIG_TMP = "/config.tmp";
  if (SD.exists(CONFIG_TMP)) SD.remove(CONFIG_TMP);
  File f = SD.open(CONFIG_TMP, FILE_WRITE);
  if (!f) { sysHealth.sd_failure = true; return false; }
  size_t written = serializeJson(d, f);
  f.close();
  if (written == 0) { sysHealth.sd_failure = true; SD.remove(CONFIG_TMP); return false; }

  f = SD.open(CONFIG_TMP, FILE_READ);
  if (!f) return false;
  {
    JsonDocument check;
    DeserializationError err = deserializeJson(check, f);
    f.close();
    if (err) { SD.remove(CONFIG_TMP); return false; }
  }

  if (SD.exists(CONFIG_PATH)) SD.remove(CONFIG_PATH);
  return SD.rename(CONFIG_TMP, CONFIG_PATH);
}

bool loadConfig() {
  // Door defaults are set in Config struct (door 1 on, door 2 off)
  // Crash recovery: if power died between remove(config.json) and rename in
  // saveConfig, the verified temp file is the newest good config — promote it.
  if (!SD.exists(CONFIG_PATH) && SD.exists("/config.tmp")) {
    SD.rename("/config.tmp", CONFIG_PATH);
  }
  if (!SD.exists(CONFIG_PATH)) return false;
  File f = SD.open(CONFIG_PATH, FILE_READ);
  if (!f) return false;

  JsonDocument d;
  DeserializationError err = deserializeJson(d, f);
  f.close();
  if (err) return false;

  cfg.wifi_ssid = d["wifi_ssid"] | cfg.wifi_ssid;
  cfg.wifi_pass = d["wifi_pass"] | cfg.wifi_pass;
  cfg.internet_enabled = d["net_en"] | cfg.internet_enabled;
  cfg.logging_enabled = d["logging_enabled"] | cfg.logging_enabled;
  cfg.device_name = d["device_name"] | cfg.device_name;

  // [NEW] Load AP Persistence
  cfg.ap_mode_persistent = d["ap_persistent"] | false;
  cfg.plugged_in_mode    = d["plugged_in"]    | false;

  cfg.gps_lat = d["gps_lat"] | cfg.gps_lat;
  cfg.gps_lon = d["gps_lon"] | cfg.gps_lon;

  cfg.log_interval_sec = d["log_interval_sec"] | cfg.log_interval_sec;

  // Load Scales
  cfg.num_scales = d["num_scales"] | cfg.num_scales;
  JsonArray cals = d["hx711_cals"];
  JsonArray offs = d["hx711_offsets"];
  JsonArray ens = d["hx711_ens"];
  for (int i = 0; i < 4; i++) {
    if (cals) cfg.hx711_cals[i] = cals[i];
    if (offs) cfg.hx711_offsets[i] = offs[i];
    if (ens) cfg.scale_enabled[i] = ens[i];
  }
  cfg.scale_units = d["scale_units"] | cfg.scale_units;

  // REPLACE the "Load Doors" block with this:
  JsonArray d_ens = d["door_ens"];
  for (int i = 0; i < 2; i++) {
    if (d_ens) cfg.door_enabled[i] = d_ens[i];
  }

  cfg.ds18_interval_sec = d["ds18_interval_sec"] | cfg.ds18_interval_sec;
  cfg.scale_interval_sec = d["scale_interval_sec"] | cfg.scale_interval_sec;

  // --- FIX 2: Actually Load these values! ---
  cfg.ds18_enabled = d["ds18_enabled"] | cfg.ds18_enabled;
  // Use '| true' to default to ON if missing
  cfg.serial_enabled = d["serial_en"] | true;

  // In loadConfig()
  if (d["azure_cs"]) cfg.azure_connection_string = d["azure_cs"].as<String>();
  cfg.azure_enable = d["azure_en"] | false;
  cfg.sleep_duration_ms = d["sleep_ms"] | cfg.sleep_duration_ms;

  // Scale anchor & drift settings
  cfg.scale_settle_ms           = d["scale_settle_ms"]  | cfg.scale_settle_ms;
  cfg.drift_threshold_lb        = d["drift_thr"]        | cfg.drift_threshold_lb;
  cfg.anchor_stale_sec          = d["anchor_stale_sec"] | cfg.anchor_stale_sec;
  cfg.scale_health_interval_ms  = d["scale_health_ms"]  | cfg.scale_health_interval_ms;

  return true;
}

#endif