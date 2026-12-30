# Reef Watch Pro – User Manual

Reef Watch by SirCozak · free and open source · github.com/SirCozak/Reef-Watch-Public

## Introduction

Reef Watch Pro is a 7-inch touch display that shows your Red Sea ReefBeat aquarium at a glance and lets you control it, even when ReefBeat or the internet is down. It talks directly to your devices over your home Wi-Fi: no cloud login, no app, no Home Assistant.

This manual covers Reef Watch Pro firmware **1.0.34**. Its sister product, Reef Watch Lite (the 1.28-inch round display), is view-only and has its own manual.

**What it works with:** ReefControl (Pro), ReefControl Power, ReefRun with return pump and skimmer, ReefATO+, ReefDose (up to two), ReefMat, ReefLED G2 (up to two) and ReefWave (up to two). Devices you don't have are simply left out.

**What you need:**

- Your Red Sea devices set up in the ReefBeat app and on your home Wi-Fi (2.4 GHz).
- A USB-C power supply (5 V, 2 A or more) for the Reef Watch Pro.
- A phone, tablet or computer on the same Wi-Fi, for the settings page.

**How it differs from ReefBeat:** Reef Watch Pro never changes your ReefBeat settings or programs. It reads your devices and, when you ask it to, switches them off and back on with the same local commands the ReefBeat app uses. Everything you set up in ReefBeat keeps working as before.

## Setting up

Setup takes about five minutes: power it on, give it your Wi-Fi, then let it find your Red Sea devices.

1. **Power it on.** Plug a USB-C power supply into either USB-C port. The screen shows a Wi-Fi setup panel the first time.
2. **Join the setup network.** On your phone, join the Wi-Fi network **ReefWatchPro-Setup** (password `reefsetup`). The settings page usually opens by itself; if not, browse to `http://192.168.4.1`.
3. **Enter your home Wi-Fi** name and password and press **Save changes** in the bar at the bottom. Reef Watch Pro connects and the setup network disappears.
4. **Open the settings page** from any device on your Wi-Fi: `http://reefwatchpro.local/`. If `.local` addresses don't work on your network, use the IP address shown in the System view (tap SYSTEM at the top right).
5. **Find your devices.** Press **Scan network for devices**, then copy each device's address into its box and press **Save changes**. Devices you don't have stay blank.
6. **Reserve the addresses.** In your router, give each Red Sea device and the Reef Watch Pro a fixed (reserved) address, so they never change.

Within a minute the dials fill with live readings. Probe target ranges come from the ReefBeat app automatically.

**If Wi-Fi drops:** Reef Watch Pro tries to reconnect every 30 seconds. After 10 minutes without Wi-Fi it restarts itself, just as unplugging it would; routines and waiting manual doses carry on after the restart. If it stays connected but no device has answered for 2 minutes, it rejoins the Wi-Fi, and restarts if that doesn't help. The System view shows the firmware version under its title and, below the IP address, MEM – the unit's free fast memory, which Wi-Fi relies on – and then UPTIME, the time since restart. MEM is normally above 150K; amber below 40K means something is wrong, and a warning is added to the event log.

**Pages you don't need:** entering a device's address on the settings page turns its dial on; untick it under **Pages** and the dial disappears (its alerts still show).

## The dashboard

The dashboard shows up to six round dials per screen on two screens; each dial is the same page as on Reef Watch Lite, so the two always match.

<img src="images/screen1.png" alt="Screen 1: Temperature, pH, Salinity, ORP and both ReefDose dials, with the top bar above" width="560">

| Screen | Dials |
| --- | --- |
| 1 | Temperature, pH, Salinity, ORP, Dosing, Dosing 2 (with a second ReefDose) |
| 2 | Power, Lights, Flow, Pumps, ATO, ReefMat |

<img src="images/screen2.png" alt="Screen 2: Power, Lights, Flow, Pumps, ATO and ReefMat" width="560">

**What the dials show:**

- **Temperature:** a flame and *HEATING* while the heater is on, a snowflake and *COOLING* while the fans are on.
- **Lights by day:** a sun above the title, or a light, medium or heavy cloud while the program's clouds are running (*LIGHTS · CLOUDS*), with today's cloud times along the bottom (*CLOUDS 14:30–17:30*, then *CLOUDS UNTIL 17:30*).
- **Staggered sunrise and sunset:** *Sunrise* (amber) from the first light coming on, and *Sunset* (orange) up to the last light going off, each lasting twice the stagger set in ReefBeat. The ring fills over the sunrise and empties over the sunset, with *STAGGERED · 15 MIN* and each light's *on at* or *off* time below.
- **Lights at night:** from sunset to sunrise, tonight's moon phase – *Moonlight* while the moon channel is on, then *Night*, or *New moon*. Lights switched off show *OFF BY REEF WATCH* or *OFF UNEXPECTEDLY* instead.
- **Dosing:** each head's name with ml dosed today beside it, in the head's colour, and under them a bar for today's dosing with the days of supplement left at its end. The dial is titled by the ReefDose's size: *REEFDOSE 4* or *REEFDOSE 2*. A second ReefDose adds its own dial next to the first. On a 2-head ReefDose each head has half the ring (head 1 the left half, head 2 the right, filling up from the bottom). A head switched off in ReefBeat (its schedule off) shows *off* in amber and never counts as empty.
- **Pages you've unticked** on the settings page are left out and the rest move up; a bottom row with fewer than three dials is centred.

