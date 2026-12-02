# Reef Watch

A dedicated screen for **Red Sea ReefBeat** aquariums. Reef Watch talks to your ReefBeat devices directly over your home Wi-Fi – no cloud login, no Home Assistant, no internet needed – so it keeps working when ReefBeat or your internet is down.

| Edition | Hardware | What it does |
|---|---|---|
| **Reef Watch Lite** | Waveshare ESP32-S3-Touch-LCD-1.28 (240×240 round touch) | Shows everything at a glance: probes, ATO, dosing, ReefMat, pumps, power, lights, flow |
| **Reef Watch Pro** | Waveshare ESP32-S3-Touch-LCD-7 (800×480 touch) | The same dials, plus **local control**: routines (Coral feeding, Water change, your own), on/off for every device and socket, resume skimmer / ATO |

**Supported devices:** ReefControl (Pro), ReefATO+, ReefDose (up to two), ReefMat, ReefRun, ReefControl Power, ReefLED G2, ReefWave.

<p align="center"><img src="case/pro/preview/front.png" alt="Reef Watch Pro in its case" width="420"> <img src="case/lite/preview/preview.png" alt="Reef Watch Lite in its case" width="300"></p>

Reef Watch is **free and open source**. If it's useful to you, you can [support its development on GitHub Sponsors](https://github.com/sponsors/SirCozak) – thank you!

> [!IMPORTANT]
> **Use at your own risk.** Reef Watch is a hobby project, provided without any warranty (see [LICENSE](LICENSE)). The **Pro can switch your equipment off and on** – heaters, pumps, UV, ozone, dosing. Always keep your own safeguards (heater controller, alarms, the ReefBeat app) and check your tank after using routines or controls. It is not a replacement for the ReefBeat app or for looking at your tank.
>
> Reef Watch is **not affiliated with, endorsed by or supported by Red Sea**. "Red Sea", "ReefBeat" and the device names are Red Sea's trademarks and are used here only to say which devices it works with. It uses the devices' unofficial local interface, which Red Sea could change at any time.

<!-- downloads:start -->
## Install

