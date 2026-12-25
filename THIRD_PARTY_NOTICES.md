# Third-party notices

The prebuilt firmware image (`firmware/StopWatch-UserDemo-full-20261225.bin`) is built from
the M5Stack StopWatch-UserDemo project and bundles the following open-source components.
Each component remains under its own license; the copyright and license texts of the
original authors apply to their respective parts.

| Component | License | Notes |
|---|---|---|
| M5Stack StopWatch-UserDemo (HAL, MCUI app framework, stock apps, assets) | MIT (c) 2026 M5Stack Technology CO LTD | base project |
| mooncake, mooncake-ui, mooncake_log | MIT | UI framework / logging |
| M5GFX | MIT | graphics driver (lovyan03 / M5Stack) |
| ArduinoJson | MIT | JSON (Benoit Blanchon) |
| M5IOE1, M5PM1 | MIT | M5Stack PMIC / IO expander drivers |
| BMI270_BMM150_Sensor | MIT | sensor driver |
| esp-wifi-connect | (upstream license) | Wi-Fi provisioning helper |
| ESP-IDF | Apache-2.0 | framework |
| esp_codec_dev, esp-dsp, i2c_bus, cmake_utilities | Apache-2.0 | Espressif managed components |

The firmware image does **not** include any AGPL-licensed code: the optional `app_kkavatar`
component is excluded from this build.

Full license texts are in the upstream repositories:
- https://github.com/m5stack/M5StopWatch-UserDemo
- https://github.com/espressif/esp-idf  (and the espressif managed components)
