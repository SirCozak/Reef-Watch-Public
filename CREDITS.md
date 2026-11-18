# Credits and third-party licences

Reef Watch is © 2026 SirCozak and is licensed under the [GNU GPL v3.0](LICENSE). The case designs in `case/` are licensed under [CC BY-NC-SA 4.0](case/LICENSE.md).

The firmware is built with, and the prebuilt firmware files contain, the following software. Each keeps its own licence; their source code is available at the links below.

| Component | Version | Licence | Source |
|---|---|---|---|
| Arduino-ESP32 core | 2.0.17 | LGPL-2.1 (core), Apache-2.0 (ESP-IDF) | https://github.com/espressif/arduino-esp32 |
| ESP-IDF (via Arduino-ESP32) | 4.4 | Apache-2.0 | https://github.com/espressif/esp-idf |
| LVGL | 8.3.11 | MIT | https://github.com/lvgl/lvgl |
| LovyanGFX | 1.1.16 | FreeBSD (BSD-2-Clause) | https://github.com/lovyan03/LovyanGFX |
| ArduinoJson | 7.2.1 | MIT | https://github.com/bblanchon/ArduinoJson |
| WireGuard-ESP32 | 0.1.5 | BSD-3-Clause | https://github.com/ciniml/WireGuard-ESP32 |
| Barlow Condensed font | – | SIL Open Font Licence 1.1 | https://github.com/jpt/barlow |
| Inter font | – | SIL Open Font Licence 1.1 | https://github.com/rsms/inter |

The fonts are converted to LVGL bitmap fonts (`src/fonts/`); the conversions are covered by the same Open Font Licence.

**LGPL note:** the complete source of Reef Watch is in this repository, so you can rebuild the firmware against a modified Arduino-ESP32 core with PlatformIO (`platform` in `platformio.ini`).

**Red Sea local API:** the device endpoints and field names were first documented by the open-source Home Assistant integration [ha-reefbeat-component](https://github.com/Elwinmage/ha-reefbeat-component) by Elwinmage. No code from it is used.

Red Sea, ReefBeat, ReefControl, ReefATO, ReefDose, ReefMat, ReefRun, ReefLED and ReefWave are trademarks of Red Sea. Waveshare is a trademark of Waveshare Electronics. Reef Watch is not affiliated with either company.
