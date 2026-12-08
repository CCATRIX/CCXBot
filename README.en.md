# CCXBot

**English** · [Español](README.md)

A desk companion with a face. Firmware for the **Waveshare ESP32-S3-Touch-AMOLED-1.75**, a board with a round 466×466 AMOLED touch screen. It has eyes that react, a clock, the weather with official alerts, a pomodoro timer and notifications, and it turns its screen off when nobody is around.

<p align="center">
  <img src="docs/img/foto-cara.jpg" height="300" alt="CCXBot on the board, eyes on">
  &nbsp;
  <img src="docs/img/caras.gif" height="300" alt="CCXBot's expressions">
</p>

## Screens

Swipe left and right to move along the row. The face is the home screen, and the BOOT button always takes you back to it.

| Status | Face | Pomodoro |
|:---:|:---:|:---:|
| <img src="docs/img/estado.png" width="220"> | <img src="docs/img/cara.png" width="220"> | <img src="docs/img/pomodoro.png" width="220"> |
| **Clock** | **Weather: now** | **Weather: next days** |
| <img src="docs/img/reloj.png" width="220"> | <img src="docs/img/tiempo-ahora.png" width="220"> | <img src="docs/img/tiempo-dias.png" width="220"> |

- **Status:** version, Wi-Fi and IP, signal, time, battery, power source and memory.
- **Face:** animated eyes (see below). A long press opens **Settings**: brightness, volume, Wi-Fi, time zone and restart. Swiping down from the top opens the **notification center**.
- **Pomodoro:** 25 min of work, 5 min breaks and a 15 min long break every 4 pomodoros, all configurable. While it runs, a thin ring around the edge shows the progress on every screen. When work ends, the break starts by itself. When a break ends, it waits for you to start the next pomodoro. The screen stays on during a work session.
- **Clock:** time, date, and the current temperature and humidity.
- **Weather:** forecast from [MET Norway](https://api.met.no/) with icons drawn on the device, plus the next days. [Meteoalarm](https://meteoalarm.org/) warnings for your area arrive as notifications. Colors follow the weather: blue rain and snow, and the temperature in blue when it is cold and in orange when it is hot.

<p align="center"><img src="docs/img/pomodoro-en-marcha.png" width="220" alt="Pomodoro running"></p>

After 60 s without touching the screen, it goes back to the face.

## The face

| Expression | When |
|---|---|
| `neutral` | At rest: it blinks and looks around |
| `happy` | When you touch it |
| `surprised` | On waking up, with a warning notification, or when a pomodoro phase ends |
| `sad` | With an unread urgent notification or a low battery |
| `dizzy` | When you shake it, with a dizzy sound |
| `focused` | During a pomodoro work session |
| `bored` | After 5 min without interaction |
| `sleepy` | After 15 min without interaction, with the brightness lowered |

The eyes follow the tilt of the board. A colored dot at the top shows there are unread notifications. To protect the AMOLED, the face never stays still: the eyes blink and move, and the whole face shifts a few pixels every 2 min (this is in the spec; how long each pixel stays lit has not been measured).

## Presence and night mode

- The screen turns off after 10 min in `sleepy` (25 min without interaction in total).
- It turns on when you touch it, press the button, move it, when a notification arrives or, while it is off, with sustained sound (for example, talking to it). While the screen is on, sound does not keep it on, so a TV in the room does not stop it from turning off.
- **Night** (00:00–07:00 by default): the screen turns off after 2 min, sound does not wake it, and information notifications wait silently. When the night ends, the screen turns back on by itself.
- The microphone only measures the sound **level**. Audio is never recorded and never leaves the device.

## Network, time and notifications

- **Wi-Fi:** with no saved network, the device opens its own network and shows a QR code. Scan it with your phone and choose your Wi-Fi in the portal.
- **Time:** synced by NTP and kept in the RTC, so it survives without a network. The time zone is chosen in Settings.
- **Notifications:** three priorities (information, warning and urgent), each with its own color, banner, tone and face reaction. They are stored in flash, so they survive a restart, and are listed in the notification center.

## Install without building

[Releases](https://github.com/CCATRIX/CCXBot/releases) has the firmware ready to flash with [esptool](https://github.com/espressif/esptool):

```bash
pip install esptool
# First install: full image at 0x0 (erases saved settings)
esptool.py --chip esp32s3 -b 460800 write_flash 0x0 ccxbot-vX.Y.Z-full.bin
# Update: from the unzipped folder (keeps saved settings)
esptool.py --chip esp32s3 -b 460800 write_flash @flash_args
```

## Build and flash

Requires ESP-IDF **v5.5.5**:

```bash
mkdir -p ~/esp && cd ~/esp
git clone -b v5.5.5 --recursive https://github.com/espressif/esp-idf.git
./esp-idf/install.sh esp32s3

. ~/esp/esp-idf/export.sh
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

On Linux, if you cannot access the serial port: `sudo usermod -aG dialout $USER` and log in again.

Host tests for the pure logic: `make -C tests/host`.

## Console

A console is available over the USB serial port (`help` lists the commands). The most useful ones:

| Command | What for |
|---|---|
| `location <lat> <lon> [name]` | Weather location |
| `alerts <country> <zone>` | Meteoalarm warning zone (`alerts off` to remove it) |
| `presence` · `presence set <key> <value>` | Presence status and settings: screen-off delay, night, microphone and motion sensitivity |
| `pomodoro` · `pomodoro set <key> <value>` | Pomodoro status, commands and durations |
| `face <expression> [s]` | Show an expression |
| `tile <n>` · `snap` | Switch screen and capture it (`tools/snap.py` saves it as PNG) |
| `screen on\|off` · `mem` · `weather` | Screen, memory and weather status |

## The board

<p align="center"><img src="docs/img/foto-trasera.jpg" width="480" alt="Back of the Waveshare ESP32-S3-Touch-AMOLED-1.75, with a speaker connected"></p>

Everything CCXBot does comes from what this board already has. The only addition is a speaker:

| Block | Chip | What CCXBot uses it for |
|---|---|---|
| SoC | ESP32-S3R8: dual core at 240 MHz, Wi-Fi and BLE, **8 MB PSRAM** | The whole firmware. PSRAM holds the LVGL memory and the weather downloads |
| Flash | 16 MB | Firmware, settings, saved notifications and the weather cache |
| Display | 1.75" 466×466 AMOLED, CO5300 over QSPI | The screens and the face. On an AMOLED, black is a pixel turned off, so the face is orange on black |
| Touch | CST9217 | Navigating, waking up and making the face react |
| IMU | QMI8658 | The eyes follow the tilt, shaking makes the face dizzy, and moving the board wakes it |
| Microphones | ES7210 (two microphones) | Waking up by voice. Only the level is measured |
| Audio | ES8311 and amplifier | Notification and pomodoro tones and the dizzy sound, all generated in firmware |
| RTC | PCF85063 | Keeps the time without a network |
| PMU | AXP2101 | Optional LiPo battery: charging, level and low-battery warning (not yet tested with a battery) |
| microSD | SDMMC | Not used yet |
| USB-C | Native USB | Flashing and the console |

### Body or case

The board can use the Waveshare case or sit inside a 3D-printed body. 3D models can be found on marketplaces such as MakerWorld, Printables, Thingiverse or Cults3D.

More details:
- [`docs/hardware.md`](docs/hardware.md): pins, I2C addresses and quirks found during development (in Spanish).
- [Waveshare product page](https://www.waveshare.com/product/esp32-s3-touch-amoled-1.75.htm) and the [official repo with examples and schematic](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75).
- [ESP32-S3 datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf) (Espressif).

Stack: ESP-IDF 5.5.5, the [official Waveshare BSP](https://components.espressif.com/components/waveshare/esp32_s3_touch_amoled_1_75) and LVGL 9.4.

## How it is developed

With **spec-anchored SDD**: every feature has its spec in [`specs/`](specs/), with requirements and acceptance criteria, and the code cites the requirement it implements. The specs and docs are in Spanish; the device UI is in English. Method in [`docs/metodologia-sdd.md`](docs/metodologia-sdd.md), plan in [`docs/vision.md`](docs/vision.md) and decisions in [`docs/adr/`](docs/adr/).

## License

MIT (see `LICENSE`). Third-party dependencies, downloaded by the Component Manager and not included in the repo: ESP-IDF (Apache-2.0), the Waveshare BSP (Apache-2.0) and LVGL (MIT). `components/pmu` uses the register map from XPowersLib (MIT), credited in its header.

Included in the repo:
- `main/fonts/`: fonts generated from **IBM Plex Sans** (IBM) and **Space Grotesk** (Florian Karsten), both under the SIL OFL 1.1 (their licenses sit next to them).
- `components/clock/tz_db.c`: table generated from [posix_tz_db](https://github.com/nayarsystems/posix_tz_db) (MIT, Nayar Systems).
- `components/dns_server/`: copy of the ESP-IDF captive portal example (Unlicense or CC0-1.0).