**Easiest – in your browser:** plug the board into your computer by USB and open the **[Reef Watch installer](https://sircozak.github.io/Reef-Watch-Public/)** in Chrome or Edge. No software to install.

Or download the firmware from the [latest releases](../../releases) and flash the *full image* at address 0x0 with any ESP32 flashing tool.

| Product | Latest version | Firmware |
|---|---|---|
| **Reef Watch Lite** | [2.0.29](../../releases/tag/v2.0.29) | [update file](../../releases/download/v2.0.29/reefwatch-lite-2.0.29.bin) &middot; [full image](../../releases/download/v2.0.29/reefwatch-lite-2.0.29-full.bin) |
| **Reef Watch Pro** | [1.0.28](../../releases/tag/pro-v1.0.28) | [update file](../../releases/download/pro-v1.0.28/reefwatch-pro-1.0.28.bin) &middot; [full image](../../releases/download/pro-v1.0.28/reefwatch-pro-1.0.28-full.bin) |
<!-- downloads:end -->

**Then:** join the setup Wi-Fi the screen shows – **ReefWatch-Setup** (Lite) or **ReefWatchPro-Setup** (Pro), password `reefsetup` – enter your home Wi-Fi, open `http://reefwatch.local/` (Lite) or `http://reefwatchpro.local/` (Pro), press **Scan network for devices** and save. **Set your own update password** under *Passwords* (every unit starts with `reefota`). Later updates install over Wi-Fi from the settings page.

**Manuals:** [Reef Watch Lite](docs/USER_MANUAL.md) ([PDF](docs/Reef-Watch-User-Manual.pdf)) &middot; [Reef Watch Pro](docs/pro/PRO_USER_MANUAL.md) ([PDF](docs/pro/Reef-Watch-Pro-User-Manual.pdf)). Every change is in the [changelog](CHANGELOG.md).

## What you need

- **Lite:** a [Waveshare ESP32-S3-Touch-LCD-1.28](https://www.waveshare.com/esp32-s3-touch-lcd-1.28.htm), a USB-C cable and power supply, and optionally the printed case (3 × M2×8 screws).
- **Pro:** a [Waveshare ESP32-S3-Touch-LCD-7](https://www.waveshare.com/esp32-s3-touch-lcd-7.htm) (the touch version), a USB-C cable and power supply, and optionally the printed case (4 × M3×14 button-head screws, 4 × 10 mm rubber feet).
- ReefBeat devices on the same Wi-Fi network (2.4 GHz). Giving them fixed addresses in your router is recommended.

**Using it away from home:** both editions can connect back to your home network over WireGuard (set up a WireGuard client on your router and paste its config on the settings page). See the manuals.

---

## Reef Watch Lite – what it shows

Swipe between pages, or let it auto-rotate (10 s per page by default). Pages for devices you don't have can be switched off on the settings page.

| Page | Shows |
|---|---|
| Home | Clock, water temperature, pH, salinity and a status ring with the most important alert |
| Temperature, pH, Salinity, ORP | Arc gauge with your ReefBeat target band, 24 h average, calibration due date (pH and salinity). Salinity to 4 decimal places |
| ReefATO+ | Reservoir level, days left, today's top-up, mode or fault |
| ReefDose (×2) | Per head: dosed today vs target and days left. Supplement names from ReefBeat (shortened to fit), Red Sea or custom colours |
| ReefMat | Days and metres of fleece left, usage |
| Pumps | Return pump and skimmer state, speed, overskim guard |
| Power | Each socket's state and watts, 24 h averages, daily kWh |
| Lights | Program, colour temperature (the ring follows LED 1's live kelvin), cloud cover by day, real moon phase by night |
| Flow | Wave program; the ring is split into forward (green) and reverse (red) run times, with arrows showing the current direction and time left |
| System | IP, Wi-Fi, devices online, firmware version. Hold 10 s for the reset menu |

**Alerts:** readings outside your ReefBeat ranges, leaks, skimmer cup full, pumps stopped, ATO faults, empty dosing containers, finished fleece and devices offline. Only things that need action stop the rotation; warnings turn the ring amber.

**Probes:** a probe switched off in ReefBeat is detected (no false alarm, page skipped). Water temperature falls back automatically through pH/Temp → Salinity/Temp → ReefATO+ → ReefControl Power; the order can be changed on the settings page.

---

## Reef Watch Pro – what it does

**Dashboard.** The dials are the Lite's own pages (same code, so they always match), six per screen on two screens:
screen 1 temperature, pH, salinity, ORP, dosing, power; screen 2 lights, flow, pumps, ATO, ReefMat, system.
Swipe between screens or let it auto-rotate (20 s; pauses for a minute after a touch, holds on a screen with a problem
that needs you). The top bar shows the time, devices online and the most important alert – including
"see screen 2" when the problem is on the other screen (tap the bar to go there).

**Tap a dial** for its full-size live page and its controls. Every control needs a 2-second hold (heater 5 s):

| Dial | Controls |
|---|---|
| Power | Every ReefControl Power socket on/off, named by its label |
| Pumps | Return pump on/off, skimmer on/off, Resume skimmer (after a full cup) |
| ATO | ReefATO+ on/off, Resume after a stop |
| Dosing, ReefMat | On/off |
| Lights, Flow | Each ReefLED / ReefWave on/off |
| System | Your **routines** (Coral feeding, Water change...): Start, then Finished / End now |

**Routines** (edited at `http://reefwatchpro.local/routines`, up to 5): each item is off for a number of minutes or until
you press **Finished**, and comes back its own number of minutes after the return pump has been confirmed running
(0 = with it). The return pump always comes back first. Supplied routines:
*Coral feeding* – return pump 30 min; skimmer, UV, ozone 45 min and 15 min after the return pump.
*Water change* – all until Finished; heater back with the return pump, ReefWaves +5 min, skimmer, UV, ozone, ATO and
ReefDose +15 min (the ReefDose makes up its missed doses itself). A running routine is saved to flash and carried on
after a restart; progress is shown under its button and in the top bar.

**Safety rules:** turning something back on restores exactly what it was before (e.g. ozone back to ORP control);
skimmer, UV and ozone can't be turned on while the return pump is off; a running routine locks the items it controls;
anything switched off from the Pro is labelled "switched off from Reef Watch" and listed in the top bar until it's back on.
Device control code is only built into the Pro – the Lite firmware can't send commands.

---

## 3D-printed cases

Free to print for your own use under [CC BY-NC-SA 4.0](case/LICENSE.md). PETG recommended, no supports needed.

### Reef Watch Lite (1.28" round)
`case/lite/reefwatch_lite_case.py` is the CadQuery source for the 3D-printed case (shell, back cover, stand).
Ready-to-print files (STL + STEP) are in `case/lite/print/` with notes in `PRINTING.md`; previews are in `case/lite/preview/`.
Print in PETG; fixed with 3 × M2×8 screws.

### Reef Watch Pro (7")
`case/pro/reefwatch_pro_case.py` builds a one-piece case (glass sits flush, 4 × M3 × 14 button-head screws into the panel's
own bosses, vents), a snap-in USB cover that traps the cable and gives access to the TF card, a snap-in service hatch for
the BOOT/RESET buttons and slide switch, and a landscape desk stand with a 15° tilt. Print files and assembly notes are in
`case/pro/print/`; previews in `case/pro/preview/`.

---

## Building from source

1. Install **PlatformIO** (VS Code extension or `pip install platformio`).
2. Plug the board in by USB-C and run:
   ```
   pio run -e lite -t upload     # Reef Watch Lite
   pio run -e pro  -t upload     # Reef Watch Pro
   pio device monitor            # optional: serial log at 115200
   ```
3. If the upload doesn't start, hold **BOOT**, tap **RESET**, release BOOT and try again.

**Pro first flash:** use the USB-C port marked **UART** with the small UART switch set to **UART1**. On a new board, hold **BOOT**, tap **RST**, release BOOT before the first upload (the buttons are on the board's bottom edge). After that, updates go over Wi-Fi.

**Over-the-air from PlatformIO:** set `upload_port` in the `lite-ota` / `pro-ota` environments of `platformio.ini` to your unit's address and `--auth=` to your update password, then `pio run -e lite-ota -t upload`.

A change for one edition must never break the other: build both before sending a pull request.

## Project layout

```
platformio.ini            build environments: lite, lite-ota, pro, pro-ota
include/lv_conf.h         LVGL configuration
src/core/main.cpp         Wi-Fi / setup AP, brightness, main loop
src/core/                 shared by both editions
  config.h                version, pins, defaults
  reef_client.cpp         Red Sea local API poller and LAN discovery (core 0)
  reef_data.cpp           shared state and alert rules
  settings.cpp            settings stored in flash (NVS)
  avg24.cpp               24 h averages saved to LittleFS
  web.cpp                 settings page, /api/state, /api/raw, /api/scan, firmware upload
src/lite/                 Lite display driver + the page screens (ui.cpp is shared: the Pro shows these pages as its dials)
src/pro/                  Reef Watch Pro only (never built into the Lite)
  display.cpp             7" RGB panel, GT911 touch, CH422G I/O expander
  pro_shell.cpp           header bar, dial screens, full-size view and its control rows
  controls.cpp            which controls each dial has, and what they send
  reef_actions.cpp        local device commands (run in the background)
  routines.cpp            routines engine (return first, per-item waits, saved across restarts)
  routines_web.cpp        routine editor page on the settings site
src/fonts/                generated LVGL fonts
docs/                     user manual (Markdown, PDF, screenshots)
case/                     3D-printable cases (CadQuery sources, STL/STEP)
```

**Stack:** C++ (Arduino-ESP32 2.0.17) with PlatformIO, LVGL 8.3.11, LovyanGFX 1.1.16, ArduinoJson 7.2.1. `/api/state` returns all current readings as JSON.

---

## Red Sea local API

Red Sea has no official public API. There are two unofficial routes:

| | **Local device API** (used here) | **ReefBeat cloud API** |
|---|---|---|
| Where | Each device's own HTTP server, `http://<device-ip>/` on port 80 | `https://cloud.reef-beat.com` |
| Auth | None | OAuth2 password grant (`POST /oauth/token`), using the ReefBeat app's built-in client ID plus your username and password, then a Bearer token |
| Data | Live readings: probes, levels, volumes, dosing, fleece | Account, aquarium list, device list, wave/LED/supplement libraries |
| Internet needed | No | Yes |
| Risk | Low: read-only GETs | Relies on the app's private client ID. It could break at any time and may conflict with Red Sea's terms. |

The live tank parameters are all available locally, so the firmware uses **only the local API**. The endpoints and field names come from the open-source Home Assistant integration [`ha-reefbeat-component`](https://github.com/Elwinmage/ha-reefbeat-component), which reverse-engineered them.

| Device | Endpoint | Fields used |
|---|---|---|
| All | `GET /device-info` | `hw_model` (e.g. RSATO+, RSDOSE4, RSMAT250) |
| ReefControl | `GET /dashboard` | `probes[]` → `type` (`temperature`, `ph`, `orp`, `ec`, `leak`), `value`, `temp_value`, `ppt`, `sg`, `detected`, `leak_status` |
| ReefATO+ | `GET /dashboard` | `water_level`, `mode` (faults: `empty`, `stalled`, `timeout`, `leak`, …), `volume_left`, `today_volume_usage`, `daily_volume_average`, `days_till_empty`, `today_fills`, `ato_sensor.current_read` |
| ReefDose | `GET /dashboard`, `GET /head/<n>/settings` | `heads.<n>.remaining_days`, `remaining_volume`, `auto_dosed_today` / `manual_dosed_today`; supplement name from `supplement.short_name` |
| ReefMat | `GET /dashboard` | `remaining_length` (cm), `days_till_end_of_roll`, `today_usage`, `daily_average_usage` |
| ReefRun | `GET /dashboard`, `GET /pump/settings` | `mode`, `pump_1` / `pump_2` → `name`, `type` (return/skimmer), `state` (`operational`, `full-cup`, …), `intensity`, `temperature`, `missing_pump`; settings: `overskimming.{enabled,threshold}`, `fullcup_enabled` |
| ReefControl Power | `GET /dashboard` | `mode`, `sockets[]` → `name`, `mode` (on/off/sensor), `state` (on/standby), `consumption` (W, live only; the board works out a rolling 24 h average itself) |
| ReefLED G2 | `GET /dashboard` | `mode`, `current_program.name`, `manual.kelvin` (colour temperature), `manual.intensity`, `manual.temperature`, `manual.fan`, `moon_phase.{enabled,name,intensity}`, `acclimation.enabled` |
| ReefWave | `GET /mode`, `GET /auto` | No `/dashboard`. `/auto` → `intervals[]` with `name`, `type` (ra = random, un = constant…), `direction`, `fti`/`rti` (fwd/rev %), `st` (start, minutes after midnight). The current program is worked out from the board's clock. |

The poll intervals follow the HA integration: control and ATO every 30 s, dose every 2 min, mat every 5 min.

> **Verified against real devices (Nov 2026).** Real `/dashboard` replies from the RSCONTROLPRO, RSATO+, RSMAT (1200) and RSDOSE4 match the parser. Notes from the real data:
> - ReefControl has no separate temperature probe; temperature comes from the pH/EC probes' `temp_value`. Salinity comes from `ppt` and `sg` on the EC probe; the display shows SG by default (switchable to ppt on the settings page).
> - ATO `ato_sensor.current_read` is the ATO's temperature probe. `leak_sensor.status` is `dry` when OK. `volume_left` is what you entered in the app, so the gauge shows days left unless you set a reservoir size.
> - ReefDose `heads` is an object keyed `"1"`–`"4"`, with `remaining_days`, `daily_dose` and `auto_dosed_today`. Supplement names come from `/head/<n>/settings` → `supplement.display_name` ("Part 1" …).
> - ReefMat `remaining_length` and the usage fields are in cm.

---

## Contributing and support

- **Problems and ideas:** open an [issue](../../issues). Include the edition, firmware version (on the System page) and your ReefBeat devices.
- **Questions:** use [Discussions](../../discussions).
- **Pull requests** are welcome – please keep both editions building.
- **Support the project:** [GitHub Sponsors](https://github.com/sponsors/SirCozak).

## Licence

- **Firmware and code:** [GNU General Public License v3.0](LICENSE). You may use, change and share it; if you share a changed version, you must share its source under the same licence.
- **Case designs, print files and previews** (`case/`): [CC BY-NC-SA 4.0](case/LICENSE.md) – free to print and remix with credit, not for commercial sale.
- **Third-party software and fonts:** see [CREDITS.md](CREDITS.md).