**Moving between screens:** tap the round arrow buttons at the left and right edges of the screen (‹ goes back, › goes forward; the one with nowhere to go is dimmed). The dots at the bottom show which screen you're on. Swiping doesn't change screen, so a finger dragged across a dial never opens it by mistake.

**Auto-rotate:** with nobody touching it, the display switches screen every 20 seconds. A touch pauses this for a minute. Turn it off or change the time under **Display** on the settings page.

**Top bar:** from left to right, the date and time, a status banner, the FEEDER button (if you have a feeder) and the SYSTEM button.

<img src="images/topbar.png" alt="The top bar: time, ALL OK banner, FEEDER and SYSTEM buttons" width="560">

- **Banner:** *ALL OK* in green, *WARNING* in amber when there is a warning, or *ATTENTION REQUIRED* in red when there is an alarm. Tap it to jump to the problem.
- **SYSTEM button:** how your devices are doing, and the way into the System view (routines, event log, firmware). *SYSTEM · ONLINE · 10/10* in green; *DEVICE OFFLINE · 7/10* in amber when some aren't answering; *REEFBEAT OFFLINE · 7/10* in amber when some can't reach the ReefBeat cloud (they still work locally). The count is the devices that are fine. A device not answering takes priority over ReefBeat – ReefBeat problems can still be seen in the System view. If none answer at all (usually Reef Watch has lost Wi-Fi) it shows *0/10* in red with a *No devices answering* alarm.
- **Short of room:** the date steps aside; the time always stays.

**Alerts:**

- A dial with a problem shows it in its title, in amber (warning) or red (alarm). The ReefATO+ and ReefMat dials keep their name and show it on the line below.
- The banner shows how serious the worst problem is; the details are on the alarms screen, the dials and the SYSTEM and FEEDER buttons. Tap the banner to jump to the screen with the problem. That screen's dot also turns amber or red.
- **Alarms screen:** while there is a red alarm (a leak, an ATO stop, a reading outside its critical range, an empty container, a device off unexpectedly…), an extra screen appears after the others, shown by a red dot. It holds only the dials with a red alarm – one row for up to three, two rows for more – each with the reason in red as its title, and *ALARMS · 2 NEED YOU* along the bottom (an alarm whose dial is hidden in settings is named there). The Pro goes straight to it and stays there instead of rotating. The round buttons still take you to the other screens; after a minute without a touch it comes back. Tap a dial to open it and use its controls (Resume ATO, Turn on…). When every red alarm has cleared the screen disappears and auto-rotate carries on.
- Amber problems that need you, such as a full skimmer cup, stop the auto-rotate on the screen that shows them. Ordinary warnings don't.
- A device switched off from the Pro or by a routine shows *OFF BY REEF WATCH* in amber in its dial's title (top bar: for example *UV STERILISER OFF BY REEF WATCH*). Switched off by anything else – the ReefBeat app or cloud, or the device itself – it shows *OFF UNEXPECTEDLY* in red, which is an alarm (see Alarms screen). This covers ReefDose, ATO, ReefMat, lights, wave pumps, a paused return pump or skimmer, and any named Power socket set to off (the Power dial also names it in amber, for example UV OFF). It is also listed in the top bar until it's back on, so it isn't forgotten. Every device is read every 30 seconds, and again 5 seconds after you use a button or a routine step, so the dial shows the result almost straight away.
- **After a network drop:** some ReefBeat devices switch themselves off just after the Wi-Fi or the ReefBeat cloud drops, for example when the router restarts. If that happens within 10 minutes of a network drop – any device dropping off or coming back, however briefly – Reef Watch Pro puts it back the way it was and shows *REEFLED 1 PUT BACK ON* (for example) in amber for 10 minutes; the event log says why. It does this at most twice an hour per device, and never for something switched off from the Pro, by a routine, or in the ReefBeat app with no network drop just before – those keep their alarm. Turn it off on the settings page (*Switch devices back on after a network drop*).

## Controls

Tap any dial (on the round dial itself) to open it full size with its controls beside it; every control must be **held** to work, so nothing changes by accident.

**Using a control:** press and hold its button. The row fills from left to right; let go before it's full and nothing happens. Most controls need a 2-second hold. The heater, and any socket that may power several devices at once (such as a "Main Kit" socket), need 5 seconds. The row then shows *Sending…* and, a moment later, the new state.

**Going back:** tap anywhere outside the controls. The view also closes by itself after a minute without a touch.

<img src="images/power.png" alt="The Power dial opened: each socket with its button, hold to use" width="560">

