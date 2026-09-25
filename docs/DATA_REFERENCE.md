# Data Reference

## CSV logs (`/logs/YYYYMMDD.csv`)

One file per day, one row per periodic cycle or door event. 26 columns:

| # | Column | Meaning |
|---|---|---|
| 1 | `ts` | ISO-8601 UTC timestamp (`1970-…` = clock unsynced) |
| 2 | `ds18C` | Food probe °C (0 when disabled) |
| 3–6 | `mass1…mass4` | Shelf weights (2 decimals, in `scale_units`) |
| 7–10 | `s1_err…s4_err` | 1 = scale disconnected |
| 11 | `battV` | Battery volts |
| 12 | `battPct` | Battery percent (gauge-reported) |
| 13 | `rssi` | WiFi RSSI (dBm) at log time |
| 14 | `mem` | Free heap bytes |
| 15 | `doorMask` | Bitmask: bit0 = door 1 open, bit1 = door 2 open |
| 16 | `ntpErr` | 1 = clock currently unsynced |
| 17–20 | `pre1…pre4` | Pre-door-open snapshot weights (0 when no cycle pending) |
| 21–24 | `delta1…delta4` | Post−pre weight change for the completed door cycle (0 when none) |
| 25 | `anchor_age` | Seconds since the anchor was set; **−1 = age unknowable (clock unsynced)** |
| 26 | `drift_mask` | Bitmask of scales currently exceeding the drift threshold |

## Azure telemetry payload

JSON over MQTT to IoT Hub. `evt` distinguishes door-event uploads (`true`) from periodic (`false`).

| Field(s) | Meaning |
|---|---|
| `d_id`, `ts`, `evt` | Device name, ISO timestamp, event flag |
| `food_t` | DS18B20 °C (−127 = probe fault, map to NULL) |
| `door1`, `door2` | Door open booleans |
| `batt_v`, `batt_p`, `rssi`, `mem` | Battery volts/%, WiFi RSSI, free heap |
| `err_time` | true = both RTC and NTP time are invalid |
| `sd_fail` | true = SD card unwritable (logging suspended) |
| `s1…s4` | Current shelf weights |
| `s1_err…s4_err` | Scale disconnected flags (0/1) |
| `s1_q…s4_q` | Burst sample quality (valid samples collected, target 15) |
| `s1_sus…s4_sus` | true = reading below −2 lb floor (needs recalibration) |
| `pre1…pre4`, `d1…d4` | Door-cycle pre-snapshot and delta weights |
| `anchor_age` | Seconds since anchor set; −1 = unknowable |
| `anchor_stale` | true = anchor older than `anchor_stale_sec` or age unknown |
| `drift1…drift4` | Per-scale drift alert flags |

## Event log dictionary

Events are appended to `/events.log` with a timestamp, type, and detail string:

| Event | Fired when |
|---|---|
| `SYSTEM` | Boot complete |
| `WIFI` | Station connection established |
| `DOOR1` / `DOOR2` | Door state change (`OPEN` / `CLOSED`) |
| `DOOR_CYCLE` | Settled post-close reading complete; detail carries the four deltas |
| `ANCHOR_SKIP` | A pending settle was cancelled because a door reopened mid-settle |
| `ANCHOR_ERR` | Post-close burst failed (no valid samples) |
| `ANCHOR_STALE` | Anchor older than threshold at boot, or age unknowable (clock unsynced) |
| `ANCHOR_RECOVERY` | Power-cycle boot seeded pre-snapshots from the SD anchor |
| `SCALE_DRIFT` | Periodic reading deviates from anchor beyond `drift_thr` |
| `CAL_RECOVERY` | Config lost calibration but the anchor mirror has it; detail carries cal + offset |
| `CONFIG_ERR` | A config save failed (SD problem) — from the portal or the AP button |

## Serial debug line

With `serial_en` on, each poll prints a compact status line: timestamp, food temperature,
per-scale weights (`--` = disconnected), battery, and heap. `Mem` consistently below ~50 kB
indicates a memory problem.
