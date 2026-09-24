# Configuration Reference

Configuration lives in `/config.json` on the SD card. Every key is optional — missing keys fall
back to firmware defaults. The recommended workflow is to configure through the **web portal**
(which writes the file for you); hand-editing is supported for provisioning.

Saves are atomic (temp-file + verify + swap), so a failed write never corrupts the existing
config. Most changes applied through the portal trigger a reboot.

## config.json keys

### Identity & location
| Key | Type | Default | Meaning |
|---|---|---|---|
| `device_name` | string | `"PantryLogger"` | Device/AP name and telemetry `d_id` |
| `gps_lat`, `gps_lon` | float | unset | Location metadata |

### Network & cloud
| Key | Type | Default | Meaning |
|---|---|---|---|
| `wifi_ssid`, `wifi_pass` | string | `""` | Station credentials. Empty password = open network |
| `net_en` | bool | `false` | Master switch for internet uploads |
| `azure_en` | bool | `false` | Enable Azure IoT Hub telemetry |
| `azure_cs` | string | `""` | Azure device connection string (`HostName=…;DeviceId=…;SharedAccessKey=…`) |

### Operating mode
| Key | Type | Default | Meaning |
|---|---|---|---|
| `ap_persistent` | bool | `false` | Boot with the dashboard AP already on |
| `plugged_in` | bool | `false` | Plugged-in mode: no sleep, continuous 500 ms EMA scale reads, WiFi held up |
| `sleep_ms` | int | `10000` | Light-sleep duration between wake cycles (battery mode) |
| `serial_en` | bool | `true` | USB serial debug output. When on, sleep is simulated so USB stays alive |

### Logging
| Key | Type | Default | Meaning |
|---|---|---|---|
| `logging_enabled` | bool | `true` | Master switch for CSV logging |
| `log_interval_sec` | int | `300` | Period between periodic log + upload cycles |

### Scales
| Key | Type | Default | Meaning |
|---|---|---|---|
| `num_scales` | int | `4` | Number of shelves |
| `hx711_ens` | bool[4] | `[true,false,false,false]` | Per-scale enable |
| `hx711_cals` | float[4] | `[NaN,…]` | Calibration factors (set via the portal's Calibrate flow) |
| `hx711_offsets` | long[4] | `[0,…]` | Tare offsets (set via the portal's Zero flow) |
| `scale_units` | string | `"lb"` | Display/reporting unit label |
| `scale_settle_ms` | int | `45000` | Wait after door close before the settled post-reading |
| `drift_thr` | float | `1.0` | Drift alert threshold vs. the anchor (in scale units) |
| `anchor_stale_sec` | int | `86400` | Anchor age before it's flagged stale (24 h) |
| `scale_health_ms` | int | `1800000` | Reserved: periodic health-read interval |

### Doors & sensors
| Key | Type | Default | Meaning |
|---|---|---|---|
| `door_ens` | bool[2] | `[true,false]` | Per-door enable (door 2 off by default — floating pin) |
| `ds18_enabled` | bool | `false` | DS18B20 food probe |
| `ds18_interval_sec` / `scale_interval_sec` | int | 10 / 2 | Poll pacing hints |

## The web portal

Toggle the AP with the **BOOT button (GPIO 0)** — it switches live, with no reboot, and works even
if the SD card is unwritable (the setting just won't persist, and a `CONFIG_ERR` event is logged).

- **Network**: `<device_name>-XXXX`, password `pantry123`, portal at `http://192.168.4.1`
  (captive DNS redirects any hostname)
- **Status page**: live weights (1-decimal display), doors, temperature, battery, health alerts
  (door open, SD failure)
- **Settings**: all config keys above; the Azure key is masked after entry
- **Scale tools**: per-scale live reading, Zero (smart tare with trimmed-mean sampling), and
  Calibrate (known-weight flow)
- **Self-test** (`/selftest`): pass/fail for SD, RTC, DS18, each scale, battery, WiFi
- **Logs**: list and download daily CSVs
- **Finish & Resume**: cleanly shuts the AP down and returns to low-power operation

### Calibration procedure
1. Empty the shelf → *Zero Selected Scale* (takes a trimmed-mean tare; skipped if the scale is
   uncalibrated and requires a cal factor first — do step 2 on first setup)
2. Place a known weight (e.g. 10 lb) → enter `10.0` → *Calibrate Selected*
3. Verify the live reading tracks the known weight; repeat per shelf

Calibration factors are stored in `config.json` **and mirrored into the scale anchor file** —
if the config is ever lost, boot logs a `CAL_RECOVERY` event containing the recoverable values.