| Dial | Controls |
| --- | --- |
| Temperature | Disable / Enable the pH/Temp and Salinity/Temp probes |
| pH, Salinity, ORP | Disable / Enable that probe |
| Dosing | ReefDose on/off, manual dose per part (− / +, then hold Dose), Keep in ratio (4-part program only: dose Part 1, the rest follow), Dose all, Refill (4-part program: Small / Medium / Large kit, Part 2 bottle; any other ReefDose: one button per head with the new bottle's size) |
| Power | Every ReefControl Power socket on/off, named as in ReefBeat |
| Lights | Each ReefLED on/off |
| Flow | Each ReefWave on/off |
| Pumps | Return pump on/off (takes the sump kit with it), skimmer on/off, Resume skimmer |
| ATO | ReefATO+ on/off, Resume ATO after a stop, Reservoir refilled |
| ReefMat | ReefMat on/off, Resume ReefMat after a jam, Advance fleece, New roll fitted |
| System | Your routines (next section) |

**Turning something back on** restores exactly what it was doing before: a heater goes back to temperature control, ozone to ORP control, a device to its normal program.

**Resume skimmer** is only active when the skimmer has stopped, for example after a full cup. Empty the cup first, then hold the button.

### ATO

<img src="images/ato.png" alt="The ReefATO+ dial opened: Resume ATO and Reservoir refilled" width="560">

- **Resume ATO** is only active when the ATO has stopped (reservoir empty, pump timeout, pump blocked and so on). The ReefATO+ row above it says why, for example *Stopped · pump timeout*, and the stop is also a red alarm that holds the screen. Fix the cause first, then hold the button.
- **Reservoir refilled** (2-second hold) tells the ReefATO+ its reservoir is full again: the volume left is reset to the *ATO reservoir size* on the settings page, in litres (for example 60). Until a size is set the button stays grey. Setting it a little below the real capacity gives a safety margin.
- **The ring** shows the water left as a share of that size: full when just refilled, shrinking as it empties.
- **The water level** at the ATO's sensor is on the line under the name, and shown by the tank beside the days, with the target marked on both sides: *LEVEL · DESIRED* (green), *LEVEL · BELOW* or *LEVEL · ABOVE* (amber). A fault or a low reservoir takes that line instead; when the reservoir is empty the tank is empty too, and red.
- **After a reset** the ReefATO+ starts its averages again and has no days-left figure for a while, so the dial shows estimated days from Reef Watch Pro's own record – its daily top-up totals for up to 14 days, the ATO's last daily average, or today's top-up so far. The *AVG* line shows the daily average used.

### ReefMat

<img src="images/mat.png" alt="The ReefMat dial opened: Resume, Advance fleece and New roll fitted" width="560">

- **Resume ReefMat** lights up when the ReefMat reports a jam or a finished roll. Clear the jam (or fit the new roll) first.
- **Advance fleece** moves the fleece on one step, so you can check it feeds.
- **New roll fitted** (5-second hold) tells the ReefMat a fresh roll is in and resets its roll counter. Use it only after fitting a full roll.
- **The dial** shows the days and metres of fleece left, the average used per day and the amount used today.
- **The ring** shows the roll left as a share of a new roll. Set the roll length under *ReefMat new roll length* on the settings page (35 m for a ReefMat 1200, the default).
- **Counter at 0:** the roll counter is only an estimate. When it reaches 0 while the ReefMat still runs, the dial shows *COUNTER AT 0* and how far past it you are, with *NEARLY FINISHED* in amber under its name. The red *ROLL FINISHED* alarm (*FIT A NEW ROLL*) comes only when the ReefMat itself says the roll has run out; Reef Watch Pro then records how much the roll really gave and uses it for the next roll.
- **A jam near the end:** if the ReefMat jams with 90% or more of the roll used, the dial turns red with *ROLL JAMMED* and *ROLL MAY BE OUT*. The end of the fleece can be glued to the cardboard tube, so the ReefMat may jam before it reports the end of the roll; if it breaks free later, the message changes to *ROLL FINISHED*. Fit a new roll and hold *New roll fitted*, and the old roll's real length is recorded.
- **A jam part-way through a roll** shows *ROLL JAMMED* and *CHECK THE FLEECE*. Clear it, then use **Resume ReefMat**.

If a button can't send its command, the row says why, for example *Not sent: Another command is still being sent* or *Not sent: No Wi-Fi connection right now*, and it is noted in the event log.

**Disabling a probe** stops its readings and alarms on the ReefControl, exactly as in the ReefBeat app. Its dial then shows *no reading · probe disabled* and Reef Watch takes the water temperature from the next probe in line.

### Dosing

**The ring** shows what's left in each bottle out of its full size. On a 4-head ReefDose: Part 1 top left, Part 2 top right, Part 3 bottom left, Part 4 bottom right, top bars growing upwards and bottom bars downwards. Set each bottle's full size on the settings page (Dosing card); the Red Sea 4-part Large kit is the default (2000 / 2000 / 1000 / 1000 ml).

<img src="images/dose4.png" alt="The ReefDose 4 dial opened: Keep in ratio, manual dose amounts, Refill and Graph" width="560">

**Manual doses:**

- Each head has − and + to choose its amount (0.5 ml steps up to 2 ml, then 1 ml). The amounts are remembered. A manual dose can never be more than that head's daily dose.
- **Keep in ratio** (Red Sea 4-part program only, ticked by default): set the amount on Part 1 and hold its **Dose** – the other parts are queued in the same ratio as their daily doses, and show "follows Part 1".
- Untick it, or with any other program, to dose each head on its own with its **Dose** button, or all of them with **Dose all**.
- A head the ReefDose has already dosed or queued manually itself is skipped, so nothing is doubled.

**Refill, 4-part program:** when you put new bottles on, tap **Refill** at the top of the Dosing dial (next to Graph). The top line shows what the ReefDose thinks is left in Parts 1–4. Hold the button for your pack size for 2 seconds:

- **Small kit** – 0.5 / 1 / 0.25 / 0.25 L
- **Medium kit** – 1 / 2 / 0.5 / 0.5 L
- **Large kit** – 2 / 2 / 1 / 1 L. The Large pack's Part 2 comes as two 2 L bottles used one after the other, so it sets Part 2 to 2 L.
- **Part 2 bottle** – when the first Part 2 bottle runs out and you put the second one on: sets Part 2 to 2 L and leaves the others alone.

<img src="images/dose4_refill.png" alt="Refill on a 4-part program: what's left now and the kit buttons" width="560">

The bottle sizes on the settings page are updated to match, so the ring starts full. The ReefDose keeps 4-part programs in ratio and may rescale the other parts when one changes, so Reef Watch Pro sets Part 1 first, then the others, reads all four back and sets again any that moved; the button's line turns green when it's done. If a level won't stay, the line says which part and what it reads – check it in the ReefBeat app. **Back** returns to the dosing controls.

**Refill, any other ReefDose** (a 2-head one, or heads with your own supplements): tap **Refill** and each head has its own row.

1. Choose the new bottle's size with − / + (250 ml, 500 ml, 1 L, 2 L or 5 L). It starts at the size used last time.
2. Hold **Hold 2 s**. That head is set to full on the ReefDose, so ReefBeat shows it too, and the ring uses that size from then on.

<img src="images/dose2_refill.png" alt="Refill on a 2-head ReefDose: one row per head with the new bottle's size" width="560">

The top line shows what each head has left now. Refilling in ReefBeat instead still works – the dial reads the new level.

**Manual doses never disturb the schedule:**

- Before each one, Reef Watch Pro reads the ReefDose's upcoming scheduled doses and waits for a gap at least 10 minutes from any scheduled dose and from the previous manual dose, so two parts never meet in the tank.
- While it waits, the first part shows *Sent*, the next shows when it's due and the rest *Queued*; the button becomes **Cancel**.
- If the schedule can't be read, it waits and tries again rather than guessing. With a busy schedule only about one gap an hour is free, so Dose all for four parts can take three to four hours.
- Waiting doses are saved: after a restart (power cut or firmware update) it carries on with the parts still to go, and a part that has gone in is never sent twice.

**Return pump off:** turning the return pump off on the Pumps dial runs the **Sump maintenance** routine, so the skimmer, heater, UV, ozone, ATO, ReefDose and ReefMat go off with it. *Turn on* brings them back in the safe order (see Routines).

## Routines

Routines switch a group of equipment off with one button and bring it back in a safe order; tap **SYSTEM** at the top right to find them.

<img src="images/system.png" alt="The System view: your routines, each with Start, and the Maintenance and Event log buttons" width="560">

**One rule, always:** the return pump comes back first. Every other item waits its own number of minutes after the return pump has been confirmed running. This stops the sump overflowing and the skimmer flooding while the water level settles.

**Starting a routine:** hold its button for 2 seconds. Reef Watch switches the other items off first and the return pump last. Items that are already off when a routine starts are left alone.

**While it runs:** the System view with the routine's countdown comes up and stays on screen until the routine ends, however it was started (the Pro, the settings page or its schedule). You can still open another dial; after a minute without a touch the countdown comes back. 15 seconds after the routine ends, the dials return.

**Ending it:**

- **Timed** routines (such as Coral feeding) end by themselves. *End now* ends one early.
- **Countdowns:** while a routine runs, the System view shows its name and a countdown for each item (items that come back together share one), for example *Return pump 12:34* and *Skimmer, UV, Ozone 27:34*. A routine without a timer, such as Water change, shows how long it has been running. Ending a routine early brings the return pump back straight away; the other items still wait their minutes after it is running.
- **Until Finished** routines stay off until you hold **Finished** (with the return pump) or **Resume** (without it).
- While a routine runs, the System view shows it alone with a line per item: what's off and when it comes back.

| Routine | What goes off | How it comes back |
| --- | --- | --- |
| **Emergency** (red) | Return pump, skimmer, heater, fans, UV, ozone, ATO, ReefDose, ReefMat, lights, wave pumps | Until Finished. Return pump first; heater, fans and lights with it; wave pumps +5 min; skimmer, UV, ozone, ATO, ReefDose, ReefMat +15 min |
| **Coral feeding** | Return pump 30 min; skimmer, UV, ozone 45 min | By itself. Skimmer, UV and ozone at least 15 min after the return pump |
| **Water change** | Return pump, heater, wave pumps, skimmer, UV, ozone, ATO, ReefDose | Until Finished. Return pump first; heater with it; wave pumps +5 min; the rest +15 min |
| **Sump maintenance** | Return pump, heater, skimmer, UV, ozone, ATO, ReefDose, ReefMat | Until Finished. Return pump first; heater with it; the rest +15 min |
| **ReefWave maintenance** | Both wave pumps | Until Resume |
| **Skimmer maintenance** | Skimmer | Until Resume |

These are the routines Reef Watch Pro starts with. You can change them, rename them or add your own (up to six); see Editing routines.

**Emergency** leaves on any Power socket that feeds other ReefBeat devices (for example a "Main Kit" socket for the pumps and lights). Those devices are switched off themselves instead, so they come back in the right order.

**Missed doses:** when the ReefDose comes back on, it makes up the doses it missed by itself, with the gap between heads set in ReefBeat (10 minutes by default).

**While a routine runs,** the on/off buttons for its items are locked, and the alerts it causes on purpose (pump stopped, socket off) are hidden. The top bar shows the routine instead.

## Editing routines

Routines are edited in a browser at `http://reefwatchpro.local/routines`, or with **Edit routines** on the settings page.

1. **Pick a routine** from the buttons at the top, or press **+ New routine** (up to six).
2. **Name it.** The name is what its button says in the System view.
3. **Tick the items** it should switch off. Every Power socket (by its ReefBeat name), both ReefRun pumps and every Red Sea device are listed.
4. **Set "Off for"** for each item: *Until Finished*, or a number of minutes.
5. **Set "Back on after the return pump"** for each item: how many minutes after the return pump is confirmed running it comes back. 0 means straight away with the return pump. The return pump itself always comes back first.
6. Press **Save routines**.

**Deleting:** choose the routine, press **Delete this routine**, then **Save routines**.

**While a routine is running,** changes can't be saved; save them once it has finished.

**Renamed a socket in ReefBeat?** Its routine items then show *(not found)*. Untick them, tick the socket under its new name and save.

## Safety

Reef Watch Pro is built so that nothing switches by accident and nothing is forgotten off.

- **Hold to confirm:** every control needs a 2- or 5-second hold.
- **Return pump first:** while the return pump is off, the skimmer, UV and ozone can't be turned back on; their buttons say why. Routines always bring the return pump back first and check it is really running before anything else comes back.
- **Nothing is left off silently:** anything switched off from the Pro is labelled *switched off from Reef Watch* on its button and listed in the top bar until it's back on.
- **Manual off stays off:** a single device or socket you switch off stays off until you turn it back on. Routines are the way to switch things off with an automatic return.
- **Restarts:** a running routine is saved before anything is switched off. If Reef Watch Pro loses power or restarts, it carries on where it left off when it comes back, in the same safe order.
- **A device doesn't answer:** Reef Watch retries every 30 seconds and shows a red alert, for example *Return pump not running – other items held off*. If the return pump never comes back, the skimmer and the rest stay off.

**Important:** Reef Watch Pro is the timer for its routines. If it is unplugged or loses Wi-Fi for good during a routine, the items it switched off stay off until it is back. Keep it powered, and check your tank if a routine has been running much longer than expected. The ReefBeat app can always switch any device back on.

Reef Watch Pro is not made or supported by Red Sea. It uses the devices' own local controls, which can change with a Red Sea firmware update.

## Using it away from home (VPN)

Reef Watch Pro can be used somewhere else and still show and control your tank. It connects back to your home router through a WireGuard VPN and talks to your devices as if it were at home.

**What you need:** a home router with a WireGuard VPN server (many Asus, Fritz!Box, GL.iNet and similar routers have one), with access to the home network (often called *Access Intranet*) switched on.

1. **On the router:** switch on the WireGuard server and add a client for the Pro (its own client, separate from a Reef Watch Lite). Switch on the pre-shared key if the router offers it; the router creates it for you. Export (download) the client's config file.
2. **Second Wi-Fi:** on the settings page, under **Wi-Fi**, enter the other place's network as the **second network**. The first network is treated as home.
3. **VPN:** in the **VPN** section, tick **Use the VPN when away from home**, open the config file in a text editor and paste all of it into the box. Fill in **Router port** only if it differs from the one in the config. Press **Save changes**.
4. **Check:** the status line under the box shows *on home Wi-Fi - not needed* at home. Away from home it shows *connected*, and the System view reads **VPN HOME**.

The VPN is only used when the Pro is not on your home Wi-Fi. If the tunnel can't connect, the status line says why and the Pro tries again every minute; connections and disconnections are in the event log. Controls, routines and manual doses work through the VPN, but they need it to stay connected: keep the Pro at home if you rely on routines.

**Security:** the config contains the private key that lets a device into your home network. It is kept on the unit and is never shown again on the settings page. If the Pro is lost or passed on, delete its client on the router or factory-reset it.

## Screen at night

Between the **Screen off at** and **Screen on at** times (settings page, Display) the screen is off. Touch it to turn it on for 15 minutes – that first touch only wakes it, so it can't press a button. A problem that needs you – a red alarm such as a leak or an ATO stop, or an amber one such as a full skimmer cup – turns the screen on and keeps it on until it is cleared.

The Pro's backlight can only be fully on or off, so instead of dimming it can lay a dark **night shade** over the picture (settings page: *Night shade %*, 0 = off), either from sunset to sunrise or between set hours. For sunset and sunrise enter your latitude and longitude (search the web for your town plus "latitude longitude"); there is no built-in location, and the page shows today's times.

## Backup & restore

On the settings page, **Download backup** saves every setting to a file named like `reefwatch-pro-backup-20261111.json`: Wi-Fi (including passwords), device addresses, alarm ranges, pages, screen, dosing labels and colours, and your routines. Tick **Include the VPN config** to add the VPN settings too (they contain a private key). Keep the file somewhere safe – it contains your Wi-Fi password.

To restore, choose the file under **Restore from a backup file** and press **Restore**. You'll be asked to confirm; the settings are loaded, the unit reconnects if the Wi-Fi changed, and the page reloads. The same file sets up a replacement or a second Reef Watch Pro in one go. Not included: the update password and the manual dose amounts.

## Feeder (EHEIM autofeeder+)

Optional. Enter the feeder's IP address under *EHEIM autofeeder+* on the settings page (blank = no feeder; nothing changes). Reef Watch Pro talks to the feeder over your home Wi-Fi, the same way the EHEIM web page does, and reads it every 5 minutes (every minute while it isn't answering, and 5, 20 and 60 seconds after any button you press, so an alert clears within seconds).

