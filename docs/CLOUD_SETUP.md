# Azure Cloud Setup (optional)

The device is fully functional without any cloud backend — SD logging and the local dashboard
work standalone. This pipeline adds remote visibility.

```
Device ──MQTT/TLS──> IoT Hub ──> Stream Analytics ──> SQL Database ──> Function API ──> Web viewer
```

## 1. IoT Hub

1. Create an IoT Hub (free tier is sufficient for one device).
2. Add a device identity; copy its **Primary Connection String**
   (`HostName=…;DeviceId=…;SharedAccessKey=…`).
3. Paste it into the device's **Cloud (Azure IoT)** settings on the web portal (or `azure_cs` in
   `config.json`) and enable Azure + Internet.

The firmware authenticates with SAS tokens generated on-device (mbedTLS HMAC-SHA256) and pins the
DigiCert Global Root G2 CA. **A valid clock is required** — telemetry is skipped until NTP or the
RTC provides real time.

## 2. SQL database

Create a serverless SQL database and the telemetry table:

```sql
CREATE TABLE Telemetry (
    id BIGINT IDENTITY(1,1) PRIMARY KEY,
    d_id NVARCHAR(50), ts DATETIME, evt BIT,
    food_t FLOAT, door1 BIT, door2 BIT,
    batt_v FLOAT, batt_p FLOAT, rssi INT, mem BIGINT,
    err_time BIT, sd_fail BIT,
    s1 FLOAT, s2 FLOAT, s3 FLOAT, s4 FLOAT,
    s1_err INT, s2_err INT, s3_err INT, s4_err INT,
    s1_q INT, s2_q INT, s3_q INT, s4_q INT,
    s1_sus BIT, s2_sus BIT, s3_sus BIT, s4_sus BIT,
    pre1 FLOAT, pre2 FLOAT, pre3 FLOAT, pre4 FLOAT,
    d1 FLOAT, d2 FLOAT, d3 FLOAT, d4 FLOAT,
    anchor_age BIGINT, anchor_stale BIT,
    drift1 BIT, drift2 BIT, drift3 BIT, drift4 BIT
);
```

> `anchor_age = -1` means the device's clock was unsynced — treat the age as unknown, not as one
> second. See [DATA_REFERENCE.md](DATA_REFERENCE.md) for field semantics.

## 3. Stream Analytics

Job with **Input** = IoT Hub, **Output** = the SQL table:

```sql
SELECT * INTO [YourSqlOutput] FROM [YourIoTHubInput]
```

## 4. Function API + viewer

A Node.js HTTP-trigger Function App queries the SQL table for the public dashboard. Point the
viewer page's `API_URL` at the function endpoint.

## Analysis tips

- **Inventory change per visit**: filter `evt = 1` rows and read `d1…d4` — these deltas are
  drift-immune (offset cancels in post−pre).
- **Scale health**: watch `driftN`, `sN_sus`, and `sN_q < 5` (poor sample quality) to schedule
  recalibration before data degrades.
- **Device health**: `sd_fail = 1` means local logs stopped; `err_time = 1` means timestamps
  aren't trustworthy; `mem` trending down suggests a leak before a watchdog reboot.
