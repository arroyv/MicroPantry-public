#include "azure_iot.h"

// DigiCert Global Root G2 — used by Azure IoT Hub
static const char AZURE_ROOT_CA[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH
MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI
2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx
1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ
q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz
tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ
vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP
BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV
5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY
1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4
NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG
Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91
8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe
pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl
MrY=
-----END CERTIFICATE-----
)EOF";

// --- VARIABLES (Definitions) ---
uint8_t sas_signature_buffer[256];
uint8_t sas_token_buffer[1024];
char telemetry_topic[128];
char telemetry_payload[2400];

WiFiClientSecure wifi_client;
PubSubClient mqtt_client(wifi_client);
az_iot_hub_client hub_client;
AzIoTSasToken* sasToken = NULL;

String hub_host, device_id, device_key;
uint32_t lastPeriodicTelemetryTime = 0;
uint32_t lastEventTelemetryTime = 0;

// --- IMPLEMENTATION ---

void connectToAzure() {
  String cs = cfg.azure_connection_string;
  if (cs.length() < 20 ||
      cs.indexOf("HostName=") == -1 ||
      cs.indexOf("DeviceId=") == -1 ||
      cs.indexOf("SharedAccessKey=") == -1) {
    Serial.println("X [Azure] Invalid Connection String (missing required fields). Skipping.");
    return;
  }

  int h_s = cs.indexOf("HostName=") + 9;
  int h_e = cs.indexOf(";", h_s);
  hub_host = cs.substring(h_s, h_e);

  int d_s = cs.indexOf("DeviceId=") + 9;
  int d_e = cs.indexOf(";", d_s);
  device_id = cs.substring(d_s, d_e);

  int k_s = cs.indexOf("SharedAccessKey=") + 16;
  int k_e = cs.indexOf(";", k_s);
  if (k_e == -1) k_e = cs.length();
  device_key = cs.substring(k_s, k_e);

  Serial.print("[Azure] Setup ID: ");
  Serial.println(device_id);

  az_iot_hub_client_options opts = az_iot_hub_client_options_default();
  az_iot_hub_client_init(&hub_client, az_span_create((uint8_t*)hub_host.c_str(), hub_host.length()), az_span_create((uint8_t*)device_id.c_str(), device_id.length()), &opts);

  if (sasToken) delete sasToken;
  sasToken = new AzIoTSasToken(&hub_client, az_span_create((uint8_t*)device_key.c_str(), device_key.length()), AZ_SPAN_FROM_BUFFER(sas_signature_buffer), AZ_SPAN_FROM_BUFFER(sas_token_buffer));
  if (!sasToken) {
    Serial.println("X [Azure] Failed to allocate SAS token");
    return;
  }

  wifi_client.setCACert(AZURE_ROOT_CA);
  // Default TLS handshake timeout is 120s — longer than the 60s watchdog,
  // so a stalled handshake would trigger a WDT panic reboot. Cap well under it.
  wifi_client.setHandshakeTimeout(30);
  wifi_client.setTimeout(30);
  mqtt_client.setServer(hub_host.c_str(), 8883);
  mqtt_client.setBufferSize(4096);
}

