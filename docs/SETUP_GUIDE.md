# Software Setup Guide (from zero)

This guide takes you from a blank computer to a running device. No Arduino experience needed.
Budget about 45 minutes the first time.

> 📷 *Screenshots for each step will live in `docs/images/`. Video walkthrough: link TBD.*

## Step 1 — Install the Arduino IDE

1. Download **Arduino IDE 2.x** from https://www.arduino.cc/en/software (Windows/Mac/Linux)
2. Install and open it

## Step 2 — Add ESP32 board support

1. Open **File → Preferences** (Mac: **Arduino IDE → Settings**)
2. In *Additional boards manager URLs*, paste:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. Open **Tools → Board → Boards Manager**, search **esp32**, install **esp32 by Espressif
   Systems** (this takes a few minutes)
   > **Use version 3.3.13, not 4.0.0.** Pick it from the version dropdown before clicking
   > *Install*. The firmware does not compile on 4.0.0, which removed a file the Azure code
   > needs (`mbedtls/sha256.h`).
4. Select your board: **Tools → Board → esp32 → Adafruit Feather ESP32-S3 No PSRAM**
   (or the PSRAM variant matching your board — it's printed on the Feather)

## Step 3 — Install libraries

Open **Tools → Manage Libraries** and install each of these (search by name, click *Install*,
accept "install all dependencies" when offered):

| Library | Author | Used for |
|---|---|---|
| `RTClib` | Adafruit | Real-time clock |
| `ArduinoJson` | Benoît Blanchon | Config files |
| `HX711 Arduino Library` | Bogdan Necula | Scales |
| `OneWire` | Paul Stoffregen | Temperature probe bus |
| `DallasTemperature` | Miles Burton | DS18B20 probe |
| `Adafruit MAX1704X` | Adafruit | Battery gauge |
| `Adafruit LC709203F` | Adafruit | Battery gauge (older Feathers) |
| `PubSubClient` | Nick O'Leary | Cloud MQTT *(needed even if you skip the cloud)* |
| `Azure SDK for C` | Microsoft | Cloud auth *(needed even if you skip the cloud)* |

## Step 4 — Prepare the SD card

1. Format a microSD card (32 GB or smaller works best) as **FAT32**
2. That's it — no files needed. The device creates everything on first boot.

## Step 5 — Flash the firmware

1. Download or `git clone` this repository
2. Open `MicroPantryFreedge.ino` in the Arduino IDE (it will open all the other files as tabs)
3. Plug the Feather in via USB-C and pick its port under **Tools → Port**
   - *Board not showing up?* Hold the **BOOT** button, tap **RESET**, release BOOT — this
     forces the bootloader — then try again
4. Click **Upload** (the → arrow) and wait for "Done uploading"
5. Open **Tools → Serial Monitor** at **115200 baud** — you should see:
   ```
   === BOOT STARTING ===
   >> [1/5] Initializing SD Card...
   ✓ SD mounted on Pin 10
   ...
   ✓ Boot Complete. Entering Loop...
   ```

## Step 6 — First configuration (from your phone)

1. Press the **BOOT button** once — the device starts its own WiFi network
2. On your phone, join **`PantryLogger-XXXX`**, password **`pantry123`**
3. A control panel should pop up automatically; if not, browse to **http://192.168.4.1**
4. In **Settings**:
   - Give the device a name
   - Enable the sensors you actually wired (scales, doors, temperature probe)
   - Optionally enter your home/site WiFi so it can sync the clock and upload
5. Save (the device reboots)

## Step 7 — Calibrate the scales

For each shelf, from the control panel's **Scale Calibration Tools**:

1. **Empty the shelf** completely
2. First time only: place a known weight (e.g. a 10 lb bag or a gallon jug = 8.3 lb),
   type the weight, press **Calibrate Selected**
3. Remove the weight, press **Zero Selected Scale**
4. Check the live reading matches reality — done

## Step 8 — Choose the power mode

| Your setup | What to do |
|---|---|
| Battery-powered pantry | Nothing — the default sleep/wake mode is right |
| Wall-powered (fridge/freedge) | In Settings, enable **Plugged-In Mode** for continuous monitoring |

When you're done with the control panel, press **Finish & Resume** (or the BOOT button again)
to return to normal operation.

---

## Troubleshooting

| Problem | Fix |
|---|---|
| Upload fails / port missing | Bootloader trick: hold BOOT, tap RESET, release BOOT, retry |
| `X SD Failed` at boot | Reseat the card; confirm FAT32; try another card |
| Times show 1970 | Enter WiFi credentials so the clock can sync once (the coin-cell clock keeps it after that) |
| Scale reads `--` or 0 | Enable it in Settings; check DOUT/SCK wiring; run **Self-Test** from the panel |
| Scale reading drifts or jumps | Recalibrate; check the load cell wiring is snug and strain-relieved |
| Door always shows OPEN | Check the reed switch is wired between the door pin and GND, and the magnet aligns when closed |
| Red `SD CARD FAILURE` banner | The card stopped accepting writes — reseat or replace it |
| WiFi won't connect | Open networks: leave the password blank. Captive-portal networks (hotel-style) are not supported |

Still stuck? Open a GitHub issue with your serial monitor output.
