# ePaper Weather Station

English · [Russian](README.ru.md)

An ESP32-S3 desk monitor with a 4.2″ e-paper display. It shows indoor CO₂, temperature, humidity, 24-hour history and a 7-day forecast.

![ePaper Weather Station history screen](docs/graphs-en.png)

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

Open [epaper-weather-station.3mf](enclosure/epaper-weather-station.3mf) **as a project** in Bambu Studio. All eight parts fit on one plate. Keep the saved supports for the button bar (`05_keybar`).

[Assembled view](enclosure/assembled.stl) · [Exploded view](enclosure/exploded.stl) · [Individual parts](enclosure/stl)

1. Secure the power socket with clamp 08 in base 03. Mount the ESP32-S3 components down, USB-C facing back.
2. Fit the display into frame 01 with the ribbon at the top and the cable at the bottom. Test the screen before gluing back 02 to the frame edges.
3. Insert the graph key on the left and the weather key on the right. Fit the switches into bar 05. Route wires through the centre and screw the panel to the base from below.
4. Mount the CA1235, SCD40 and DHT22 on floor 04 from left to right as viewed from the front. Keep the vents clear and screw the floor in place.

## Flash the firmware

1. [Download the project ZIP](https://github.com/alexshemr/epaper-weather-station/archive/refs/heads/main.zip) and extract it.
2. Install [Visual Studio Code](https://code.visualstudio.com/). Open **Extensions** (Ctrl+Shift+X on Windows), search for **PlatformIO IDE** by PlatformIO and click **Install**. Wait for setup to finish. Restart VS Code if prompted.
3. Choose **File → Open Folder…** and select the extracted **epaper-weather-station-main** folder. You should see `platformio.ini` and `src` side by side in Explorer. If you see only another folder, open it one level deeper. The board and libraries are already configured.
4. Power the station through the 2-pin socket. Connect the computer to the **USB-C port on the ESP32-S3**. With external power connected, use a data cable with the 5 V line (VBUS) disconnected to avoid joining two power sources.
5. Click the **PlatformIO** alien icon on the left. Under **Project Tasks → station → General**, click **Upload**. The first run downloads the toolchain and libraries, builds the firmware and writes it to the board. **Build** alone only compiles it.
6. Wait for **SUCCESS** in the terminal. If the screen stays unchanged, press **RESET** on the ESP32-S3. On first boot, press the **left button for English** or the **right button for Russian**. The station remembers your choice after power loss and Wi-Fi resets. If Wi-Fi is already configured, the station will reconnect.

**Upload stuck at Connecting…?** Close Serial Monitor. Hold **BOOT**, press and release **RESET**, then release **BOOT**. Retry **Upload** and press **RESET** when it finishes. If no port appears, check that the cable carries data and is plugged into the board.

<details>
<summary>PlatformIO CLI and serial logs</summary>

Run in the folder containing `platformio.ini`. The last command opens the serial monitor.

```sh
pio device list
pio run -e station -t upload
pio device monitor -b 115200
```

</details>

## Room history

One sample per minute, up to 24 hours. The first graph starts at 15 minutes and expands to 3 hours. The other views cover 12 and 24 hours.

After time sync, the station saves a snapshot every 15 minutes in a dedicated 512 KiB LittleFS partition named `history`. Use **Upload** over USB for the first upgrade to install the new partition table. A restart restores the newest valid copy and leaves gaps for missing minutes. The latest unsaved interval is lost on power failure. Before the first time sync after boot, new samples are held in RAM only. Do not erase flash or upload a filesystem image if you want to keep history.

## Wi-Fi settings and controls

If no network is configured, join **ePaper Weather Station** using the password on the display. Open [192.168.4.1](http://192.168.4.1/), select your 2.4 GHz Wi-Fi, set the location and UTC offset, then save.

**Open the web panel at any time.** Connect your phone to the same Wi-Fi network as the station. Hold the right button for 5 seconds. Scan the QR code or open the displayed IP address in a browser and enter the 8-digit code.

- **Change the language.** Choose **English** or **Russian** in the **Language** menu. The display and web panel update immediately. Your custom location name stays as entered.
- **Change the display title only.** Select **Keep current location** and edit **Display title** (up to 12 characters).
- **Change the forecast location.** Under **Source**, search by address or enter coordinates. Check the title and UTC offset.

For title or location changes, tap **Save**. Your Wi-Fi settings stay unchanged.

| Action | Result |
|---|---|
| Tap left / right | Cycle through 3, 12 and 24 hours / forecast days |
| Hold either for 2 s | Home |
| Hold right for 5 s | Settings |
| Hold both for 5 s | Forget Wi-Fi and reopen setup |

Forecast by [MET Norway](https://api.met.no/) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)). Location search by [Photon](https://github.com/komoot/photon), © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). [DejaVu Sans](LICENSE_DEJAVU).
