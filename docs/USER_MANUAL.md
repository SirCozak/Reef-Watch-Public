# Reef Watch Lite – User Manual

Version 2.0.7 · 10 November 2026

## Introduction

Reef Watch Lite is a 1.28-inch round touch display that shows your Red Sea ReefBeat aquarium at a glance, without opening the app. It reads your devices directly over your home Wi-Fi: no cloud account, subscription or internet connection is needed, and nothing leaves your network.

This manual covers firmware version 2.0.31. A larger 7-inch edition, Reef Watch Pro, adds control of your devices and has its own manual.

It cycles through one page per subject (temperature, pH, salinity, ORP, top-off, dosing, filter roll, pumps, power, lights, flow and system health). It stops on a page only when something needs your attention.

### Supported devices

Any combination of the following works. Pages for devices you do not own simply show that they are not set up.

| Device | What Reef Watch shows |
| --- | --- |
| ReefControl Pro | Temperature, pH, salinity (EC probe), ORP, leak sensor, alarm ranges from the app |
| ReefATO+ | Water level, reservoir days left, top-off used today, faults |
| ReefDose 2 / 4 (up to 2 units) | Each head: dosed today vs daily target, days of supplement left |
| ReefMat | Fleece roll left, days left, run-out and jam detection |
| ReefRun | Return pump and skimmer state, speed, full-cup and overskim status |
| ReefControl Power (RSPOWER6/8) | Live and 24-hour average power, per-socket status |
| ReefLED G2 (up to 2) | Colour temperature, intensity, cloud program, moonlight and moon phase |
| ReefWave (up to 2) | Current wave program, forward / reverse run times and strength, next change |

### In the box

- Reef Watch display in its 3D-printed case and stand
- USB-C cable (use any 5 V USB phone charger)
- This manual

## Getting started

Setup takes about five minutes: connect Reef Watch to your Wi-Fi, then tell it the address of each Red Sea device.

### Before you start

- Your Red Sea devices must already be set up in the ReefBeat app and on your home Wi-Fi.
- Reef Watch needs a **2.4 GHz** Wi-Fi network (it cannot join 5 GHz-only networks).
- **Recommended:** in your router, give each Red Sea device a reserved (fixed) IP address. Otherwise an address can change after a power cut and that device will show as offline.
- Note each device's IP address. You can find them in your router's list of connected devices.

### 1. Power on

Plug the USB-C cable into Reef Watch and a 5 V USB charger. The screen lights up within a few seconds.

### 2. Connect it to your Wi-Fi

On first start, Reef Watch creates its own Wi-Fi network and shows the details on screen.

1. On your phone or computer, join the Wi-Fi network **ReefWatch-Setup** (password **reefsetup**).
2. A setup page should open by itself. If it does not, open a browser and go to **http://192.168.4.1**.
3. Under Wi-Fi, enter your home network name and password, then press **Save changes** in the bar at the bottom.
4. Reef Watch joins your network and the setup screen disappears. Reconnect your phone to your home Wi-Fi.

If Reef Watch ever cannot reach your Wi-Fi for 45 seconds (for example after you change your router password), it opens the ReefWatch-Setup network again so you can enter the new details. If it loses a working connection (for example while the router restarts), it keeps trying to reconnect every 30 seconds, and after 10 minutes without Wi-Fi it restarts itself, just as unplugging it would.

### 3. Open the settings page

With your phone or computer on your home Wi-Fi, open **http://reefwatch.local** in a browser. If that address does not load (some Android phones do not support it), use the IP address your router shows for “reefwatch”.

### 4. Enter your device addresses

In **Red Sea devices (local IP addresses)**, type the IP address of each Red Sea device you own and leave the others blank. Press **Save changes**.

Within a minute every page fills in. The System page and the device list at the top of the settings page show which devices are online.

### 5. Place it

Stand it near the tank or anywhere within Wi-Fi range. Keep it away from splashes and direct heat (see Care and safety).

## Using the display

You do not need to touch Reef Watch day to day: it rotates through its pages by itself and holds on any page that needs you.

| Action | What it does |
| --- | --- |
| Swipe left / right | Move to the next or previous page |
| Tap anywhere | Wake the screen to full brightness at night |
| Hold the pH or Salinity page for about 1 second | Record that you calibrated that probe today |
| Leave it alone | Pages rotate automatically (10 seconds each by default) |

The dots along the bottom show which page you are on. Pages you have unticked on the settings page are left out entirely.

### Auto-rotate

When nobody is touching the screen, Reef Watch moves to the next page every 10 seconds. After you swipe or tap, it stays where you left it for 60 seconds, then resumes rotating. You can change the time per page, or turn rotation off, on the settings page.

### Attention mode