void sendAzureTelemetry(bool isEvent) {
  uint32_t now = millis();
  // Separate throttles for periodic vs event sends so they don't block each other.
  // Events are already rate-limited by MIN_DOOR_UPLOAD_GAP_MS in the main loop.
  // Periodic sends are throttled by log_interval_sec.
  if (isEvent) {
    if (now - lastEventTelemetryTime < MIN_DOOR_UPLOAD_GAP_MS) {
      Serial.println("[Azure] Event throttled");
      return;
    }
  } else {
    if (now - lastPeriodicTelemetryTime < (cfg.log_interval_sec * 1000UL)) {
      Serial.println("[Azure] Periodic throttled (interval not elapsed)");
      return;
    }
  }

  if (!ensureAzureConnected()) {
    Serial.println("[Azure] Send skipped: not connected");
    return;
  }

  if (az_result_failed(az_iot_hub_client_telemetry_get_publish_topic(&hub_client, NULL, telemetry_topic, sizeof(telemetry_topic), NULL))) {
    Serial.println("[Azure] Failed to get publish topic");
    return;
  }

  int payloadLen = snprintf(telemetry_payload, sizeof(telemetry_payload),
           "{"
           "\"d_id\":\"%s\","
           "\"ts\":\"%s\","
           "\"evt\":%s,"

           // Product
           "\"food_t\":%.2f,"

           // Hardware
           "\"door1\":%s,"
           "\"door2\":%s,"
           "\"batt_v\":%.2f,"
           "\"batt_p\":%.0f,"
           "\"rssi\":%d,"
           "\"mem\":%u,"

// HEALTH
           "\"err_time\":%s,"
           "\"sd_fail\":%s,"

           // Inventory
           "\"s1\":%.2f,"
           "\"s2\":%.2f,"
           "\"s3\":%.2f,"
           "\"s4\":%.2f,"
           // Errors
           "\"s1_err\":%d,"
           "\"s2_err\":%d,"
           "\"s3_err\":%d,"
           "\"s4_err\":%d,"

           // Scale Quality
           "\"s1_q\":%d,"
           "\"s2_q\":%d,"
           "\"s3_q\":%d,"
           "\"s4_q\":%d,"
           "\"s1_sus\":%s,"
           "\"s2_sus\":%s,"
           "\"s3_sus\":%s,"
           "\"s4_sus\":%s,"

           // Pre-door snapshot (NaN → 0 means no pre captured)
           "\"pre1\":%.2f,"
           "\"pre2\":%.2f,"
           "\"pre3\":%.2f,"
           "\"pre4\":%.2f,"

           // Weight deltas (post - pre, NaN → 0 means no delta available)
           "\"d1\":%.2f,"
           "\"d2\":%.2f,"
           "\"d3\":%.2f,"
           "\"d4\":%.2f,"

           // Anchor health
           "\"anchor_age\":%ld,"
           "\"anchor_stale\":%s,"
           "\"drift1\":%s,"
           "\"drift2\":%s,"
           "\"drift3\":%s,"
           "\"drift4\":%s"
           "}",
           cfg.device_name.c_str(),
           isoTs().c_str(),
           isEvent ? "true" : "false",

           // Food (Send -127 if broken, so Azure SQL turns it to NULL)
           isnan(cur_ds18C) ? -127.0 : cur_ds18C,
           
           // Status
           cur_door_open[0] ? "true" : "false",
           cur_door_open[1] ? "true" : "false",
           cur_battV,
           cur_battPct,
           WiFi.RSSI(),
           ESP.getFreeHeap(),
           
           // Health
           sysHealth.time_critical ? "true" : "false",
           sysHealth.sd_failure ? "true" : "false",

           // Scales
           isnan(cur_mass[0]) ? 0.0 : cur_mass[0],
           isnan(cur_mass[1]) ? 0.0 : cur_mass[1],
           isnan(cur_mass[2]) ? 0.0 : cur_mass[2],
           isnan(cur_mass[3]) ? 0.0 : cur_mass[3],

           // Errors
           sysHealth.scale_disconnected[0] ? 1 : 0,
           sysHealth.scale_disconnected[1] ? 1 : 0,
           sysHealth.scale_disconnected[2] ? 1 : 0,
           sysHealth.scale_disconnected[3] ? 1 : 0,

           // Scale Quality
           sysHealth.scale_sample_count[0],
           sysHealth.scale_sample_count[1],
           sysHealth.scale_sample_count[2],
           sysHealth.scale_sample_count[3],
           sysHealth.scale_suspect[0] ? "true" : "false",
           sysHealth.scale_suspect[1] ? "true" : "false",
           sysHealth.scale_suspect[2] ? "true" : "false",
           sysHealth.scale_suspect[3] ? "true" : "false",

           // Pre-door snapshots
           (has_pending_delta && !isnan(pre_mass_pending[0])) ? pre_mass_pending[0] : 0.0f,
           (has_pending_delta && !isnan(pre_mass_pending[1])) ? pre_mass_pending[1] : 0.0f,
           (has_pending_delta && !isnan(pre_mass_pending[2])) ? pre_mass_pending[2] : 0.0f,
           (has_pending_delta && !isnan(pre_mass_pending[3])) ? pre_mass_pending[3] : 0.0f,

           // Deltas
           (has_pending_delta && !isnan(delta_mass_pending[0])) ? delta_mass_pending[0] : 0.0f,
           (has_pending_delta && !isnan(delta_mass_pending[1])) ? delta_mass_pending[1] : 0.0f,
           (has_pending_delta && !isnan(delta_mass_pending[2])) ? delta_mass_pending[2] : 0.0f,
           (has_pending_delta && !isnan(delta_mass_pending[3])) ? delta_mass_pending[3] : 0.0f,

           // Anchor health
           anchorAgeSec(),
           anchor_stale ? "true" : "false",
           drift_alert[0] ? "true" : "false",
           drift_alert[1] ? "true" : "false",
           drift_alert[2] ? "true" : "false",
           drift_alert[3] ? "true" : "false"
           );

  if (payloadLen < 0 || (size_t)payloadLen >= sizeof(telemetry_payload)) {
    Serial.println("X [Azure] Telemetry payload truncated, skipping send");
    return;
  }

  if (mqtt_client.publish(telemetry_topic, telemetry_payload, false)) {
    Serial.print("[Azure] Sent: ");
    Serial.println(telemetry_payload);
    if (isEvent) {
      lastEventTelemetryTime = now;
    } else {
      lastPeriodicTelemetryTime = now;
    }
  } else {
    Serial.println("[Azure] Publish FAILED");
  }
  // Flush TLS buffer and give broker time to receive before disconnecting
  mqtt_client.loop();
  wifi_client.flush();
  delay(100);
  disconnectAzure();
}

bool ensureAzureConnected() {
  if (!cfg.azure_enable) { Serial.println("[Azure] Disabled"); return false; }
  if (!wifiConnected) { Serial.println("[Azure] No WiFi"); return false; }
  if (time(NULL) < MIN_VALID_EPOCH) { Serial.println("[Azure] Time not synced"); return false; }
  if (mqtt_client.connected()) return true;
  if (!sasToken) { Serial.println("[Azure] No SAS token"); return false; }

  Serial.print("[Azure] Connecting... ");
  if (sasToken->Generate(60) != 0) {
    Serial.println("FAILED (Token Gen)");
    return false;
  }

  char user_buf[256];
  az_iot_hub_client_get_user_name(&hub_client, user_buf, sizeof(user_buf), NULL);
  char pass_buf[512];
  az_span_to_str(pass_buf, sizeof(pass_buf), sasToken->Get());

  esp_task_wdt_reset();
  if (mqtt_client.connect(device_id.c_str(), user_buf, pass_buf)) {
    Serial.println("SUCCESS!");
    return true;
  }
  Serial.print("FAILED! RC=");
  Serial.println(mqtt_client.state());
  esp_task_wdt_reset();
  return false;
}

void disconnectAzure() {
  if (mqtt_client.connected()) mqtt_client.disconnect();
}