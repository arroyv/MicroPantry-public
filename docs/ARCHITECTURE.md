# Architecture

## Data flow

```
[Sensors] ──> ESP32 firmware ──> SD card (daily CSVs + events)   ← always
                     │
                     └─────────> Azure IoT Hub (MQTT/TLS)        ← optional
                                      │
                              Stream Analytics → SQL → Function API → dashboard
```

Local logging is the source of truth; the cloud path is additive. Loss of WiFi or Azure never
interrupts measurement or SD logging.

## Operating modes

The mode is decided by two flags: `apEnabled` (runtime, toggled by the BOOT button or dashboard)
and `cfg.plugged_in_mode` (config, requires reboot).

### Battery / burst mode (default)
- Main loop wakes on a timer (`sleep_ms`), a door interrupt, or the button, does its work, and
  re-enters **light sleep** (RTC memory and `millis()` continuity are preserved).
- Scale reads are **bursts**: power the HX711 up, discard 2 settling samples, collect up to 15
  samples with spike rejection, take a trimmed mean (middle third), power back down.
- WiFi turns on only for uploads and off again after the keep-awake window expires.
- A 60 s hardware watchdog guards the whole loop; TLS handshakes are capped at 30 s so a stalled
  broker cannot trigger it.

### Plugged-in mode (`plugged_in` config flag)
For installations with wall power (e.g. inside a powered fridge). No sleep at all:
- HX711s stay **permanently powered** (no 600 ms wake cost per read).
- Scales are read every **500 ms**: median-of-3 prefilter (kills single-sample spikes), then an
  EMA with α = 0.15 — smooth, continuously-current weights.
- WiFi stays connected between uploads.
- If a scale stops responding (e.g. after a live AP toggle powered it down), the poll self-heals
  by re-powering the chip before counting a failure.

### Dashboard / AP mode
- Toggled live by the BOOT button (no reboot) or persisted via `ap_persistent`.
- Serves the single-page dashboard at `192.168.4.1` (AP `"<device_name>-XXXX"`, password
  `pantry123`) while also joining the configured WiFi (AP+STA).
- Scales read every 2 s with a single sample + EMA (α = 0.4) for a responsive display.
- CPU runs at 240 MHz for UI/TLS; exit AP mode to return to battery-friendly operation.

## The door-anchored weighing model

Absolute load-cell output drifts (temperature, creep, electronics). The firmware therefore
treats *change across a door visit* as the primary measurement:

1. **Door opens** → interrupt wakes the device → immediately snapshot all shelf weights
   (`rtc_pre_mass[]`, stored in RTC memory so it survives light sleep).
   In plugged-in mode the running EMA is already current and is used directly.
2. **Door closes** → start a settle timer (`scale_settle_ms`, default 45 s) so shelf vibrations
   die out. The awake window is automatically extended to cover settle + burst time.
3. **Settle elapses** → take the *post* reading, compute `delta = post − pre` per shelf.
   Additive drift is identical in both readings and **cancels in the subtraction**.
4. The post reading becomes the new **anchor**: persisted to SD (`/scale_anchor.bin`, XOR
   checksum, plus a mirror of the calibration factors), so the reference survives power cycles.
5. The delta, pre-values, and anchor age are logged to CSV and uploaded (`evt:true`).

### Edge-case handling
- **Door reopened mid-settle** → the pending settle is cancelled (`ANCHOR_SKIP` event); an
  interrupted cycle's delta is unmeasurable and is never guessed at.
- **Crash / watchdog reset mid-settle** → settle state is cleared at boot (any reset restarts
  `millis()`, so the old deadline is meaningless); no phantom cycles.
- **Power cycle** → the anchor is loaded from SD and seeds the pre-snapshot as a best-effort
  baseline (`ANCHOR_RECOVERY` event).
- **Unsynced clock** (dead RTC + no NTP) → anchor timestamps are written as 0 and ages are
  reported as −1 rather than garbage; an unknown-age anchor is treated as stale.
- **Vandalized / failed door sensors** → the periodic log block always includes a scale read,
  so weight data keeps flowing even with no door events.
- **millis() rollover (49.7 days)** → all timing uses elapsed-time comparisons; no absolute
  deadlines.

## Drift detection

Every periodic log cycle compares current weights against the anchor. A deviation beyond
`drift_thr` (default 1 lb) raises a per-scale `SCALE_DRIFT` event and a `driftN` telemetry flag.
Because the anchor also stores the calibration factors used when it was written, cloud-side
analysis can distinguish offset drift (deltas still accurate) from calibration-factor changes
(deltas scale incorrectly).

## Configuration persistence

`/config.json` is written **atomically**: serialize to `/config.tmp`, verify it parses, then
swap. A failed write can never destroy the previous good config, and boot promotes a leftover
temp file if power died mid-swap. The web UI reports save failures instead of silently rebooting.

## Health monitoring

`SystemHealth` tracks: per-scale disconnect/suspect flags and sample quality, RTC failure, NTP failure, time-critical (both clocks dead), and **SD failure**. All flags surface in
three places: Azure telemetry, the `/status` health object, and dashboard alert banners (door
open, SD failure). `ensureSD()` re-attempts `SD.begin()` on every failed access, so a reseated
card recovers without a reboot.

## Boot sequence

```
SD init → config load → serial → RTC (PCF8523 → system clock) → sensors (DS18/battery/scales/doors)
→ stale settle-state cleanup → scale anchor load (+staleness check, power-cycle recovery)
→ network (AP / STA / off per config) → watchdog (60 s) → Azure connect (if enabled)
→ GPIO wake sources (button + enabled doors) → loop
```