**FEEDER button:** next to SYSTEM in the top bar, showing how much food is left (*FEEDER · 98%*). It turns amber when the food is low or for *FEEDER · OFFLINE*, and red for *FEEDER · EMPTY*, which is also a red alarm. The next feed time is on the feeder dial.

**Feeder view:** tap the button. The dial shows the food level as the ring, the next feed and its turns, and when it last fed today. The buttons (hold to confirm):

<img src="images/feeder.png" alt="The feeder view: next feed on the dial, and the feeder's buttons" width="560">

| Button | What it does |
| --- | --- |
| Feed now (2 s) | One feed straight away |
| Skip today (2 s) | No more feeds today (a fasting day); Feed today after all undoes it. Resets the feeder's food level to 100% |
| Drum refilled (5 s) | Tells the feeder the drum is full again |
| Drum empty – zero (5 s) | Sets the scale's zero point. Take the drum off the feeder first, as EHEIM's instructions say |
| Overfeed protection (2 s) | Turns the feeder's overfeed protection on or off: when on, feeds started by touching the feeder are limited to 3 turns a day (scheduled feeds are not affected). Resets the feeder's food level to 100% |

**Food level:** the feeder weighs its drum, so the level only works once its zero point is set: take the drum off the feeder, hold *Drum empty – zero*, put it back filled, hold *Drum refilled*. If the drum or hopper has been off the feeder and the level looks wrong (or *Feeder empty* comes up with food in it), do this again. After that hold *Drum refilled* each time you top it up.