If something needs you to act, rotation stops on that page and a coloured ring appears around the whole screen (amber for a warning, red for an alarm). The page title is replaced by a short description of the problem (the ReefATO+ and ReefMat pages keep their name and show it on the line below). Rotation resumes by itself once the problem clears. See Alerts for exactly what triggers this.

### Night dimming

Between 22:00 and 07:00 the screen dims so it does not light up the room. Tap it to get full brightness for 30 seconds. The night hours and both brightness levels can be changed on the settings page.

### Clock

The Home page shows the date and time, set automatically from the internet when available. The time zone is UK time (GMT/BST).

## The pages

Each page has its own colour, and its ring gives the main reading at a glance. A value turns amber or red when it leaves its target range.

| Screen | What it shows |
| --- | --- |
| <img src="images/p0.png" alt="Home page" width="160"> | **1 · Home.** Date and time, water temperature in large figures, pH and salinity underneath, and ORP at the bottom. The dotted ring turns amber or red if anything needs attention, and the most important alert replaces the ORP line. |
| <img src="images/p1.png" alt="Temperature page" width="160"> | **2 · Temperature.** Reading in °C on a scale, with your target band shaded on the ring and a white marker at the current value. Below: 24-hour average and target range. At the bottom, a flame and HEATING while the heater is on, or a snowflake and COOLING while the cooling fans or a chiller are on (from the ReefControl Power sockets named heater, cooling, fan or chiller). If the main probe is switched off or faulty, the next temperature source takes over and the title reads BACKUP SENSOR, with the source shown next to the average (see Temperature source). |
| <img src="images/p2.png" alt="pH page" width="160"> | **3 · pH.** Same layout as Temperature, plus the days until the pH probe calibration is due. |
| <img src="images/p3.png" alt="Salinity page" width="160"> | **4 · Salinity.** Specific gravity to 4 decimal places (never rounded up) or ppt, with the ppt equivalent, 24-hour average, target range and calibration countdown. |
| <img src="images/p4.png" alt="ORP page" width="160"> | **5 · ORP.** Oxidation-reduction potential in mV with its 24-hour average and target range. |
| <img src="images/p5.png" alt="ATO page" width="160"> | **6 · ATO.** Days of top-off water left; the ring shows the reservoir left as a share of the reservoir size set on the settings page (full ring = just refilled), litres left in the reservoir and litres used today. The line under the name and the tank beside the days show the water level at the ATO's sensor, with the target marked on both sides of the tank: *LEVEL · DESIRED* (green), *LEVEL · BELOW* or *LEVEL · ABOVE* (amber). A fault or a low reservoir takes that line instead; when the reservoir is empty the tank is empty too, and red. Just after the reservoir is reset the ReefATO+ has no days figure for a while; the page then shows **estimated days**, worked out from Reef Watch's own record: its daily top-up totals for up to 14 days, or the ATO's last daily average (which Reef Watch keeps), or today's top-up so far. The **AVG** line above TODAY shows the daily average used. |
| <img src="images/p6.png" alt="Dosing page" width="160"> | **7 · Dosing.** Each head is named as in ReefBeat, with ml dosed today against the daily target beside the name in the head's colour. The bar under them fills with today's dosing, and the days of supplement left are at its end. The page is titled by the ReefDose's size: REEFDOSE 4 or REEFDOSE 2. The ring shows what's left in each bottle out of its full size, each bar growing from the side of the ring (top bars upwards, bottom bars downwards): Part 1 top left, Part 2 top right, Part 3 bottom left, Part 4 bottom right. With a 2-head ReefDose the two heads sit in the middle with longer bars, and each head's bottle level uses half the ring (head 1 the left half, head 2 the right, filling up from the bottom). Set each bottle's full size on the settings page (Dosing card); the Red Sea 4-part Large kit is the default (2000 / 2000 / 1000 / 1000 ml). Red Sea Part 1–4 supplements show in their bottle colours; you can choose your own colours and short labels instead on the settings page. A second ReefDose gets its own identical page, titled by its size too (it appears when you enter the second ReefDose's address; two of the same size read REEFDOSE 4 and REEFDOSE 4 · 2). A head switched off in ReefBeat (its schedule off) shows *off* in amber instead of its days left, and never counts as empty. |
| <img src="images/p7.png" alt="ReefMat page" width="160"> | **8 · ReefMat.** Days of fleece left; the ring shows the roll left as a share of a new roll, metres of roll left, the average fleece used per day and the amount used today. The ReefMat's own roll counter is an estimate, so when it reaches 0 while the ReefMat is still running the page shows *COUNTER AT 0* and how far past it you are, with *NEARLY FINISHED* in amber under its name. Only when the ReefMat itself reports the roll has run out does it turn red (*ROLL FINISHED*, *FIT A NEW ROLL*). At that moment Reef Watch records how much the roll really gave and uses that length for the next roll's estimates; until then it uses the roll length on the settings page (35 m for a ReefMat 1200). If the ReefMat jams once 90% or more of the roll has been used, the page says *ROLL JAMMED* and *ROLL MAY BE OUT*: the end of the fleece can be glued to the cardboard tube, so the ReefMat may jam before it reports the end of the roll. If it breaks free later, the page changes to *ROLL FINISHED*. When a roll has stopped at its end like this and you fit a new one, Reef Watch records the old roll's real length then. A jam earlier in the roll shows *CHECK THE FLEECE* instead. That, or swapping a roll that was still feeding, records nothing. |
| <img src="images/p8.png" alt="Pumps page" width="160"> | **9 · Pumps.** Return pump (left half of the ring) and skimmer (right half) speed in %, running state and temperature, and whether overskim protection is on. |
| <img src="images/p9.png" alt="Power page" width="160"> | **10 · Power.** Total watts now, 24-hour average and daily energy, the sockets that are on with their watts, and how many are idle. |
| <img src="images/p10.png" alt="Lights page by day" width="160"> | **11 · Lights (day).** A sun at the top (or the cloud icon while the program’s clouds are running), colour temperature in large figures, each light’s intensity and temperature, and today’s clouds along the bottom. The ring shows intensity, tinted to the lights’ live colour temperature. |
| <img src="images/p10moon.png" alt="Lights page in moonlight" width="160"> | **11 · Lights (night).** From the lights’ sunset to their sunrise: a night view with tonight’s moon phase drawn to scale, each light’s moonlight level and the phase name (Moonlight, Night or New moon). |
| <img src="images/p11.png" alt="Flow page" width="160"> | **12 · Flow.** Current wave program, its forward (green, clockwise) and reverse (red, anticlockwise) run times as a split ring, forward/reverse strength, both pumps’ mode and the next program change. |
| <img src="images/p12.png" alt="System page" width="160"> | **13 · System.** The firmware version sits under the title. Below the number of devices online (one ring segment per device, red if offline) are Reef Watch’s IP address and Wi-Fi signal, then **MEM** (free fast memory, which Wi-Fi relies on; amber below 40K; replaced by the list of offline devices in red if any are offline), then **UPTIME**, the time since restart. Hold for 10 seconds for the Reset menu. |
| <img src="images/p13.png" alt="Feeder page" width="160"> | **14 · Feeder.** Only if you have an EHEIM autofeeder+ and enter its IP address on the settings page. The ring shows the food level from the feeder’s own scale (green, amber when low, red when empty), the feeder icon sits at the top, the next feed is in large figures with its number of turns, and below it when it last fed today (or *fasting day today*). The title shows the level (*FEEDER · 100%*); the bottom line gives the feed times and the days (*DAILY*, *MON–FRI*…). View only: feeding is set up in the feeder’s own web page (or from a Reef Watch Pro). Untick *Feeder* under the pages on the settings page to leave it out of the rotation. |

### Averages

The probe pages show a rolling 24-hour average worked out by Reef Watch from every reading. Power shows a 24-hour average too. Averages are saved every minute, so they survive a power cut. Until 24 hours of data exist, the number of hours covered is shown in brackets.

### Lights page

- **Day:** the ring follows the lights’ actual colour temperature as it ramps through the day, from warm white at 10,000 K through ice and sky blue to blue-violet at 23,000 K. It updates every minute. The icon at the top is a sun; while the program’s clouds are actually running it changes to the light, medium or heavy cloud icon and the title reads LIGHTS · CLOUDS. The bottom line gives today’s cloud times from the lights’ own schedule (for example *CLOUDS 14:30–17:30*, then *CLOUDS UNTIL 17:30* while they run), or *NO CLOUDS*.
- **Staggered sunrise and sunset:** if staggered sunrise is on in ReefBeat (each light starts its day a few minutes after the one before), the page reads **Sunrise** in amber with a rising-sun icon from the moment the first light comes on, for twice the stagger (10:00–10:30 with a 15-minute stagger), and **Sunset** in orange for twice the stagger up to the last light going off. The ring shows how far through it is: at sunrise it fills from empty to full, at sunset it empties from full to nothing. The bottom line reads *STAGGERED · 15 MIN*; a light still waiting shows *on at 10:15*, and one that has already gone out shows *off*.
- **Night:** once every light has finished its sunset (including staggered sunsets), the page switches to a night view with a starry background, a moon drawn to the phase your lights are running and the phase name. While the moon channel is on it reads **Moonlight**, and the purple ring shows moonlight brightness, with 10% (the ReefLED maximum) as a full ring. After the moonlight hours it reads **Night**, and at new moon (moonlight 0%) **New moon**. It follows your lights' own schedule in ReefBeat and switches back as soon as the first light starts its sunrise. Lights switched off or set to manual keep the day view and show SWITCHED OFF.

### Flow page

The ring is split in proportion to the current program’s forward and reverse run times: green clockwise for forward, red anticlockwise for reverse. For example, 25 minutes forward and 5 minutes reverse fills 25/30 green and 5/30 red. A forward-only program such as Feeding shows a full green ring. The settings are read from your ReefWave schedule, so any change you make in the app appears automatically within 10 minutes.

The ReefWave does not report its moment-to-moment speed or direction, so Reef Watch shows the program’s settings, not a live countdown.

## Alerts

Reef Watch only interrupts the rotation for problems you need to fix. Everything else is shown in amber on its page and listed on the settings page, but the display keeps rotating.

**Colours:** the page colour means normal, amber means outside the desired range or worth knowing, red means outside the acceptable range or a fault.

### Problems that stop the rotation

- Leak detected (ReefControl or ReefATO+ leak sensor)
- Temperature, pH, salinity or ORP outside the **acceptable** (critical) range
- Skimmer cup full
- Return pump or skimmer stopped, or a pump missing
- A dosing container empty
- ATO stopped: reservoir empty, pump timeout (the pump ran longer than its limit), pump blocked or missing, or another ATO fault
- ReefMat fleece roll finished (as reported by the ReefMat), or the ReefMat jammed (near the end of a roll: *the roll may have run out*)

### Shown, but the display keeps rotating

- Readings outside the **desired** range but still within the acceptable range (for example pH dipping overnight)
- Skimmer overskim protection active (the skimmer slows itself down to prevent overflow)
- Low supplies: ATO water, dosing containers or fleece running low (thresholds on the settings page), and *Fleece nearly finished* when the roll counter reaches 0
- A device offline, or not in auto mode
- Probe calibration due

### Devices switched off

When a device is switched off (in the ReefBeat app, or from a Reef Watch Pro), its page says so: the title reads **SWITCHED OFF** in amber. This covers the ReefDose, ATO, ReefMat, each ReefLED and ReefWave, a paused return pump or skimmer, and any named ReefControl Power socket set to off (the Power page also names it in amber at the bottom, for example UV OFF; spare sockets still called “Socket N” are ignored). It is a warning only, so the rotation carries on, and it clears as soon as the device is back on (within about 30 seconds).

### Probes switched off or faulty

- **Disabled (in the ReefBeat app or from a Reef Watch Pro):** the page shows “--” and “no reading · probe disabled”. This is not an alert: the page is skipped in the rotation (you can still swipe to it), its calibration reminder is hidden and its 24-hour average restarts when the probe comes back. Plug in and enable a replacement probe and the page returns by itself within about 30 seconds.
- **Reporting an error:** the page shows “probe error · check the probe” with an amber warning (the rotation carries on). A new probe may do this briefly until it settles or is calibrated.
- **Temperature from a backup source:** amber “BACKUP SENSOR” on the Temperature page and “BACKUP TEMP” on the Home page (the rotation carries on). If no temperature source is available at all, the page shows “no temperature reading”.

### Alarm ranges

By default Reef Watch uses the ranges you set for each probe in the ReefBeat app, so the display and the app always agree. Each has four numbers: inside the **normal** range is fine, between normal and critical is a **warning** (amber), and beyond **critical** is an alarm (red). With *Use the ranges set in the ReefBeat app* ticked, the settings page shows the bands it has read from your ReefControl. Untick it to enter your own: critical below, normal from, normal to and critical above for each reading. Your own ranges are also used if the ReefControl can't be read.

## Using it away from home (VPN)

Reef Watch can be used somewhere else, for example at work, and still show your tank. It connects back to your home router through a WireGuard VPN and reads your devices as if it were at home.

**What you need:** a home router with a WireGuard VPN server (many Asus, Fritz!Box, GL.iNet and similar routers have one), with access to the home network (often called *Access Intranet*) switched on.

1. **On the router:** switch on the WireGuard server and add a client for Reef Watch. Switch on the pre-shared key if the router offers it; the router creates it for you. Export (download) the client's config file.
2. **Second Wi-Fi:** on Reef Watch's settings page, under **Wi-Fi**, enter the other place's network as the **second network**. The first network is treated as home.
3. **VPN:** in the **VPN** section, tick **Use the VPN when away from home**, open the config file in a text editor and paste all of it into the box. Fill in **Router port** only if it differs from the one in the config. Press **Save changes**.
4. **Check:** the status line under the box shows *on home Wi-Fi - not needed* at home. Away from home it shows *connected*, and the System page reads **VPN HOME**.

The VPN is only used when Reef Watch is not on your home Wi-Fi. If the tunnel can't connect, the status line says why and Reef Watch tries again every minute. Connections and disconnections are also in the event log.

**Security:** the config contains the private key that lets a device into your home network. It is kept on the unit and is never shown again on the settings page (the box is always empty when you reopen it). Give each unit its own client on the router, and if a unit is lost or passed on, delete its client on the router or factory-reset the unit.

## Screen at night

Between the **Screen off at** and **Screen on at** times (settings page, Display) the screen is off. Touch it to turn it on for 15 minutes – that first touch only wakes it, so it can't press a button. A problem that needs you (one that stops the page rotation, such as a leak, an empty ATO or a full skimmer cup) turns the screen on and keeps it on until it is cleared.

Night dimming (settings page, Display) can follow the time of year: set *Dim from sunset to sunrise* to 1, optionally a number of minutes after sunset / before sunrise, and your latitude and longitude (search the web for your town plus "latitude longitude"). There is no built-in location; the page shows today's sunrise, sunset and dimming times. Otherwise the fixed night hours are used.

## Backup & restore

On the settings page, **Download backup** saves every setting to a file named like `reefwatch-lite-backup-20261111.json`: Wi-Fi (including passwords), device addresses, alarm ranges, pages, screen, dosing labels and colours. Tick **Include the VPN config** to add the VPN settings too (they contain a private key). Keep the file somewhere safe – it contains your Wi-Fi password.

To restore, choose the file under **Restore from a backup file** and press **Restore**. You'll be asked to confirm; the settings are loaded, the unit reconnects if the Wi-Fi changed, and the page reloads. The same file sets up a replacement or a second Reef Watch in one go. Not included: the update password.

## EHEIM autofeeder+ (optional)

If you have an EHEIM autofeeder+, enter its IP address under *EHEIM autofeeder+* on the settings page (leave it blank if you don't have one: nothing changes). Reef Watch then reads the feeder over your home Wi-Fi every 5 minutes (every minute while it isn't answering), the same way the EHEIM web page does, and adds the Feeder page (see The pages). An amber *Feeder food low* or *Autofeeder offline* warning and a red *Feeder empty* alarm appear like any other alert.

**Food level:** the feeder weighs its drum. For the level to mean anything it needs its zero point, set with the drum taken off the feeder, and *drum full* each time you refill it; both can be done from the feeder's web page or from a Reef Watch Pro. If the level never moves, the zero point was probably never set.

**If the feeder keeps going offline:** some routers and the feeder don't get on, and it can stay connected to the Wi-Fi but lose its network address. Its own feeding schedule carries on meanwhile.

- Unplug the feeder for 30 seconds and plug it back in. If it still doesn't come back, restart the router's 2.4 GHz Wi-Fi.
- The usual cause is the feeder missing the router's reply when it renews its network address. It then drops off when its DHCP lease runs out, often about 24 hours after it last connected. Setting a longer DHCP lease time on the router (7 days, for example) makes this come round less often.
- On an ASUS router running Asuswrt-Merlin you can fix the cause, by having the router send the feeder's replies as broadcasts. Turn on *Enable JFFS custom scripts and configs*, add the two lines below to `/jffs/configs/dnsmasq.conf.add` with your feeder's MAC address, then restart the router. Other routers that use dnsmasq take the same lines. With this and a lease that never expires, our test feeder went from dropping off daily to staying online.
  - `dhcp-mac=set:feeder,AA:BB:CC:DD:EE:FF`
  - `dhcp-broadcast=tag:feeder`
- The feeder has no setting for a fixed address. Reserving one for it on the router keeps the address the same, but doesn't cure the drop-outs.

## ReefBeat cloud status

Each Red Sea device reports whether it is connected to the ReefBeat cloud, and Reef Watch asks every one of them every couple of minutes. When some are not connected (for example during ReefBeat maintenance), the System page shows how many in amber, such as **REEFBEAT: 4 OFFLINE**, or the device's name if it fits (**REEFBEAT OFF: WAVE 1**). When none are connected it shows **REEFBEAT CLOUD OFFLINE**. The event log names the devices that dropped off and when they came back. A device only counts as off after two readings in a row, so a brief blip doesn't raise a warning. This only affects the ReefBeat app – Reef Watch always talks to your devices directly, so everything on it keeps working.

## Graphs

Reef Watch keeps a history of your readings so you can see trends, not just the number right now.

- **On the display:** tap the Temperature, pH, Salinity, ORP or Power page to see its last 24 hours, with the minimum, maximum and average. Tap again for the last 7 days, and once more to close. Holding the pH or Salinity page still records a calibration.
- **On the settings page:** **Open graphs** shows temperature, pH, salinity, ORP and power over 24 hours, 7 days or 30 days, plus the ATO top-up and the dosing for each part per day over the last 30 days.
- **How it's kept:** readings are averaged every 5 minutes and kept for 7 days, hourly averages are kept for 30 days, and daily totals for 30 days. Everything sits in one fixed-size file of about 30 KB that is overwritten in place, so it never grows. It is saved every 30 minutes; a factory reset clears it.
- **New units start empty:** the graphs fill in as readings come in.

## Event log

Reef Watch keeps a log of what happens to your devices, so you can look back and see what changed and when.

- **What it records:** every device switched on or off or changing mode; devices going offline and coming back; the return pump and skimmer paused and running; Power sockets switched; probes disabled or enabled; and alerts starting and clearing.
- **On the display:** tap the **System** page once to open the latest 25 entries, newest first. Drag to scroll; tap again to close (it also closes by itself after a minute). Holding the System page for 10 seconds still opens the Reset menu.
- **On the settings page:** **Open event log** shows the last 30 days, with filters by type and device and a **Download CSV** button for a spreadsheet.
- **It can't fill up:** the log never uses more than 256 KB of the unit's storage. When it is full the oldest half is dropped, and nothing older than 30 days is shown. The same event repeated within 10 minutes is counted (for example *offline (x3)*) instead of logged again. Restarts and updates keep the log; a factory reset clears it.

## Probe calibration reminders

The pH and Salinity pages count down to the next calibration, every 30 days by default, matching the ReefBeat app. When it is due the page shows **CALIBRATION DUE** in amber. This is a reminder only and never stops the rotation.

Temperature and ORP do not need calibrating, so those pages show no reminder.

### Recording a calibration

1. **Automatically (normal):** calibrate the probe in the ReefBeat app as usual. Reef Watch checks the ReefControl every 30 seconds, notices the calibration run and records the date for you.
2. **By hand on the display:** hold the pH or Salinity page for about one second to record today’s date.
3. **On the settings page:** enter the date under pH probe last calibrated or Salinity probe last calibrated, then save.

If a page shows **HOLD TO SET CAL**, no calibration date has been recorded yet. Use any of the methods above.

The ReefControl does not report past calibration dates over the local network, so Reef Watch keeps its own record from the day it is set up.

## The settings website

Everything is configured from a web page built into Reef Watch: open **http://reefwatch.local** (or its IP address) on any phone or computer on the same Wi-Fi. No app or account is needed.

<img src="images/settings_menu.png" alt="The settings page: the menu on the left and one section at a time" width="560">

- **Menu:** the list on the left (a row of tabs on a phone) opens one section at a time, grouped as Setup, Screen, Alerts, System and Tools.
- **Saving:** as soon as you change something, a bar appears at the bottom, for example *2 unsaved changes · Pages, Wi-Fi*. **Save changes** sends only what you changed, and it applies within a few seconds; **Undo** puts it all back.
- **Changed but not saved** boxes, and their sections in the menu, are marked in amber, and the page asks before you leave with unsaved changes.
- Buttons that do something straight away (Scan, Check now / Install, Download backup, Open graphs, Open event log) work on their own and don't need saving.

**Status** at the top shows current alerts and whether each device is online.

| Section | Setting | Default | What it does |
| --- | --- | --- | --- |
| Wi-Fi | Network name (SSID), password | — | The 2.4 GHz network Reef Watch joins |
| Red Sea devices | One IP address per device | blank | Leave blank for devices you do not own |
| Alarm ranges | Use the ranges set in the ReefBeat app | Ticked | Shows the normal / warning / critical bands read from the ReefControl; untick to use your own |
| Alarm ranges | Temperature: critical below / normal from / normal to / critical above (°C) | 24.5 / 24.7 / 26.3 / 26.5 | Your own ranges, used when the box is unticked or the ReefControl can't be read |
| Alarm ranges | pH: the same four | 7.8 / 7.86 / 8.34 / 8.4 | As above |
| Alarm ranges | Salinity: the same four | 33.5 / 33.7 / 35.3 / 35.5 ppt | Enter as SG (e.g. 1.025) or ppt |
| Alarm ranges | ORP: the same four (mV) | 200 / 225 / 425 / 450 | As above |
| Alarm ranges | Show salinity as | SG | SG or ppt, on the Home and Salinity pages |
| Warnings & maintenance | ATO reservoir size (litres) | 0 | Used by the ATO ring and by Reef Watch Pro (Reservoir refilled) |
| Warnings & maintenance | ATO warn below (days) | 3 | Amber warning threshold |
| Warnings & maintenance | Probe calibration interval (days) | 30 | Countdown length for pH and salinity |
| Warnings & maintenance | pH / Salinity probe last calibrated | — | Set automatically; edit if needed |
| Warnings & maintenance | Dose warn below (days) | 7 | Amber warning when a container runs low |
| Warnings & maintenance | Fleece warn below (days) | 5 | Amber warning when the ReefMat roll runs low |
| Warnings & maintenance | Check for firmware updates once a day | 1 | Asks GitHub for a newer version; nothing installs by itself (0 = never ask) |
| Warnings & maintenance | ReefMat new roll length (m) | 35 | Full scale of the ReefMat ring (ReefMat 1200: 35 m) until a roll has run out; after that Reef Watch uses the length your last roll really gave, shown under the box |
| Display | Auto-rotate pages | 1 (on) | 0 = stay on the page you choose |
| Display | Seconds per page | 10 | 3 to 120 |
| Display | Brightness | 200 | 5 to 255 |
| Display | Night brightness | 15 | 0 turns the screen off at night |
| Display | Night starts / ends (hour) | 22 / 7 | Night starts = -1 turns night dimming off |

**Temperature source** sets where the temperature comes from, in order of preference. The default is: 1 pH/Temp probe, 2 Salinity/Temp probe, 3 ReefATO+ sensor, 4 a probe plugged into a ReefControl Power. The first source that is fitted, switched on, free of errors and reading between 5 and 40 °C is used; if it drops out the next one takes over, and the display switches back as soon as a higher one recovers. Any choice can be set to “(none)”.

**Dosing** sets how heads appear on the Dosing pages. With **Use Red Sea bottle colours** ticked (the default), Part 1–4 supplements get their bottle colours and anything else a neutral colour. Untick it to choose a colour for each head. Each head also has an optional **short label**; leave it blank and long names are shortened automatically to fit. Heads 5–8 belong to the optional second ReefDose: enter its address under Red Sea devices as **ReefDose 2** and its Dosing 2 page is turned on.

**Pages** has a tick box for each page. Untick pages you do not need, for example the four probe pages if you have no ReefControl. Unticked pages are removed completely: they are skipped when you swipe and in the rotation, and the page dots close up. Home and System are always shown. Entering a device's address for the first time turns its page on, so the ticks are only for hiding one you don't want.

**Passwords.** The **update password** protects firmware updates. Every unit starts with **reefota**, and the top of the settings page shows an amber warning until you change it: enter the current password and a new one (4 or more characters), then press **Save changes**. You can also set an optional **settings page password** (6 or more characters); your browser then asks for it, with the user name **reefwatch**, before showing any page. Tick *No settings page password* to remove it. Forgotten either? See Resetting Reef Watch.

**About** shows the licence (Reef Watch is free, open-source software under GPL-3.0, not affiliated with Red Sea), credits for the software it is built with, and links to the project and to support its development.

**Firmware update** installs new software (see Updating the firmware).

**Raw device data** shows exactly what a Red Sea device reports. It is useful when a value shows “--” or when asking for support.

## Updating the firmware

New versions are installed over Wi-Fi from the settings page; you never need to open the case or plug in a computer. Your settings, calibration dates and averages are kept.

**New versions:** once a day Reef Watch asks GitHub, where Reef Watch is published, whether there is a newer version. When there is, the System page shows it in green under the title, for example **V2.0.31 · UPDATE 2.0.32**. Open the settings page: the **Firmware update** card lists what's new (every version newer than yours, if you are a few behind); type the update password and press **Install**. Reef Watch downloads it, installs it and restarts by itself in about a minute. Nothing installs by itself. To stop it asking GitHub, set *Check for firmware updates once a day* to 0 on the settings page.

To install from a file instead:

1. Download the new firmware file (a **.bin** file) to your phone or computer.
2. Open **http://reefwatch.local** and scroll to **Firmware update**.
3. Enter the update password (reefota unless you have changed it).
4. Choose the .bin file and press **Upload & install**.
5. Wait about a minute. The page shows the upload progress, then Reef Watch restarts by itself.

The installed version is shown on the System page and at the top of the settings page.

Do not unplug Reef Watch during an update. If an update is interrupted, the previous version keeps running; simply try again.

**Automatic roll-back.** Reef Watch keeps the previous version alongside the new one. A new version has to run for 90 seconds before it is trusted. If it fails to start properly three times in a row, Reef Watch switches back to the previous version by itself and shows *Update failed – back on the previous version* for 20 seconds. No cable or computer is needed; you can simply try the update again later.

## Troubleshooting and FAQ

| Problem | What to do |
| --- | --- |
| Screen shows “Join Wi-Fi ReefWatch-Setup” | Reef Watch cannot reach your Wi-Fi. Join ReefWatch-Setup (password reefsetup), open http://192.168.4.1 and re-enter your network name and password. |
| A device shows “offline” | Check the device works in the ReefBeat app, then check its IP address on the settings page. If your router gave it a new address, update it there and reserve the address in your router. |
| A page shows “set … IP” | That device has no IP address entered. Add it on the settings page, or ignore the page if you do not own that device. |
| A value shows “--” | The device has not reported that value yet. Wait a minute; if it stays, use Raw device data on the settings page to see what the device returns. |
| http://reefwatch.local does not open | Use the IP address shown on the System page instead. Some Android phones do not support .local addresses. |
| The clock is wrong or missing | The time is set from the internet. Check your Wi-Fi has internet access; readings still work without it. |
| The calibration reminder did not reset after calibrating | Hold the pH or Salinity page for one second, or enter the date on the settings page. |
| The display stays on one page | Something needs attention (look for the coloured ring), or auto-rotate is off on the settings page. |
| Screen is very dim | It is night-dimming time. Tap to brighten, or change the night hours or brightness on the settings page. |

### Resetting Reef Watch

Both resets are done on the display itself, so only someone with the unit in hand can use them.

| Screen | Step |
| --- | --- |
| <img src="images/reset1.png" alt="Reset menu" width="160"> | **1 · Open the menu.** Swipe to the System page and hold your finger on it for 10 seconds. Tap **Reset password**, **Factory reset** or **Cancel**. The menu closes by itself after 15 seconds. |
| <img src="images/reset2.png" alt="Confirm password reset" width="160"> | **2 · Reset password.** Puts the update password back to **reefota**, removes the settings page password and keeps everything else. Hold the screen until the amber ring fills (3 seconds). Lifting your finger early cancels. |
| <img src="images/reset3.png" alt="Confirm factory reset" width="160"> | **3 · Factory reset.** Erases Wi-Fi details, device addresses, all settings, calibration dates and averages. Hold the screen until the red ring fills (5 seconds). Lifting your finger early cancels. |
| <img src="images/reset4.png" alt="Reset done" width="160"> | **4 · Done.** After a password reset the screen confirms the new password and returns to Home after 5 seconds. After a factory reset Reef Watch restarts in setup mode, ready for Getting started. |

Do a factory reset before passing Reef Watch on to someone else.

### FAQ

**Does it need the internet or a Red Sea account?** No. It talks to your devices directly on your home network. Internet access is only used to set the clock.

**Can it change settings on my Red Sea devices?** No. Reef Watch only reads information; it never sends commands to your equipment.

**Does it slow down my devices or the ReefBeat app?** No. It checks each device every 30 seconds to 5 minutes, similar to the Home Assistant integration, and the app keeps working normally.

**What happens after a power cut?** It restarts by itself, reconnects to Wi-Fi and carries on. Settings, calibration dates and 24-hour averages are saved in its memory.

**Can I run it on a battery?** It is designed to stay plugged in; a small battery would last only hours with the screen on.

**What happens if I switch a probe off in ReefBeat?** Reef Watch notices within about 30 seconds and shows the probe as switched off rather than raising an alarm. If it was the temperature probe, the next temperature source takes over. Switch it back on, or fit a replacement, and everything returns automatically.

**Which temperature probe does the display use?** The first available source in the order set on the settings page (Temperature source). ReefBeat’s own primary/backup choice isn’t available over the local network, so set the same order here if you use a different one.

## Specifications, care and safety

| Item | Specification |
| --- | --- |
| Display | 1.28-inch round IPS, 240 × 240 pixels, capacitive touch |
| Processor | ESP32-S3 dual-core with built-in Wi-Fi |
| Wi-Fi | 2.4 GHz 802.11 b/g/n |
| Power | 5 V via USB-C (any USB phone charger) |
| Case | 3D-printed PETG with desk stand |
| Data | Read locally from Red Sea ReefBeat devices; no cloud service |

### Care

- Reef Watch is **not waterproof**. Place it where it cannot be splashed or fall into the tank or sump.
- Keep it out of direct sunlight and away from heaters and lights; PETG softens above about 70 °C.
- Clean the screen with a dry or slightly damp soft cloth. Do not use solvents.

### Safety

- Use a good-quality, certified USB charger. Route the cable so it cannot carry water to the plug (use a drip loop).
- Reef Watch is a convenience display, not a safety device. Keep your Red Sea alarms and app notifications switched on and do not rely on Reef Watch alone for critical warnings.

### Trademarks

Red Sea, ReefBeat, ReefControl, ReefATO+, ReefDose, ReefMat, ReefRun, ReefLED and ReefWave are trademarks of Red Sea. Reef Watch is an independent product and is not made, endorsed or supported by Red Sea.
