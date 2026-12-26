# m5stopwatch-app-sensors — M5Stack StopWatch app

**Website:** [m5stopwatch-apps.web.app/apps/sensors](https://m5stopwatch-apps.web.app/apps/sensors) · **GitHub Pages mirror:** [stefpappas.github.io/…/apps/sensors.html](https://stefpappas.github.io/m5stopwatch-apps-site/apps/sensors.html)

See all seven apps, screenshots and articles: [m5stopwatch-apps.web.app](https://m5stopwatch-apps.web.app) — source of the site: [m5stopwatch-apps-site](https://github.com/stefpappas/m5stopwatch-apps-site)


Sensors live dashboard for the M5Stack StopWatch (C152): opening the app raises the open Wi-Fi AP **M5LIVE** and serves a web page at `http://192.168.4.1`. The page has one card per sensor with a toggle switch — accelerometer (x/y/z + live graph), gyroscope (x/y/z + graph), microphone (level dBFS, peak, 64-point oscilloscope, **Listen to mic** live audio playback and **Record** to WAV download), battery level / charging, touch coordinates, buttons A/B and uptime. `/data` JSON is polled every 150 ms; mic audio is streamed as 22.05 kHz 16-bit mono PCM on port 81 (`/audio`) and played/recorded in the browser with Web Audio. The watch screen shows a LIVE pill and live values.

**Device:** M5Stack StopWatch C152 (ESP32-S3R8, 16 MB flash, 8 MB PSRAM, 466x466 AMOLED, BMI270 IMU, CST820 touch, ES8311 codec + mic, Wi-Fi/BLE).
**Framework:** [M5Stack M5StopWatch-UserDemo](https://github.com/m5stack/M5StopWatch-UserDemo) V1.0 (MCUI / mooncake-ui), ESP-IDF v5.5.x.

## Hardware

Wi-Fi SoftAP M5LIVE + built-in IMU, microphone, touch, buttons, PMIC battery info. Only one audio listener at a time.

## Screenshots

<img src="screenshots/sensors.png" width="230" alt="Sensors watch screen while the page is live">

## What is in this repo

```
├── app/app_sensors/             → copy to `main/apps/app_sensors/` of StopWatch-UserDemo
├── required-hal/          → HAL additions this app needs (copy over `main/hal/` if your project is unmodified upstream)
├── assets/images/         → copy the icon to `main/assets/images/`
├── sdkconfig.defaults.snippet → append these lines to `sdkconfig.defaults`
├── webpage/sensors-page.html   → the web page this app serves (reference copy; the firmware serves the raw string in `main/apps/app_sensors/sensor_web.cpp` — edit it there and rebuild)
├── LICENSE
└── README.md
```

## Install into StopWatch-UserDemo

1. Copy `app/app_sensors` into `main/apps/app_sensors`.
2. Copy any `common/` items into `main/apps/common/`.
3. Copy any `assets/images/*.pam` into `main/assets/images/`.
4. Add the icon name to the `images` list in `tools/asset_baker/assets.cmake` (e.g. `icon_sensors`).
5. In `main/apps/apps.h` add: `#include "app_sensors/app_sensors.h"`.

6. **HAL**: copy `required-hal/*` into `main/hal/` (these are the upstream files plus this app's additions: hal.h, hal_network.cpp). If you have your own changes there, merge only the added functions.
6. In `main/main.cpp` add: `GetMooncake().installApp(std::make_unique<AppSensors>());`
7. Build and flash (ESP-IDF v5.5.x):

```bash
idf.py -DIDF_TARGET=esp32s3 build
esptool.py --chip esp32s3 -p <PORT> -b 921600 write-flash 0x20000 build/StopWatch-UserDemo.bin
```

8. **sdkconfig**: append `sdkconfig.defaults.snippet` to `sdkconfig.defaults` (see file).

## Ready-to-flash firmware

The full firmware image (one flash, all custom apps) lives in its own repo:
**[m5stopwatch-firmware](https://github.com/stefpappas/m5stopwatch-firmware)**.

```bash
git clone https://github.com/stefpappas/m5stopwatch-firmware
esptool.py --chip esp32s3 -p <PORT> -b 921600 write-flash 0x20000 m5stopwatch-firmware/firmware/StopWatch-UserDemo-full-20261227.bin
```

Flash the app partition at `0x20000` — bootloader, partition table and NVS of the watch stay untouched.
After flashing open the launcher and pick the app. Bundled third-party libraries and their licences:
see `THIRD_PARTY_NOTICES.md` (the image is built without the AGPL-licensed `app_kkavatar`).

## Web page

`webpage/sensors-page.html` is the page this app serves (extracted from the `R"SENSHTML(...)SENSHTML"` raw string in
`main/apps/app_sensors/sensor_web.cpp`). The firmware serves that string directly — to change the page edit it there and
rebuild. To open it on a phone: connect to the watch's Wi-Fi AP and browse to `http://192.168.4.1`.

## Notes

- Only one Grove unit can be powered at a time (Grove power is switched per app).
- Touch gestures: swipe left/right or A/B for pages, swipe up/down to scroll; hold A+B to exit (as in the other apps of the firmware).

## License

MIT — see [LICENSE](LICENSE) (Copyright (c) 2026 stefpappas and M5Stack Technology CO LTD).

## Support the project

- ♥ **GitHub Sponsors:** https://github.com/sponsors/stefpappas
- ☕ **Ko-fi:** https://ko-fi.com/watchapps
- **Parts used / affiliate links:** https://m5stopwatch-apps.web.app/apps/sensors (buying through them supports development at no extra cost)
