# AirDesk

English · [Русский](README.ru.md)

An ESP32-S3 desk monitor with a 4.2″ e-paper display. It shows indoor CO₂, temperature, humidity, 24-hour history and a 7-day forecast.

![AirDesk history screen](docs/graphs.png)

## Parts

| Qty | Part |
|---:|---|
| 1 | ESP32-S3 Super Mini, 4 MB flash |
| 1 | [WeAct 4.2″ e-paper](https://aliexpress.ru/item/1005009677805398.html?sku_id=12000049838702285), black and white, 400 × 300, SPI, with cable |
| 1 | SCD40 CO₂ sensor module |
| 1 | DHT22, 4 pins |
| 1 | 10 kΩ resistor for DHT22 |
| 1 | [CA1235 buck converter](https://aliexpress.ru/item/1005007004802146.html?sku_id=12000039021626820), 5 V to 3.3 V |
| 1 | [2-pin USB-C socket](https://aliexpress.ru/item/1005006353547160.html?sku_id=12000036865514041) |
| 2 | 6 × 6 × 5 mm momentary push buttons |
| 10 | 2 × 8 mm self-tapping screws for plastic |

You’ll also need a 5 V USB supply, wire, thin double-sided mounting tape and PLA glue.

## Wiring

The **2-pin USB-C socket powers the whole station**. Connect +5 V to both the ESP32-S3 5V pin and CA1235 IN+. Use a common ground. Verify 3.3 V at OUT+ before connecting the display and both sensors.

![Power and GPIO wiring](docs/wiring.svg)

DHT22 pins from left to right with the grille facing you and pins down: VCC, DATA, unused, GND. Connect 10 kΩ between DATA and 3.3 V.

## Print and assemble

Print [the body](enclosure/B_body.3mf) and [the controls](enclosure/Controls.3mf) once each. PLA, 0.4 mm nozzle, 0.2 mm layers, 3 walls, 15% infill, no supports. [Individual STL files](enclosure/stl) · [Exploded view](enclosure/Exploded.glb)

1. Secure the power socket with clamp 08 in base 03. Mount the ESP32-S3 components down, USB-C facing back.
2. Fit the display into frame 01 with the ribbon at the top and the cable at the bottom. Test the screen before gluing back 02 to the frame edges.
3. Insert the graph key on the left and the weather key on the right. Fit the switches into bar 05. Route wires through the centre and screw the panel to the base from below.
4. Mount the CA1235, SCD40 and DHT22 on floor 04 from left to right as viewed from the front. Keep the vents clear and screw the floor in place.

## Flash and set up

Use the **onboard USB-C port** for flashing and serial logs. With external power connected, use a USB data cable with VBUS disconnected to avoid joining two 5 V supplies.

Run these commands in the project folder with [PlatformIO](https://platformio.org/install).

```sh
pio run -e station -t upload
pio device monitor -b 115200
```

Join **AirDesk** using the password on the display. Open [192.168.4.1](http://192.168.4.1/), select your 2.4 GHz Wi-Fi, set the location and UTC offset, then save.

| Action | Result |
|---|---|
| Tap left / right | Cycle through 3, 12 and 24 hours / forecast days |
| Hold either for 2 s | Home |
| Hold right for 5 s | Settings |
| Hold both for 5 s | Forget Wi-Fi and reopen setup |

Forecast by [MET Norway](https://api.met.no/) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)). Location search by [Photon](https://github.com/komoot/photon), © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). [DejaVu Sans](LICENSE_DEJAVU).
