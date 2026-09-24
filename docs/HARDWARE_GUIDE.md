# Hardware Build Guide

Everything you need to build the monitor and install it in a pantry or fridge. Written for
first-time builders — if you can strip a wire and use a screwdriver, you can build this.

> 📷 *Each step will get photos in `docs/images/` and a video walkthrough (links TBD).
> A printable PDF version of this guide is planned — check the releases page.*

## Shopping list

| Qty | Part | Where | Notes |
|---|---|---|---|
| 1 | Adafruit ESP32-S3 Feather | adafruit.com #5323 | The brain |
| 1 | Adalogger FeatherWing | adafruit.com #2922 | SD card + clock; stacks on the Feather |
| 1 | CR1220 coin cell | anywhere | Keeps the clock alive without power |
| 1 | microSD card (≤32 GB) | anywhere | FAT32 formatted |
| 1–4 | HX711 amplifier board | ~$3 each | One per shelf |
| 4–16 | 50 kg half-bridge load cells | sold in 4-packs | Four per shelf |
| 1–2 | Magnetic reed switch (normally-open) | ~$3 | Door sensor |
| 1 | DS18B20 waterproof probe + 4.7 kΩ resistor | ~$10 | Optional: food temperature |
| 1 | 3.7 V LiPo battery (2000 mAh+) | adafruit.com | Optional: battery operation |
| — | Hookup wire, JST connectors, heat shrink | — | |
| — | Plywood or cutting boards (scale platforms) | — | Two boards sandwich the load cells |

## Wiring map

All pin numbers are GPIO numbers on the ESP32-S3 Feather.

| Connect | To GPIO | Notes |
|---|---|---|
| Adalogger | (stacks on top) | SD chip-select is GPIO 10 — no wiring needed |
| Scale 1 HX711 | DOUT → 5, SCK → 6 | Top shelf |
| Scale 2 HX711 | DOUT → 18, SCK → 17 | |
| Scale 3 HX711 | DOUT → 16, SCK → 15 | |
| Scale 4 HX711 | DOUT → 14, SCK → 8 | Bottom shelf |
| Door 1 reed switch | one leg → 11, other leg → GND | |
| Door 2 reed switch | one leg → 13, other leg → GND | Optional second door |
| DS18B20 probe | data → 12, plus 4.7 kΩ from data to 3.3 V | Red = 3.3 V, black = GND, yellow = data |
| All HX711 VCC | 3.3 V | **Not** 5 V/USB |

📷 *[Image placeholder: full wiring diagram]*
📷 *[Image placeholder: Feather + Adalogger stack]*

## Building a shelf scale

Each shelf scale is a sandwich: load cells between two rigid boards.

1. Arrange the four load cells at the corners of the bottom board, arrows (if marked) facing
   consistently. 📷 *[Image placeholder: corner placement]*
2. Wire the four cells into a Wheatstone bridge (the 4-packs include a combinator board or
   follow the E+/E−/A+/A− pattern printed on the HX711). 📷 *[Image placeholder: bridge wiring]*
3. Mount the top board so it rests only on the load-cell buttons — nothing else may touch.
4. Connect the bridge to the HX711 (E+, E−, A+, A−), and the HX711 to the Feather per the
   wiring map.
5. Keep the HX711 close to the load cells and away from the WiFi antenna; keep wires short.

🎥 *[Video placeholder: building one shelf scale start-to-finish]*

## Mounting the door sensor

1. Screw/stick the reed switch to the frame and the magnet to the door, aligned within ~1 cm
   when closed. 📷 *[Image placeholder: alignment]*
2. Run the two switch wires to GPIO 11 and GND. Orientation doesn't matter.
3. Test from the control panel: door open should flip the DOOR banner immediately.

## Installing the temperature probe (fridge builds)

1. Route the waterproof probe into the fridge cavity — through the door gasket corner or an
   existing grommet. 📷 *[Image placeholder: gasket routing]*
2. Place the tip in a small bottle of water or propylene glycol on a middle shelf — this reads
   *food* temperature rather than air, which swings on every door open.
3. Don't forget the 4.7 kΩ resistor between the data line and 3.3 V.

## Powering it

- **Battery pantry**: plug the LiPo into the Feather's JST port. The default firmware
  sleep/wake cycle gives multi-day battery life; add a small solar/USB top-up if available.
- **Fridge / wall power**: any USB-C supply. Enable **Plugged-In Mode** in the control panel
  for continuous monitoring. The battery (if attached) becomes an automatic backup.

## Enclosure notes

- The electronics must live **outside** a fridge cavity (condensation kills boards); only the
  probe goes inside. For dry pantries, any ventilated box works.
- Give strain relief to every cable that crosses a hinge or gets bumped by users.
- Leave the BOOT button reachable — it's how volunteers open the control panel.

🎥 *[Video placeholder: full pantry installation walkthrough]*

## Sanity checklist before closing it up

- [ ] Control panel **Self-Test** shows green for SD, RTC, every enabled scale, battery
- [ ] Door open/close appears in the panel within a second
- [ ] Each scale reads ~0 empty and tracks a known weight after calibration
- [ ] Serial monitor (if connected) shows no repeated error lines
- [ ] SD card contains `/logs/YYYYMMDD.csv` after a few minutes