**Schedule:** tap *Schedule* at the top of the feeder view.

<img src="images/feeder_sched.png" alt="The feeder schedule: days, feed times, turns, Add feed and Save" width="560">

- Tap the days on or off (M T W T F S S). The days apply to every feed.
- Move each feed with − / + (15 minutes a step), and tap its turns to choose 1 or 2 (the feeder's limit).
- *Remove* a feed, or *+ Add feed* (up to 4).
- Nothing is sent until you hold *Save* for 2 seconds. It's saved the same way as the feeder's own web page does it.

**Resets the food level:** the feeder resets its level to 100% whenever its settings are saved – from its own web page too. Saving the schedule, *Skip today* and *Overfeed protection* all do this, so each says *Warning: resets food level to 100%*. Afterwards, hold *Drum refilled* or zero it again if the drum isn't full.

The touch area on the feeder itself can't be switched off; overfeed protection is the only limit on it. The random fasting day stays as set in the feeder.

**If the feeder keeps going offline:** some routers and the feeder don't get on, and it can stay connected to the Wi-Fi but lose its network address. Its own feeding schedule carries on meanwhile.

- Unplug the feeder for 30 seconds and plug it back in. If it still doesn't come back, restart the router's 2.4 GHz Wi-Fi.
- The usual cause is the feeder missing the router's reply when it renews its network address. It then drops off when its DHCP lease runs out, often about 24 hours after it last connected. Setting a longer DHCP lease time on the router (7 days, for example) makes this come round less often.
- On an ASUS router running Asuswrt-Merlin you can fix the cause, by having the router send the feeder's replies as broadcasts. Turn on *Enable JFFS custom scripts and configs*, add the two lines below to `/jffs/configs/dnsmasq.conf.add` with your feeder's MAC address, then restart the router. Other routers that use dnsmasq take the same lines. With this and a lease that never expires, our test feeder went from dropping off daily to staying online.
  - `dhcp-mac=set:feeder,AA:BB:CC:DD:EE:FF`
  - `dhcp-broadcast=tag:feeder`
- The feeder has no setting for a fixed address. Reserving one for it on the router keeps the address the same, but doesn't cure the drop-outs.


## Maintenance reminders

Reef Watch Pro can remind you of your own cleaning and replacement jobs, such as cleaning a pump every 6 months or replacing a UV bulb every year. Nothing is sent to any device: each reminder simply counts down from the date the job was last done.

**Setting them up:** on the settings page, open **Alerts · Maintenance reminders**.

<img src="images/maint_web.png" alt="Maintenance reminders on the settings page" width="560">

- Give each job a name, how often it's due (in days, weeks or months) and the date it was last done. The status column shows when it's next due.
- **+ Add reminder** adds a job, up to 12; **×** removes one. Press **Save changes** in the bar at the bottom.
- **Done** marks a job as done today and starts its countdown again. If you have unsaved changes to the list, save them first.
- A job you've never done (or don't know when you last did) can be given a rough date: the countdown runs from whatever date you enter.

