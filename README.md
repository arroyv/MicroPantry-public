# MicroPantry Freedge — Public Edition

**Build your own smart community pantry monitor.** Track shelf inventory by weight, watch door
activity, and log food temperatures — with an on-device dashboard and optional cloud reporting.
No coding experience required to build and run one.

Firmware: `3.0.0-public` · Board: Adafruit ESP32-S3 Feather

> This is the simplified public edition: fewer parts, easier setup.

---

## What it does

- **Knows what's on each shelf** — up to 4 load-cell scales weigh your shelves and report
  how much food was added or taken *every time the door opens and closes*
- **Watches the door** — magnetic switch wakes the device instantly on any visit
- **Checks food temperature** — optional waterproof probe for fridge installs
- **Works offline** — everything logs to an SD card; WiFi and cloud are optional extras
- **Has its own control panel** — connect with any phone or laptop, no app to install
- **Runs on battery or wall power** — sleeps between readings on battery, or monitors
  continuously when plugged in

## What you need

See the full parts list and wiring in **[docs/HARDWARE_GUIDE.md](docs/HARDWARE_GUIDE.md)**.
The short version:

| Part | Approx. cost |
|---|---|
| Adafruit ESP32-S3 Feather | $18 |
| Adalogger FeatherWing (SD + clock) + coin cell + microSD card | $12 |
| HX711 amplifier + 4 load cells (per shelf you want to weigh) | $10/shelf |
| Magnetic reed switch (door) | $3 |
| DS18B20 waterproof temperature probe *(optional)* | $10 |
| 3.7 V LiPo battery *(or run from USB power)* | $10 |

## Get started

1. **[docs/SETUP_GUIDE.md](docs/SETUP_GUIDE.md)** — install the Arduino IDE, add the board and
   libraries, flash the firmware *(step by step, with every click spelled out)*
2. **[docs/HARDWARE_GUIDE.md](docs/HARDWARE_GUIDE.md)** — wire the sensors and assemble the
   pantry *(with wiring tables; photos and videos coming to `docs/images/`)*
3. Power it on, press the **BOOT button**, join the WiFi network `PantryLogger-XXXX`
   (password `pantry123`), open **http://192.168.4.1** — and set everything up from your phone
4. Calibrate each scale with any known weight (a full water jug works great)

That's it. The device starts logging to the SD card immediately, and you can add WiFi/cloud
reporting whenever you're ready.

## Documentation

| Document | What's in it |
|---|---|
| [docs/SETUP_GUIDE.md](docs/SETUP_GUIDE.md) | Software setup from zero: Arduino IDE, board, libraries, flashing, first boot |
| [docs/HARDWARE_GUIDE.md](docs/HARDWARE_GUIDE.md) | Parts list, wiring, assembly — written for first-time builders |
| [docs/CONFIGURATION.md](docs/CONFIGURATION.md) | Every setting explained + the web control panel |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | How it works under the hood (for the curious and for contributors) |
| [docs/DATA_REFERENCE.md](docs/DATA_REFERENCE.md) | What every CSV column and cloud field means |
| [docs/CLOUD_SETUP.md](docs/CLOUD_SETUP.md) | Optional: free Azure cloud dashboard pipeline |

## Frequently asked

**Do I need all 4 scales?** No — one shelf works fine. Enable only what you wire.

**Do I need WiFi?** No. The SD card records everything; pull the card or download logs from the
control panel whenever you visit.

**Can it run a fridge (freedge)?** Yes — use the temperature probe, wall power, and enable
*Plugged-In Mode* for continuous monitoring.

**How accurate are the scales?** After calibration, changes across a door visit are accurate to
a fraction of a pound — the firmware measures *change*, which cancels out sensor drift.

**Something's not working.** Check the Troubleshooting section of
[docs/SETUP_GUIDE.md](docs/SETUP_GUIDE.md), then open an issue.

## License & community

Open hardware/software for community food programs. Fork it, build it, improve it — pull
requests welcome.

> ⚠ **License pending.** A formal open-source license (Apache-2.0 recommended) will be added
> after confirmation with the sponsoring institution. Until a `LICENSE` file exists, default
> copyright applies — contact the maintainers before redistributing.

## Acknowledgment

This material is based upon work supported by the National Science Foundation under
Grant No. **[GRANT NUMBER — TODO]**. Any opinions, findings, and conclusions or
recommendations expressed in this material are those of the author(s) and do not
necessarily reflect the views of the National Science Foundation.