**When a job is due:** the top bar says **MAINTENANCE DUE** in yellow, as long as nothing more serious needs showing there. Yellow is used for maintenance throughout, so it isn't confused with an amber warning. A reminder never stops the screens rotating.

**The Maintenance list:** tap MAINTENANCE DUE, or SYSTEM and then **Maintenance** (yellow with a count while something is due).

<img src="images/maint.png" alt="The Maintenance list: soonest due first, with Hold to reset on each row" width="560">

- The jobs are listed soonest due first, with how many days are left (or how overdue it is) and how often it's due. With more than fit, swipe the list up.
- The dial on the left shows how many are due and what comes next.
- Once you've done a job, **hold its row for 2 seconds**: the countdown starts again from today.
- **Controls** goes back to the routines.

Due jobs and resets are written to the event log, and the list is included in backups.

## ReefBeat cloud status

Each Red Sea device reports whether it is connected to the ReefBeat cloud, and Reef Watch Pro asks every one of them every couple of minutes. When some are not connected (for example during ReefBeat maintenance), the SYSTEM button shows **REEFBEAT OFFLINE** in amber with how many are still connected (**7/10**), and the System view shows how many are off (**REEFBEAT 4 OFF**, or the device's name if it fits: **REEFBEAT OFF: WAVE 1**; **REEFBEAT CLOUD OFFLINE** when none are connected). The event log names the devices that dropped off and when they came back. A device only counts as off after two readings in a row, so a brief blip doesn't raise a warning. This only affects the ReefBeat app – Reef Watch Pro always talks to your devices directly, so everything on it keeps working.

## Graphs

Reef Watch Pro keeps a history of your readings so you can see trends, not just the number right now.

<img src="images/temp_graph.png" alt="A temperature graph: 24 h, 7 days or 30 days" width="560">

- **On the screen:** open the Temperature, pH, Salinity, ORP or Power dial and press **Graph**. Choose **24 h**, **7 days** or **30 days**; the minimum, average and maximum are shown underneath. On the ATO dial the graph shows the top-up per day, and on the Dosing dial the amount dosed per part per day, for the last 14 days. Press **Controls** to go back.
- **On the settings page:** **Open graphs** shows every reading over 24 hours, 7 days or 30 days, plus top-up and dosing per day for the last 30 days.
- **How it's kept:** readings are averaged every 5 minutes and kept for 7 days, hourly averages are kept for 30 days, and daily totals for 30 days. Everything sits in one fixed-size file of about 30 KB that is overwritten in place, so it never grows. It is saved every 30 minutes; a factory reset clears it.
- **New units start empty:** the graphs fill in as readings come in.

## Event log

Reef Watch Pro keeps a log of everything that happens to your devices, so you can always see what changed and who changed it.

<img src="images/events.png" alt="The event log on the Pro, newest first" width="560">

- **What it records:** every device switched on or off or changing mode; devices going offline and coming back; pumps paused and running; Power sockets switched; probes disabled or enabled; alerts starting and clearing; every command the Pro sends and whether it worked; routine steps; and manual doses.
- **Who did it:** entries caused by the Pro are tagged *Reef Watch*. A change the Pro did not make, for example something switched off in the ReefBeat app, says *(not from Reef Watch)*.
- **On the screen:** **tap SYSTEM at the top right** and press **Event log** for the latest 40 entries (scroll for more). Press **Controls** to go back.
- **On the settings page:** **Open event log** shows the last 30 days, with filters by type and device and a **Download CSV** button for a spreadsheet.
- **It can't fill up:** the log never uses more than 256 KB of the unit's storage. When it is full the oldest half is dropped, and nothing older than 30 days is shown. The same event repeated within 10 minutes is counted (for example *offline (x3)*) instead of logged again. Restarts and updates keep the log; a factory reset clears it.

## Updating the firmware

Updates install over Wi-Fi and take about a minute; your settings and routines are kept.

**New versions:** once a day Reef Watch Pro asks GitHub, where Reef Watch is published, whether there is a newer version. When there is, the SYSTEM button shows **UPDATE FIRMWARE** in green. To install it:

1. Tap **SYSTEM**. It opens on **What's new** – the notes of every version newer than yours – with **Update firmware** above them.
2. Hold **Update firmware** for 5 seconds. The screen turns black around the *Updating firmware* pop-up, which shows the download progress.
3. After a 10-second countdown the screen goes dark for about 20 seconds while the update is written, and the Pro restarts by itself.

If the download stops for 90 seconds (the connection to GitHub dropped), the Pro says *Update stalled* and restarts on the version it had; try again later. **Routines** goes back to the usual System view, where a green **What's new** button brings the notes back while the update waits.

The **Firmware update** card on the settings page shows the same notes, with **Install** (it needs the update password) and **Check now**. Nothing installs by itself. To stop it asking GitHub, set *Check for firmware updates once a day* to 0 on the settings page.

To install from a file instead:

1. Download the new **update file** (`reefwatch-pro-x.y.z.bin`) from the Reef Watch releases page.
2. Open the settings page and scroll to **Firmware update**.
3. Choose the file, enter the update password (`reefota` unless you changed it) and press **Upload & install**.
4. The screen turns black around the *Updating firmware – do not unplug* pop-up, which shows the download progress. The whole update is downloaded first; then the pop-up shows Warning – install starting in 10… (screen will go blank for 20 seconds – do not unplug) and the screen goes dark while the update is written (writing flash interrupts the picture). This is normal: don't unplug it; the Pro restarts by itself. The dials come back after the restart.

**Do not unplug** Reef Watch Pro during an update. If an update is interrupted, the previous version keeps running; simply try again.

**Automatic roll-back:** Reef Watch Pro keeps the previous version alongside the new one. A new version must run for 90 seconds before it is trusted. If it fails to start properly three times in a row, Reef Watch Pro switches back to the previous version by itself and shows *Update failed – back on the previous version* for 20 seconds. No cable or computer is needed.

**Full image (USB):** a `reefwatch-pro-x.y.z-full.bin` file is also provided, for a blank board or a recovery over USB. Use the board's **UART** USB-C port with its UART switch on **UART1**, and flash it at address 0x0 with a tool such as esptool or the Espressif web flasher.

## Settings page

Everything about Reef Watch Pro is set on its settings page at `http://reefwatchpro.local/`.

<img src="images/settings.png" alt="The settings page: the menu on the left and one section at a time" width="560">

- **Menu:** the list on the left (a row of tabs on a phone) opens one section at a time, grouped as Setup, Screen, Alerts, System and Tools.
- **Saving:** as soon as you change something, a bar appears at the bottom, for example *2 unsaved changes · Pages, Wi-Fi*. **Save changes** sends only what you changed; **Undo** puts it all back.
- **Changed but not saved** boxes, and their sections in the menu, are marked in amber, and the page asks before you leave with unsaved changes.
- Buttons that do something straight away (Scan, Check now / Install, Download backup, Open graphs, Open event log) work on their own and don't need saving.

| Section | What it sets |
| --- | --- |
| Status | Live readings and which devices are online |
| Wi-Fi | Your home network name and password |
| Red Sea devices | Each device's address, and **Scan network for devices** |
| Alarm ranges | Tick *Use the ranges set in the ReefBeat app* (recommended) to use, and see, the normal / warning / critical bands from your ReefControl; untick to enter your own (critical below, normal from, normal to, critical above per probe); SG or ppt |
| Warnings & maintenance | ATO reservoir size in litres (used by the ATO ring and Reservoir refilled); switch devices back on after a network drop; check for firmware updates once a day; ATO, dosing and fleece warning levels; probe calibration interval and dates; ReefMat new roll length (replaced by the length your last roll really gave once a roll has run out) |
| Display | Auto-rotate on/off and seconds per screen (20 by default); brightness; night hours |
| Maintenance reminders | Your own cleaning and replacement jobs: name, how often, last done (see Maintenance reminders) |
| Temperature source | The order of probes the water temperature is taken from (pH/Temp, Salinity/Temp, ATO, Power), if the first is off or faulty |
| Dosing | Red Sea bottle colours or your own; short labels per head; a second ReefDose |
| Pages | Which dials are shown |
| Routines | **Edit routines** opens the routine editor |
| Passwords | Change the firmware update password (the page warns while it is still reefota); set an optional settings page password (user name reefwatch) |
| About | Licence (free, open source, GPL-3.0; not affiliated with Red Sea), credits, project and sponsor links |
| Firmware update | Install a new version (see Updating the firmware) |
| Raw device data | What a device reports, for troubleshooting |

**Brightness on the Pro:** the 7-inch backlight is on or off only. Any brightness above 0 means on; a night brightness of 0 turns the screen off during the night hours, and a touch wakes it.

**Resetting:** open SYSTEM and hold the dial on the left for 10 seconds for *Reset password* (update password back to `reefota`, settings page password removed) or *Factory reset* (erases all settings, including Wi-Fi, and starts setup again; your routines are kept).

## Troubleshooting and FAQ

| Problem | What to do |
| --- | --- |
| A dial says *offline* | Check the device works in the ReefBeat app, then check its address on the settings page. If your router gave it a new address, update it there and reserve it in your router. |
| A button stays grey | It isn't available right now; its second line says why (for example *return pump must be on first*, or a routine is running). |
| A control says *Didn't work* | The device didn't accept the command. Check it is online and try again. The number shown is the device's reply, useful if you report it. |
| Something is off and I don't know why | Look at the dial's title: *OFF BY REEF WATCH* (amber) means the Pro or a routine did it; *OFF UNEXPECTEDLY* (red) means something else did (the ReefBeat app or cloud, or the device). The event log says when. A running routine shows in the System view. |
| The screen went dark | An update is installing (it comes back by itself), or night brightness is 0 and it's night (touch to wake). |
| *Update failed – back on the previous version* | The new firmware didn't start properly, so Reef Watch Pro went back to the old one. Nothing is lost; try the update again or report it. |
| Forgotten the update password | Open SYSTEM and hold the dial on the left for 10 seconds and choose *Reset password*. |

**Does it change my ReefBeat settings?** No. It only reads your devices and switches them off and on when you ask. Programs, schedules and ranges stay as you set them in ReefBeat.

**Does it need the internet?** No. Everything happens on your home network. It only uses the internet to set its clock.

**Can I still use the ReefBeat app?** Yes, side by side. If you switch something back on in the app during a routine, Reef Watch Pro won't switch it off again; when the routine ends it simply sends the same "on" again.

**What happens if the power goes off during a routine?** When Reef Watch Pro starts again it carries on with the routine, bringing things back in the same safe order.

**Which probe gives the water temperature?** The first available one in the order set under *Temperature source* (pH/Temp first by default). If that probe is off or faulty, the next one is used and the Temperature dial says *BACKUP SENSOR*.
