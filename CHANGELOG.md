# Changelog

All changes to the Reef Watch firmware and its accessories. Newest first.
Dates are UK time. From 1.9.8 onwards every change is also a commit in this repository.

# Reef Watch Pro (7" display and control)

## Pro 1.0.79 — 30 Dec 2026
- **ReefMat and ReefATO+ dials always show their name,** with the status on its own line below it: *REEFMAT* – *NEARLY FINISHED*, *ROLL JAMMED*, *ROLL FINISHED*, *SWITCHED OFF*; *REEFATO+* – *LEVEL · DESIRED*, *3 DAYS LEFT*, *PUMP BLOCKED*. An alert used to take the name's place.
- **ReefMat dial:** shows the average fleece used per day as well as today's, and today's figure stays when the roll counter is at 0. The counter's message is on two lines (*COUNTER AT 0*, *0.3 M PAST*), clear of the ring.
- **Clearer ReefMat alarms:** in red, the status says what is wrong and the bottom line what to do: *ROLL FINISHED* – *FIT A NEW ROLL*; *ROLL JAMMED* – *ROLL MAY BE OUT* near the end of a roll, or *CHECK THE FLEECE* part-way through one.
- **Fix: a ReefMat jam with the roll counter at 0 raised no alarm.** The amber *Fleece nearly finished* warning hid it. A jam now always raises the red alarm.
- **Bigger water-level icon on the ReefATO+ dial,** beside the days left. It uses the ATO's own three levels, with the target marked on both sides of the tank: *BELOW* (amber), *DESIRED* (green) and *ABOVE* (amber; it wasn't recognised before). When the reservoir is empty the tank is empty too, and red.
- **ReefDose dials:** each head's ml dosed today is beside its name, in the head's colour, over a longer bar with the days left at its end. The bottom figure used to run into the ring once that head had finished its day's dosing.
- **Autofeeder:** it is now counted in the devices online on the System page, and the event log records it going offline and coming back. The manual's note on a feeder that keeps going offline has been rewritten with the cause and what cures it.
- **Manual:** new pictures of the dials, and why a ReefMat can jam at the end of a roll before it reports the roll finished.

## Pro 1.0.75 — 23 Dec 2026
- **Maintenance reminders:** your own cleaning and replacement jobs (a pump every 6 months, the UV bulb every year…), each with its interval in days, weeks or months and the date it was last done. Set them up on the settings page under Alerts · Maintenance reminders (up to 12). When one is due, the top bar says **MAINTENANCE DUE** in yellow – tap it, or SYSTEM then **Maintenance**, for the list, soonest due first, and hold a row for 2 seconds once the job is done to start its countdown again. A reminder never stops the screens rotating, and anything more serious still takes the top bar. Due reminders and resets are written to the event log, and the list is part of backups.
- **Gentler on the autofeeder:** Reef Watch keeps one connection to the feeder open and reads it over that, as the EHEIM web page does, instead of opening a new one for every read. The manual has a new note on what to try if the feeder keeps going offline.

## Pro 1.0.72 — 19 Dec 2026
- **Devices switched back on after a Wi-Fi restart:** when the router or its Wi-Fi restarts, Reef Watch Pro drops off the network too, so it couldn't see the devices drop and left a device that switched itself off in that moment off, with its alarm. The Pro's own Wi-Fi coming back now counts as a network drop as well.

## Pro 1.0.71 — 18 Dec 2026
- **Tidier settings page:** a menu down the side (Setup, Screen, Alerts, System, Tools; a row of tabs on a phone) shows one section at a time instead of one long page, and the separate *Save settings* buttons are replaced by one Save bar at the bottom that appears when something has changed (*2 unsaved changes · Pages, Wi-Fi*), with **Undo**. Changed boxes and sections are marked in amber, and the page warns before you leave with unsaved changes. Only what you changed is sent, so saving one setting can no longer switch pages or other settings back as a side effect.
- **Routine countdown stays on screen:** when a routine starts (from the Pro, the settings page or its schedule), the System view with the routine's countdown comes up and stays until the routine ends, instead of going back to the dials after a minute. You can still open another dial; after a minute without a touch the countdown comes back. 15 seconds after the routine ends, the dials return.
- **Feeder on the Alarms screen:** a feeder alarm (*Feeder empty*) shows the feeder's own dial on the Alarms screen; tap it for the feeder view and its buttons.
- **Feeder alerts clear straight away:** after a feeder button (zero, drum refilled, feed now and the others), the feeder is read again 5, 20 and 60 seconds later instead of at its next 5-minute check, so a cleared alert disappears within seconds. The zero button now says *Drum off the feeder*, as in EHEIM's instructions.
- **Devices switched back on after short network drops too:** any device dropping off or coming back now counts as a network drop for all of them, so a device that switches itself off after a Wi-Fi blip too short for it to show as offline is put back on as well.
- **Fix: Dosing 2 and Feeder pages unticked after a restart.** On units first set up with version 1.9, an old page setting was read again on every start, switching the Dosing 2 and Feeder pages off after each update or power cut. If they are off after this update, tick them once more and they stay ticked.

## Pro 1.0.65 — 16 Dec 2026
- **Controls tidied:** after opening the Dosing dial, other dials' buttons could show a stray − / + amount (for example on *Skip today* or a routine); each dial now starts clean. Long titles in the full-size view no longer run under the Graph button (the Power dial is just *POWER*), and dosing rows use the head's short label from the settings page.
- **Manual with pictures:** the user manual now has screenshots of the dashboard, the top bar and each dial's controls, with the long sections split into steps and lists. The web interface can open any dial or view for a screenshot, which is how the pictures were taken.

## Pro 1.0.62 — 15 Dec 2026
- **Clearer ReefDose dials:** each head's name is centred with a longer bar under it for today's dosing (ml today on the left, days left on the right). The dials are titled by size – *REEFDOSE 4*, *REEFDOSE 2* – and a 2-head ReefDose gets its own layout, with room for longer names and half the ring per head (head 1 the left half, head 2 the right, filling up from the bottom).
- **Switched-off heads:** a ReefDose head switched off in ReefBeat (its schedule off) shows *off* in amber where its days left would be, and never counts as empty – before, it raised a false *empty* alarm.
- **New devices show up by themselves:** entering a device's address on the settings page for the first time turns its page on (a second ReefDose used to need *Dosing 2* ticked as well). The Pages ticks are only for hiding a page you don't want.
- **Gentler on the autofeeder:** the feeder is read every 5 minutes instead of every 30 seconds (every minute while it isn't answering, and straight after a button press), and each connection is closed properly so the feeder frees it at once.
- **Refill for any ReefDose:** a ReefDose not on the Red Sea 4-part program (such as a 2-head one) now has **Refill** too, with one row per head: pick the new bottle's size (250 ml to 5 L) and hold, and that head is set to full; the dial's ring uses that size from then on.

## Pro 1.0.55 — 14 Dec 2026
- **Clearer top bar:**
  - The banner now reads *ALL OK* (green), *WARNING* (amber) for any warning, or *ATTENTION REQUIRED* (red) for any alarm. The details are on the alarms screen, the dials and the SYSTEM and FEEDER buttons, and tapping the banner jumps to the problem. The banner sits right next to the buttons.
  - The **SYSTEM** button says how your devices are doing, in the same colours: *SYSTEM · ONLINE · 10/10* (green), *SYSTEM · DEVICE OFFLINE · 7/10* when devices aren't answering (amber), and *SYSTEM · REEFBEAT OFFLINE · 7/10* when devices can't reach the ReefBeat cloud (amber; they still work locally). The count is the devices that are fine. If no device answers at all (usually Reef Watch has lost Wi-Fi) it shows *DEVICE OFFLINE · 0/10* in red and raises a *No devices answering* alarm.
  - The **FEEDER** button shows the food left (*FEEDER · 98%*); the next feed time is on the feeder dial.
  - When the top bar is short of room, the date steps aside; the time always stays.
- **Feeder controls:**
  - *Overfeed protection* can be turned on or off. When on, feeds started by touching the feeder are limited to 3 turns a day; scheduled feeds are not affected.
  - The schedule offers 1 or 2 turns a feed (the feeder's limit).
  - *Skip today*, *Overfeed protection* and saving the schedule all send the feeder's settings, and the feeder resets its food level to 100% whenever that happens (from its own web page too). Each now says so in amber.
- **Updates without flicker:** once an update has downloaded, the pop-up counts down *Warning – install starting in 10… – screen will go blank for 20 seconds – do not unplug*, then the screen goes dark while the update is written and the Pro restarts by itself. Same for an update file uploaded from a computer. The dials behind the pop-up are no longer redrawn while it downloads.
- **Much faster uploads from a computer:** an update file uploaded on the settings page now takes about 30 seconds instead of several minutes.
- **What's new:** longer notes are shown in full, so a jump over several versions lists everything that changed.

## Pro 1.0.46 — 14 Dec 2026
- **Uploads from a computer download first too:** an update file uploaded on the settings page (or pushed from a PC) is now received whole into PSRAM and then written to flash in one go (*Installing – do not unplug*, about 15 s), like updates from GitHub. Before, it was written as it arrived, which was slow and could hang.

## Pro 1.0.45 — 14 Dec 2026
- **Feeder dial:** the food level now sits in the title above the next feed (*FEEDER · 100%*, *FEEDER · LOW · 18%*), so the bottom line no longer runs off the edge; that line now just gives the feed times and days.

## Pro 1.0.44 — 14 Dec 2026
- **Fixes 1.0.41 and 1.0.42 not starting:** the feeder's Schedule screen crashed the Pro as it started (its Save button reacted before it was fully built), so the Pro went back to the previous version by itself. Includes everything in 1.0.41 (EHEIM autofeeder+) and 1.0.42 (update downloaded first, then installed; pop-up with progress; stalled updates give up; What's new never blank).

## Pro 1.0.42 — 14 Dec 2026
- **Update screen:** the *Updating firmware* pop-up now stays on, on a black screen, showing the download progress, instead of a 20-second countdown and the backlight going off.
- **Download first, then install:** an update from GitHub is now downloaded whole into the Pro's PSRAM and only then written to flash, in 10–15 seconds (*Installing – do not unplug*). The screen stays steady during the download, and a download that stalls never touches flash.
- **A stalled update gives up:** if the download from GitHub makes no progress for 90 seconds, the Pro shows *Update stalled* and restarts on the version it had (a half-written update is never used), instead of waiting with the screen dark.
- **What's new is never blank:** GitHub can serve a new version number a few minutes before its notes; the Pro now fetches the notes again 10 minutes later if they don't include the version on offer.

## Pro 1.0.41 — 14 Dec 2026
- **EHEIM autofeeder+ (optional):** enter the feeder's IP on the settings page and a FEEDER button appears in the top bar with the next feed time (amber when food is low or the feeder is offline, red when the drum is empty, which is also an alarm). Tap it for the feeder view: food level, next and last feed, and Feed now, Skip today, Drum refilled and Drum empty – zero. *Schedule* edits the days and up to 4 feeds (time and turns), sent to the feeder only when Save is held. Talks to the feeder directly over Wi-Fi; nothing changes without a feeder IP.
- **Top bar:** when space is short the date and time step aside first, then the FEEDER button shrinks to its icon, so the banner and the SYSTEM button stay whole (this also stops the banner running under a long SYSTEM button).

## Pro 1.0.40 — 14 Dec 2026
- **Update screen stays put:** while an update downloaded from GitHub, a once-a-second Wi-Fi check took the update pop-up away, which switched the screen back on, flashed up the System view, and then started the 20-second countdown again. The pop-up and the dark screen now stay until the Pro restarts.

## Pro 1.0.39 — 14 Dec 2026
- **Lights dial icon:** the circle behind the icon is now solid, so it shows on the 7-inch screen (it was too faint to see).
- **Less memory for update checks:** the once-a-day check with GitHub, and installing an update, used about 90 KB of the fast memory Wi-Fi relies on. That memory now comes from the large PSRAM instead, so a check uses about 18 KB, and the web page stays responsive while an update downloads.

## Pro 1.0.38 — 14 Dec 2026
- **Lights dial icon:** the sun, cloud, sunrise and sunset icons now sit in their own soft circle, lower down and clear of the ring (they ran into it), with the title, program name and figures moved down to make room.

## Pro 1.0.37 — 14 Dec 2026
- **Sunrise and sunset ring:** during a staggered sunrise the ring on the Lights dial now fills from empty to full over the sunrise (twice the stagger set in ReefBeat – 30 minutes with 15), and during a staggered sunset it empties from full to nothing, so it shows how far through it is. Change the stagger in ReefBeat and the ring follows. The rest of the day the ring shows brightness as before.

## Pro 1.0.36 — 14 Dec 2026
- **What's new on the screen:** while an update is waiting, tapping SYSTEM opens on *What's new* – the notes of every version newer than yours, newest first – with *Update firmware* (hold 5 s) above them. *Routines* goes back to the usual System view, which has a green *What's new* button (the event log button is shortened to *Log* beside it). The update row now reads *To 1.0.36 · this unit has 1.0.35*.
- **Update screen:** the update pop-up and its countdown now sit on a black screen, so nothing around them moves before the screen goes dark.

## Pro 1.0.35 — 13 Dec 2026
- **Sun and clouds on the lights dial:** a sun above the title by day; while the program's clouds are actually running it changes to the light, moderate or heavy cloud icon, and the title reads *LIGHTS · CLOUDS*. The bottom line gives today's cloud times from the lights' own schedule (*CLOUDS 14:30–17:30*, then *CLOUDS UNTIL 17:30* while they run), or *NO CLOUDS*.
- **Staggered sunrise and sunset:** with ReefBeat's staggered sunrise on, the dial reads *Sunrise* (amber, rising-sun icon) from the first light coming on for twice the stagger, and *Sunset* (orange) for twice the stagger up to the last light going off, with *STAGGERED · 15 MIN* below. A light still waiting shows *on at 10:15*; one already out shows *off*, and one still on its *off* time.

## Pro 1.0.34 — 13 Dec 2026
- **Firmware updates from the screen:** once a day the Pro checks GitHub for a newer version. When there is one, the SYSTEM button shows *UPDATE FIRMWARE* in green; tap SYSTEM and hold *Update firmware* for 5 seconds to install it. The settings page shows what's new – every version since yours – with Install (update password) and Check now. Nothing installs by itself; the daily check can be turned off on the settings page.
- **Put back on after a network drop:** some ReefBeat devices switch themselves off just after the Wi-Fi or ReefBeat cloud drops (seen with a ReefDose and a ReefLED after router restarts). Within 10 minutes of a device coming back, Reef Watch Pro now puts it back the way it was – at most twice an hour per device – and shows an amber *PUT BACK ON* note for 10 minutes. Switched off from the Pro, by a routine, or in the app with no network drop: left as it is. Can be turned off on the settings page.
- **Top bar:** the banner now sits between the clock and the SYSTEM button and can no longer run under it (*· SEE ALARMS* is dropped first when space is short); the ReefBeat cloud warning on the button is shortened to *REEFBEAT 4 OFF*.

## Pro 1.0.33 — 13 Dec 2026
- **Short rows centred:** a screen with fewer than six dials centres its bottom row – screen 1 with five dials shows three on top and ORP and ReefDose centred below (the second ReefDose fills the gap when it is set up).

## Pro 1.0.32 — 13 Dec 2026
- **Room for a second ReefDose:** screen 1 is now the water dials – temperature, pH, salinity, ORP, ReefDose and ReefDose 2 (when set up) – and screen 2 the equipment – power, lights, flow, pumps, ATO and ReefMat.
- **SYSTEM button:** the System dial has left the grid. The device count at the top right is now a **SYSTEM · 11/11** button (amber if a device is offline) that opens the System view: routines, event log, firmware version, VPN and memory.

## Pro 1.0.31 — 13 Dec 2026
- **Alarms screen:** while there is a red alarm an extra screen appears (red dot) holding only the dials with a red alarm, each with the reason in red as its title, and *ALARMS · N NEED YOU* along the bottom. The Pro goes straight to it and stays there instead of rotating; the screen buttons still reach the other screens, and after a minute without a touch it comes back. It disappears when the alarms clear. The top bar says *SEE ALARMS* when you are on another screen.
- **Off by Reef Watch, or off unexpectedly:** a device or named socket switched off from the Pro or by a routine now reads *OFF BY REEF WATCH* (amber, as before); switched off by anything else – the ReefBeat app or cloud, or the device itself – it reads *OFF UNEXPECTEDLY* and is a red alarm. (The Lite can't tell who switched something off, so it keeps the amber *SWITCHED OFF*.)

## Pro 1.0.30 — 13 Dec 2026
- **Every ATO stop is an alarm:** the ReefATO+ reports *pump_timeout* when its pump runs longer than its limit, and this wasn't recognised, so a stopped ATO gave no alert. Any ATO stop now raises a red alarm that stops the rotation – *ATO reservoir empty*, *ATO leak*, *ATO pump timeout*, *ATO pump blocked*, *ATO pump missing*, or *ATO fault* with the reason – and the ATO dial's title shows it in red. A state not seen before gives an amber warning that names it.
- **ATO controls say why it stopped:** on the ATO dial the ReefATO+ row reads *Stopped · pump timeout* (and so on) instead of *Running*, and **Resume ATO** says *Fix the cause, then hold*.

## Pro 1.0.29 — 8 Dec 2026
- **Refill on the Dosing dial:** with a Red Sea 4-part program, a new **Refill** button (next to Graph) shows the bottle levels and one button per pack size – *Small kit* (0.5 / 1 / 0.25 / 0.25 L), *Medium kit* (1 / 2 / 0.5 / 0.5 L) and *Large kit* (2 / 2 / 1 / 1 L: the Large pack's Part 2 is two 2 L bottles used one at a time) – plus *Part 2 bottle* for when the second 2 L Part 2 bottle goes on. Hold 2 s to reset the ReefDose's volume left; the dial's bottle sizes are updated too, so its ring starts full.
- **The levels stick:** on a 4-part program the ReefDose keeps the parts in ratio, so setting Part 1 could push Part 2 to 4 L. Reef Watch sets Part 1 first, then the others, reads all four back and sets again any part that moved; parts a refill doesn't cover (Part 2 bottle) are put back as they were. If a level still won't stay, the button says which part and the event log records it.

## Pro 1.0.28 — 2 Dec 2026
- **Heating and cooling on the temperature dial:** a flame and *HEATING* while the heater is on, a snowflake and *COOLING* while the cooling fans (or a chiller) are on – taken from the ReefControl Power sockets named heater / cooling, fan or chiller.
- **Screen buttons instead of swiping:** round arrow buttons at the left and right edges change dial screen; swiping no longer does (it was slow and often opened a dial by mistake). Auto-rotate is unchanged.
- **Only the round dial opens it:** taps in the empty corners around a dial no longer open it.

## Pro 1.0.27 — 21 Nov 2026
- **ReefMat jam at the end of the roll:** a jam once 90 % or more of the expected roll has been used now reads *ReefMat jammed – the roll may have run out* (dial: *ROLL MAY BE OUT*), since the ReefMat sometimes jams at the end of a roll instead of reporting it.
- **Roll length recorded at the roll change:** when a roll stops at its end (end of roll, or a jam near the end) and a new roll is then fitted, the old roll's real length is recorded for future estimates. A jam earlier on, or a roll swapped while still feeding, records nothing. Kept across restarts.

## Pro 1.0.26 — 21 Nov 2026
- **ReefMat roll end:** the ReefMat's roll counter is only an estimate (rolls vary, and some is used when fitting), so the counter reaching 0 is now an amber *Fleece nearly finished* warning that doesn't stop the page rotation; the dial shows *COUNTER AT 0* and how far past it the roll has gone. The red *Fleece roll finished* alarm now comes only from the ReefMat itself reporting the roll has run out.
- **Learns your roll length:** when the ReefMat reports a roll has run out, Reef Watch records how much that roll really gave (event log and settings page) and uses it for the days and metres left, and the ring, on the next roll.

## Pro 1.0.25 — 19 Nov 2026
- **Lights at night:** the night look now stays on from the lights' sunset until their sunrise, following the lights' own schedule. When the moonlight is on it shows *Moonlight* as before; after the moonlight hours it shows *Night* with tonight's moon phase, and at new moon (moonlight 0%) *New moon*. Lights switched off or set to manual keep the day look with *SWITCHED OFF*, so they're never taken for night.

## Pro 1.0.24 — 18 Nov 2026
- Build only: the firmware no longer contains the build computer's folder names (which included the user name). No change in use.

## Pro 1.0.23 — 18 Nov 2026
- **Ready for other people's tanks:** no device addresses are built in any more – a new unit finds your devices with *Scan network for devices*. (Units already set up keep their addresses.)
- **Passwords card:** the settings page warns while the update password is still the default (`reefota`), and you can now set an optional **settings page password** (user name *reefwatch*). *Reset password* on the System page removes it.
- **About card:** licence (GPL-3.0, free and open source), credits for the libraries and fonts used, and links to the project and to GitHub Sponsors. Reef Watch is not affiliated with Red Sea.
- The settings page's raw device data no longer shows a device's ReefBeat cloud key.
- Fix: screenshots from `/api/screenshot` were cut short.

## Pro 1.0.22 — 17 Nov 2026
- **ReefBeat status per device:** the Pro now asks each Red Sea device whether it is connected to the ReefBeat cloud (all of them every couple of minutes). Before, it relied on the devices' "internet connected" flag, which stays on during a ReefBeat outage or maintenance, so the warning never showed. When some devices are off the cloud the top bar shows *REEFBEAT: 4 OFFLINE* and the System dial the count (or the name, if it fits); when all are off, *REEFBEAT CLOUD OFFLINE* as before. The event log names the devices that dropped off and came back. A device counts as off after two readings in a row.
- **Alarm ranges on the settings page:** a tick box for *Use the ranges set in the ReefBeat app*; when ticked, the page shows the normal / warning / critical bands it reads from the ReefControl. Your own ranges now have the same four numbers per probe (critical below, normal from, normal to, critical above) instead of min/max with a 10 % warning band; existing settings carry over unchanged. Salinity unit is a drop-down. ATO, dosing, fleece and calibration settings moved to their own *Warnings & maintenance* card.

## Pro 1.0.21 — 14 Nov 2026
- System dial tidied: the firmware version is now directly under SYSTEM, and the line with the IP address is followed by **MEM** on its own line and then **UPTIME** (in days and hours after the first day). While a routine runs, the version line makes way for the countdowns.

## Pro 1.0.20 — 13 Nov 2026
- **Screen off at night:** set *Screen off at* / *Screen on at* on the settings page. In between the screen is off; a touch turns it on for 15 minutes (that touch presses nothing). A problem that stops the page rotation (leak, empty ATO, skimmer cup full...) turns it on and keeps it on until cleared.
- **Night shade:** the Pro's backlight can only be on or off, so at night a dark layer can be laid over the picture instead (*Night shade %*, 0 = off), from sunset to sunrise or between set hours. The brightness settings, which did nothing on the Pro, are gone from its settings page.
- **Sunset/sunrise timing** (with the Lite): enter your latitude and longitude; there is no built-in location.

## Pro 1.0.19 — 12 Nov 2026
- **Routine countdowns on the System dial:** while a routine runs, the device count makes way for the routine's name and a countdown per item, grouped when items come back together (e.g. Coral feeding: *Return pump 12:34*, *Skimmer, UV, Ozone 27:34* – 15 min after the return pump). Routines without a timer (e.g. Water change) show how long they have been running. The dial returns to normal when the routine ends.
- **Fix: routines missing the ReefPower sockets.** If the default routines are made before the ReefPower's sockets are known (first start or after a factory reset), the heater, fans, UV and ozone were left out for good – so Coral feeding didn't switch the UV and ozone off. The Pro now notes this and rebuilds the defaults once the sockets are seen (only if the routines haven't been edited). Routines are also in the settings backup (since 1.0.14).
- Releases of the Pro alone now go through the same release check (memory, web stress test, devices online).

## Pro 1.0.18 — 11 Nov 2026
- Dosing dial ring: the bottle levels now grow from the sides of the ring (3 and 9 o'clock) – the top bars upwards, the bottom bars downwards – instead of rising from the bottom.

## Pro 1.0.17 — 11 Nov 2026
- Dosing dial: the ring now shows what's left in each bottle out of its full size, filling from the bottom up like a bottle: Part 1 top left, Part 2 top right, Part 3 bottom left, Part 4 bottom right (was four static coloured quarters). Bottle sizes are set per head in the Dosing card on the settings page, defaulting to the Red Sea 4-part Large kit (2000 / 2000 / 1000 / 1000 ml; Part 2 comes as two 2 L bottles). Levels are read from the ReefDose every 10 minutes. Included in backups.

## Pro 1.0.16 — 11 Nov 2026
- ReefMat dial: the ring now shows the roll left as a share of a new roll (was days of fleece, full at 60 days). New setting **ReefMat new roll length (m)** on the settings page, 35 by default (ReefMat 1200); set it for smaller ReefMats. Included in backups.

## Pro 1.0.15 — 11 Nov 2026
- ATO dial: the ring now shows the water left as a share of the reservoir size set on the settings page (full when just refilled, shrinking as it empties). Days left and the other lines are unchanged; without a reservoir size the ring keeps the 30-day scale.

## Pro 1.0.14 — 11 Nov 2026
- **Backup & restore** on the settings page: download every setting to a dated file (Wi-Fi including passwords, device addresses, alarm ranges, pages, screen, dosing labels, routines; the VPN config only if ticked) and load it back here or onto a replacement or second unit. Not included: the update password and the manual dose amounts.
- **ReefBeat cloud status:** when your Red Sea devices report they can't reach the ReefBeat cloud, the top bar shows **REEFBEAT OFFLINE** and the System dial shows **REEFBEAT CLOUD OFFLINE** in amber, and the event log records when it goes offline and comes back. Reef Watch itself is unaffected – it always talks to your devices directly.

## Pro 1.0.13 — 11 Nov 2026
- ATO dial: new **AVG x.xx L/DAY** line above TODAY (the ATO's own average when it has one, otherwise Reef Watch's record).
- ATO days estimate: with only today recorded so far, today's top-up is used as it stands (60 L ÷ 3.55 L = 17 days) instead of being scaled up to a full day.
- Firmware update screen: "do not unplug / back in about a minute" on two lines (was clipped by the round panel).

## Pro 1.0.12 — 11 Nov 2026
- **Fix: Pro dropping off Wi-Fi.** Since 1.0.7 each new feature used a little more of the chip's fast internal memory, which Wi-Fi needs to receive. By 1.0.10 about 1 KB was left: the Pro stayed "connected" but could not receive anything once traffic picked up (opening its web page knocked it off within seconds). Everything that does not need fast memory now lives in the large PSRAM (device state snapshots, the control button list, text, web pages, device replies, log entries, image buffers, 24 h averages), and the screen draws through one buffer instead of two. Fast memory free went from ~1 KB to over 200 KB.
- **Memory watch:** the System dial shows the fast memory free (MEM ...K, amber below 40 KB) and a warning goes in the event log if it ever runs low. Every release is now checked on the real units (memory, a web page stress test, all devices online) before it is published.
- **Self-heal:** if the Pro looks connected but no device has answered for 2 minutes it rejoins Wi-Fi, and restarts if that doesn't help.
- **ATO days left estimate** now comes from the Pro's own record: its daily top-up totals (up to 14 days), else the ATO's last known daily average (saved by the Pro, so a reservoir reset doesn't lose it), else today's top-up so far scaled to a day. Only if none is known yet does the dial show litres left.
- **Reservoir refilled** is now a 2-second hold (was 5).

## Pro 1.0.11 — 11 Nov 2026
- **Fix: control buttons that did nothing.** The Pro only kept track of 16 control buttons; after visiting a few control pages, later buttons (e.g. **Reservoir refilled**) were not recognised and the screen wrongly said "Could not send - check Wi-Fi". Every button now works whichever pages were opened first.
- When a command is refused the screen now says why ("Another command is still being sent", "No Wi-Fi connection right now", ...) and it is written to the event log.
- **Manual dosing, Keep in ratio:** set the amount on Part 1 and hold its **Dose**; the other parts are queued automatically in the ratio of their daily doses (each 10 min apart and clear of the schedule). Parts 2–4 show their amount and "follows Part 1"; while dosing, Part 1 shows "Sent", the next part when it is due, the rest "Queued", and the ratio row has **Cancel**. Untick Keep in ratio to dose each part on its own or use Dose all.
- A part the ReefDose has already dosed or queued manually itself is skipped, never doubled. If the ReefDose's schedule cannot be read, the Pro waits and tries again instead of assuming the slot is free.
- **ATO days left estimate:** right after a reservoir reset the ReefATO+ has no days-left figure (it restarts its averages). The ATO dial now shows "estimated days" from Reef Watch's own record of daily top-ups until the ATO's figure returns.
- Wi-Fi: if the Pro has had no Wi-Fi for 10 minutes it restarts itself (as a power cycle would); reconnects are retried every 30 s; with a weak signal it moves to a much stronger access point of the same network. The settings page shows which network and access point it is connected to.

## Pro 1.0.10 — 11 Nov 2026
- **VPN (WireGuard)** for using the Pro away from home: paste the home router's WireGuard client config into the new VPN section of the settings page (pre-shared key supported, router port editable). Only used when not on the home Wi-Fi; status on the settings page and the System dial (VPN HOME); connections in the event log.
- **Second Wi-Fi network** (e.g. work): the unit joins whichever of the two is in range; the first is home.

## Pro 1.0.9 — 11 Nov 2026
- **Graphs.** Temperature, pH, salinity, ORP and power: press **Graph** on those dials for 24 h / 7 days / 30 days with min, average and max. The ATO and Dosing dials show top-up and dosing per day (14 days). The settings page has a Graphs page with every reading plus 30 days of daily top-up and dosing. History is one fixed ~30 KB file (5-minute points for 7 days, hourly for 30 days, daily totals for 30 days), saved every 30 minutes.

## Pro 1.0.8 — 11 Nov 2026
- Manual doses carry on after a restart: the queue is saved to flash before anything is sent and after every part, so a power cut or firmware update neither loses the parts still to go nor sends a part twice. The 10 min gap after the last manual dose also holds across a restart.
- The dose queue checks the ReefDose is running (on, auto, no routine) right before each part, whether or not the Dosing dial is open.
- Event log: entries made just after a restart, before the clock is set, now get their real time instead of "--".

## Pro 1.0.7 — 11 Nov 2026
- **Event log.** Every device switched on/off or changing mode, offline/online, pumps paused, sockets switched, probes disabled/enabled, alerts starting and clearing, plus every command the Pro sends, routine steps and manual doses. Changes the Pro did not make are marked *(not from Reef Watch)*. View it on the System dial (**Event log** button) or on the settings page (**Open event log**: last 30 days, filters, CSV download). Capped at 256 KB of flash; repeats within 10 min are counted, not logged again.

## Pro 1.0.6 — 11 Nov 2026
- Dosing dial: manual doses. Each part has − / + for its amount and a Dose button (hold 2 s); never more than the part's daily dose. With a Red Sea 4-part program a **Keep in ratio** tick box (on by default) keeps the parts in the ratio of their daily doses and doses them with **Dose all**; it is hidden for other programs.
- Manual doses never disturb the ReefDose's schedule: each one waits for a gap at least 10 min from any scheduled dose (read from the ReefDose) and from the previous manual dose. The rows show when each part is due; Cancel stops the rest.

## Pro 1.0.5 — 11 Nov 2026
- ATO dial: **Reservoir refilled** (5-second hold) resets the ReefATO+ volume left to your reservoir size. Shows the litres left now and what it resets to; greyed out until a size is set.
- Settings page: ATO reservoir size is now entered in litres (was ml).

## Pro 1.0.4 — 10 Nov 2026
- ReefMat dial: **Resume ReefMat** (lights up when the mat reports a jam or a finished roll), **Advance fleece** (one step, to check it feeds) and **New roll fitted** (5-second hold; resets the roll counter to the roll type the mat already reports). The ReefMat row now says *Stopped* when the mat has stopped. Resume and Advance are still to be confirmed on a real jam / roll change.

## Pro 1.0.3 — 10 Nov 2026
- A named Power socket set to off (e.g. UV) shows *SWITCHED OFF* on the Power dial, with the socket named in amber at the bottom (*UV OFF*). Spare sockets still called "Socket N" are ignored.
- A disabled probe's dial reads *no reading · PROBE DISABLED* (it used to point you to the ReefBeat app).
- Every device is read every 30 s, and again 5 s after any button or routine step, so the result shows almost straight away.

## Pro 1.0.2 — 10 Nov 2026
- ReefDose read every 30 s (was 2 min) and ReefMat every minute (was 5), so a device switched on or off elsewhere shows within seconds rather than minutes.

## Pro 1.0.1 — 10 Nov 2026
- A device that is switched off now says so on its own dial (amber title, e.g. *REEFDOSE SWITCHED OFF*): ReefDose, ATO, ReefMat, each ReefLED and ReefWave, and a paused return pump or skimmer. This also shows while a routine has them off.

## Pro 1.0.0 — 10 Nov 2026 — first release
- First full release of Reef Watch Pro, with its user manual (`docs/pro/`).
- Everything from the 0.x versions below, tested on a real tank: dashboard of Lite dials, on/off control of every device, socket and probe, routines (Emergency, Coral feeding, Water change, Sump maintenance, ReefWave and Skimmer maintenance) with the return-pump-first rule, routine editor, automatic roll-back after a failed update.

## Pro 0.4.1 — 10 Nov 2026 (in development)
- Power dial: sockets that may power several devices (anything other than fans, chiller, UV and ozone – e.g. "Main Kit") need a 5-second hold, like the heater.
- Emergency (new installs): only switches heater, fan, chiller, UV and ozone sockets; sockets that power other ReefBeat devices stay on and those devices are switched off themselves, so everything comes back in the right order.

## Pro 0.4.0 — 10 Nov 2026 (in development)
- New routines under the System dial (up to 6 now):
  **Sump maintenance** – return pump, heater, skimmer, UV, ozone, ATO, ReefDose and ReefMat off until Finished; the return pump comes back first, the heater with it, the rest 15 min later.
  **Emergency** (red button, top of the list) – everything off until Finished: every socket, both pumps, ATO, ReefDose, ReefMat, lights and wave pumps; comes back in the same safe order (lights, fans and other sockets with the return pump, wave pumps +5 min, sump items +15 min).
- **Return pump off** on the Pumps dial now runs Sump maintenance, so the rest of the sump kit goes off with it; *Turn on* brings everything back in the safe order.
- **Probe dials** (temperature, pH, salinity, ORP): *Disable* / *Enable* the probe on the ReefControl. The temperature dial offers both temperature probes.
- While a routine runs, the System view shows only that routine and its progress.

## Pro 0.3.5 — 10 Nov 2026 (in development)
- New routine **Skimmer maintenance** (System dial): turns off the skimmer until you press **Resume**.
- Progress lines say "off until Resume" for routines without the return pump.
- ReefWave maintenance tested on the tank: both ReefWaves off, then back to auto on Resume.

## Pro 0.3.4 — 10 Nov 2026 (in development)
- New routine **ReefWave maintenance** (System dial): turns off all ReefWaves until you press **Resume**. Routines without the return pump now show *Resume* instead of *Finished*.

## Pro 0.3.3 — 10 Nov 2026 (in development)
- Before an update the screen shows a 20-second countdown ("screen goes dark in … s, do not unplug") before it blanks.
- The "Update failed" message after a roll-back stays on screen for 20 seconds.

## Pro 0.3.2 — 10 Nov 2026 (in development)
- *(The 10-second update countdown and roll-back message listed here were left out of the 0.3.2 build by mistake; they are in 0.3.3, at 20 seconds.)*
- Automatic roll-back tested on both devices with a deliberately crashing firmware: each went back to the good version within about 20 seconds.

## Pro 0.3.1 — 10 Nov 2026 (in development)
- **Automatic roll-back after a bad update:** a new firmware must stay up for 90 seconds to be trusted. If it fails to on three starts in a row, the board goes back to the previous firmware by itself (no USB needed). `/api/state` shows which firmware slot is running and whether it is confirmed. Also in the next Lite release.

## Pro 0.3.0 — 10 Nov 2026 (in development)
- **Editable routines** on the settings site (`/routines`, or *Edit routines* on the main page): up to 5, shown as buttons under the System dial.
  Each item is off for a number of minutes or until **Finished**, and comes back its own number of minutes after the return pump is confirmed running (0 = with it). The return pump always comes back first.
- Starts with **Coral feeding** (as before) and **Water change**: return pump, heater (back with the return pump), both ReefWaves (+5 min), skimmer, UV, ozone, ATO and ReefDose (+15 min), all off until Finished. The ReefDose makes up its missed doses itself afterwards (its own 10-minute gap between heads).
- Items that are already off when a routine starts are left alone. A running routine locks its items' on/off buttons and hides the alerts it causes on purpose.
- Fixed: the first 0.3.0 build restarted in a loop (routines read the tank data before it was ready).

## Pro 0.2.0 — 10 Nov 2026 (in development)
- **Coral feeding** (System dial): return pump off 30 min; skimmer, UV and ozone off 45 min. The return pump always comes back first and the sump items only once it has been confirmed running for 15 minutes (5 min in a test run). The plan is saved and carried on after a restart; *End feeding now* keeps the same order. Tested on the tank.
- **On/off controls** in each dial's full-size view, all local (work when ReefBeat or the internet is down), hold to confirm:
  Power: every socket by its label (heater: 5 s hold) · Pumps: return pump, skimmer, Resume skimmer · ATO: on/off and Resume after a stop ·
  Dosing, ReefMat, each ReefLED and ReefWave: on/off.
- Turning something back on restores what it was before (e.g. ozone back to ORP control). Skimmer, UV and ozone can't be turned on while the return pump is off. Coral feeding locks the items it controls.
- Anything switched off from the Pro says so on its button and in the top banner until it's turned back on.

## Pro 0.1.0 — 10 Nov 2026 (in development)
- Runs on the Waveshare ESP32-S3-Touch-LCD-7: 800×480 screen, touch, Wi-Fi updates (the screen goes dark while an update installs).
- Dials are the Lite's own pages; 3×2 per screen, two screens, swipe or auto-rotate every 20 s; the banner points to problems on the other screen.
- Tap a dial for its full-size page. Pumps page: **Resume skimmer** (hold 2 s to confirm; only active while the skimmer is stopped, e.g. cup full).

# Reef Watch Lite (1.28" round display)

## 2.0.56 — 30 Dec 2026
- **ReefMat and ReefATO+ dials always show their name,** with the status on its own line below it: *REEFMAT* – *NEARLY FINISHED*, *ROLL JAMMED*, *ROLL FINISHED*, *SWITCHED OFF*; *REEFATO+* – *LEVEL · DESIRED*, *3 DAYS LEFT*, *PUMP BLOCKED*. An alert used to take the name's place.
- **ReefMat dial:** shows the average fleece used per day as well as today's, and today's figure stays when the roll counter is at 0. The counter's message is on two lines (*COUNTER AT 0*, *0.3 M PAST*), clear of the ring.
- **Clearer ReefMat alarms:** in red, the status says what is wrong and the bottom line what to do: *ROLL FINISHED* – *FIT A NEW ROLL*; *ROLL JAMMED* – *ROLL MAY BE OUT* near the end of a roll, or *CHECK THE FLEECE* part-way through one.
- **Fix: a ReefMat jam with the roll counter at 0 raised no alarm.** The amber *Fleece nearly finished* warning hid it. A jam now always raises the red alarm.
- **Bigger water-level icon on the ReefATO+ dial,** beside the days left. It uses the ATO's own three levels, with the target marked on both sides of the tank: *BELOW* (amber), *DESIRED* (green) and *ABOVE* (amber; it wasn't recognised before). When the reservoir is empty the tank is empty too, and red.
- **ReefDose dials:** each head's ml dosed today is beside its name, in the head's colour, over a longer bar with the days left at its end. The bottom figure used to run into the ring once that head had finished its day's dosing.
- **Autofeeder:** it is now counted in the devices online on the System page, and the event log records it going offline and coming back. The manual's note on a feeder that keeps going offline has been rewritten with the cause and what cures it.
- **Manual:** new pictures of the dials, and why a ReefMat can jam at the end of a roll before it reports the roll finished.

## 2.0.52 — 23 Dec 2026
- **Gentler on the autofeeder:** Reef Watch keeps one connection to the feeder open and reads it over that, as the EHEIM web page does, instead of opening a new one for every read. The manual has a new note on what to try if the feeder keeps going offline.

## 2.0.49 — 18 Dec 2026
- **Tidier settings page:** a menu down the side (Setup, Screen, Alerts, System, Tools; a row of tabs on a phone) shows one section at a time instead of one long page, and the separate *Save settings* buttons are replaced by one Save bar at the bottom that appears when something has changed (*2 unsaved changes · Pages, Wi-Fi*), with **Undo**. Changed boxes and sections are marked in amber, and the page warns before you leave with unsaved changes. Only what you changed is sent, so saving one setting can no longer switch pages or other settings back as a side effect.
- **Feeder alarm shows the Feeder page:** a *Feeder empty* alarm (or a feeder warning) stops the rotation on the Feeder page instead of the System page.
- **Fix: Dosing 2 and Feeder pages unticked after a restart.** On units first set up with version 1.9, an old page setting was read again on every start, switching the Dosing 2 and Feeder pages off after each update or power cut. If they are off after this update, tick them once more and they stay ticked.

## 2.0.45 — 15 Dec 2026
- **Clearer ReefDose dials:** each head's name is centred with a longer bar under it for today's dosing (ml today on the left, days left on the right). The pages are titled by size – *REEFDOSE 4*, *REEFDOSE 2* – and a 2-head ReefDose gets its own page layout, with room for longer names and half the ring per head (head 1 the left half, head 2 the right, filling up from the bottom).
- **Switched-off heads:** a ReefDose head switched off in ReefBeat (its schedule off) shows *off* in amber where its days left would be, and never counts as empty – before, it raised a false *empty* alarm.
- **New devices show up by themselves:** entering a device's address on the settings page for the first time turns its page on (a second ReefDose used to need *Dosing 2* ticked as well). The Pages ticks are only for hiding a page you don't want.
- **Gentler on the autofeeder:** the feeder is read every 5 minutes instead of every 30 seconds (every minute while it isn't answering), and each connection is closed properly so the feeder frees it at once.

## 2.0.38 — 14 Dec 2026
- **Feeder page:** the food level now sits in the title above the next feed (*FEEDER · 100%*, *FEEDER · LOW · 18%*), so the bottom line no longer runs off the edge.

## 2.0.37 — 14 Dec 2026
- **A stalled update gives up:** if a download from GitHub makes no progress for 90 seconds, Reef Watch shows *Update stalled* and restarts on the version it had.
- **What's new is never blank:** if the notes don't yet include the version on offer (GitHub can be a few minutes behind), they are fetched again 10 minutes later.

## 2.0.36 — 14 Dec 2026
- **EHEIM autofeeder+ page (optional):** enter the feeder's IP on the settings page and a Feeder page joins the rotation: food level ring, next feed and turns, last feed today, feed times and days. View only. Untick *Feeder* under the pages to leave it out; with no feeder IP nothing changes. Amber *Feeder food low* / *Autofeeder offline* warnings and a red *Feeder empty* alarm.

## 2.0.35 — 14 Dec 2026
- **Update screen stays put:** while an update downloaded from GitHub, a once-a-second Wi-Fi check took the *Updating firmware* screen away after a second. It now stays, with the progress, until Reef Watch restarts.

## 2.0.34 — 14 Dec 2026
- **Less memory for update checks:** the once-a-day check with GitHub used about 90 KB of the fast memory Wi-Fi relies on, taking the Lite down to about 56 KB free for a moment. That memory now comes from the large PSRAM instead, so a check uses about 18 KB, and the web page stays responsive while an update downloads.

## 2.0.33 — 14 Dec 2026
- **Sunrise and sunset ring:** during a staggered sunrise the ring on the lights page now fills from empty to full over the sunrise (twice the stagger set in ReefBeat – 30 minutes with 15), and during a staggered sunset it empties from full to nothing, so it shows how far through it is. Change the stagger in ReefBeat and the ring follows. The rest of the day the ring shows brightness as before.

## 2.0.32 — 13 Dec 2026
- **Sun and clouds on the lights page:** an icon now sits at the top of the page by day, where the moon sits at night – a sun, or the light, moderate or heavy cloud icon only while the program's clouds are actually running (title *LIGHTS · CLOUDS*). The bottom line gives today's cloud times from the lights' own schedule (*CLOUDS 14:30–17:30*, then *CLOUDS UNTIL 17:30*), or *NO CLOUDS*. The page keeps the same layout day and night, so the program name line is gone by day.
- **Staggered sunrise and sunset:** with ReefBeat's staggered sunrise on, the page reads *Sunrise* (amber, rising-sun icon) from the first light coming on for twice the stagger, and *Sunset* (orange) for twice the stagger up to the last light going off, with *STAGGERED · 15 MIN* below. A light still waiting shows *on at 10:15*; one already out shows *off*.

## 2.0.31 — 13 Dec 2026
- **Firmware updates:** once a day Reef Watch checks GitHub for a newer version. When there is one, the System page shows it in green under the title (*V2.0.31 · UPDATE 2.0.32*), and the settings page shows what's new – every version since yours – with an Install button (update password) and Check now. Nothing installs by itself; the daily check can be turned off on the settings page.

## 2.0.30 — 13 Dec 2026
- **Every ATO stop is an alarm:** the ReefATO+ reports *pump_timeout* when its pump runs longer than its limit, and this wasn't recognised, so a stopped ATO gave no alert. Any ATO stop now raises a red alarm that stops the rotation – *ATO reservoir empty*, *ATO leak*, *ATO pump timeout*, *ATO pump blocked*, *ATO pump missing*, or *ATO fault* with the reason – and the ATO dial's title shows it in red. A state not seen before gives an amber warning that names it.

## 2.0.29 — 2 Dec 2026
- **Heating and cooling on the temperature dial:** a flame and *HEATING* while the heater is on, a snowflake and *COOLING* while the cooling fans (or a chiller) are on – taken from the ReefControl Power sockets named heater / cooling, fan or chiller.

## 2.0.28 — 21 Nov 2026
- **ReefMat jam at the end of the roll:** a jam once 90 % or more of the expected roll has been used now reads *ReefMat jammed – the roll may have run out* (dial: *ROLL MAY BE OUT*), since the ReefMat sometimes jams at the end of a roll instead of reporting it.
- **Roll length recorded at the roll change:** when a roll stops at its end (end of roll, or a jam near the end) and a new roll is then fitted, the old roll's real length is recorded for future estimates. A jam earlier on, or a roll swapped while still feeding, records nothing. Kept across restarts.

## 2.0.27 — 21 Nov 2026
- **ReefMat roll end:** the ReefMat's roll counter is only an estimate (rolls vary, and some is used when fitting), so the counter reaching 0 is now an amber *Fleece nearly finished* warning that doesn't stop the page rotation; the dial shows *COUNTER AT 0* and how far past it the roll has gone. The red *Fleece roll finished* alarm now comes only from the ReefMat itself reporting the roll has run out.
- **Learns your roll length:** when the ReefMat reports a roll has run out, Reef Watch records how much that roll really gave (event log and settings page) and uses it for the days and metres left, and the ring, on the next roll.

## 2.0.26 — 19 Nov 2026
- **Lights at night:** the night look now stays on from the lights' sunset until their sunrise, following the lights' own schedule. When the moonlight is on it shows *Moonlight* as before; after the moonlight hours it shows *Night* with tonight's moon phase, and at new moon (moonlight 0%) *New moon*. Lights switched off or set to manual keep the day look with *SWITCHED OFF*, so they're never taken for night.

## 2.0.25 — 18 Nov 2026
- Build only: the firmware no longer contains the build computer's folder names (which included the user name). No change in use.

## 2.0.24 — 18 Nov 2026
- **Ready for other people's tanks:** no device addresses are built in any more – a new unit finds your devices with *Scan network for devices*. (Units already set up keep their addresses.)
- **Passwords card:** the settings page warns while the update password is still the default (`reefota`), and you can now set an optional **settings page password** (user name *reefwatch*). *Reset password* on the System page removes it.
- **About card:** licence (GPL-3.0, free and open source), credits for the libraries and fonts used, and links to the project and to GitHub Sponsors. Reef Watch is not affiliated with Red Sea.
- The settings page's raw device data no longer shows a device's ReefBeat cloud key.
- Fix: screenshots from `/api/screenshot` were cut short.

## 2.0.23 — 17 Nov 2026
- **ReefBeat status per device:** Reef Watch now asks each Red Sea device whether it is connected to the ReefBeat cloud (all of them every couple of minutes). Before, it relied on the devices' "internet connected" flag, which stays on during a ReefBeat outage or maintenance, so the warning never showed. When some devices are off the cloud the System page shows the count, e.g. *REEFBEAT: 4 OFFLINE* (or the name, if it fits); when all are off, *REEFBEAT CLOUD OFFLINE* as before. The event log names the devices that dropped off and came back. A device counts as off after two readings in a row.
- **Alarm ranges on the settings page:** a tick box for *Use the ranges set in the ReefBeat app*; when ticked, the page shows the normal / warning / critical bands it reads from the ReefControl. Your own ranges now have the same four numbers per probe (critical below, normal from, normal to, critical above) instead of min/max with a 10 % warning band; existing settings carry over unchanged. Salinity unit is a drop-down. ATO, dosing, fleece and calibration settings moved to their own *Warnings & maintenance* card.

## 2.0.22 — 14 Nov 2026
- System page tidied: the firmware version is now directly under SYSTEM, and the line with the IP address is followed by **MEM** on its own line and then **UPTIME** (in days and hours after the first day).

## 2.0.21 — 13 Nov 2026
- **Dim from sunset to sunrise:** night dimming can follow the time of year instead of fixed hours, with an optional offset in minutes. Enter your latitude and longitude on the settings page (no built-in location); it shows today's times.
- **Screen off at night:** set *Screen off at* / *Screen on at*. In between the screen is off; a touch turns it on for 15 minutes (that touch presses nothing). A problem that stops the page rotation turns it on and keeps it on until cleared.

## 2.0.20 — 11 Nov 2026
- Dosing page ring: the bottle levels now grow from the sides of the ring (3 and 9 o'clock) – the top bars upwards, the bottom bars downwards – instead of rising from the bottom.

## 2.0.19 — 11 Nov 2026
- Dosing page: the ring now shows what's left in each bottle out of its full size, filling from the bottom up like a bottle: Part 1 top left, Part 2 top right, Part 3 bottom left, Part 4 bottom right (was four static coloured quarters). Bottle sizes are set per head in the Dosing card on the settings page, defaulting to the Red Sea 4-part Large kit (2000 / 2000 / 1000 / 1000 ml; Part 2 comes as two 2 L bottles). Levels are read from the ReefDose every 10 minutes. Included in backups.

## 2.0.18 — 11 Nov 2026
- ReefMat page: the ring now shows the roll left as a share of a new roll (was days of fleece, full at 60 days). New setting **ReefMat new roll length (m)** on the settings page, 35 by default (ReefMat 1200); set it for smaller ReefMats. Included in backups.

## 2.0.17 — 11 Nov 2026
- ATO page: the ring now shows the water left as a share of the reservoir size set on the settings page (full when just refilled, shrinking as it empties). Days left and the other lines are unchanged; without a reservoir size the ring keeps the 30-day scale.

## 2.0.16 — 11 Nov 2026
- **Backup & restore** on the settings page: download every setting to a dated file (Wi-Fi including passwords, device addresses, alarm ranges, pages, screen, dosing labels; the VPN config only if ticked) and load it back here or onto a replacement or second unit. Not included: the update password.
- **ReefBeat cloud status:** when your Red Sea devices report they can't reach the ReefBeat cloud, the System page shows **REEFBEAT CLOUD OFFLINE** in amber, and the event log records when it goes offline and comes back. Reef Watch itself is unaffected – it always talks to your devices directly.

## 2.0.15 — 11 Nov 2026
- ATO page: new **AVG x.xx L/DAY** line above TODAY (the ATO's own average when it has one, otherwise Reef Watch's record).
- ATO days estimate: with only today recorded so far, today's top-up is used as it stands instead of being scaled up to a full day.

## 2.0.14 — 11 Nov 2026
- **ATO days left estimate** now comes from the Lite's own record: its daily top-up totals (up to 14 days), else the ATO's last known daily average (saved by the Lite, so a reservoir reset doesn't lose it), else today's top-up so far scaled to a day. Only if none is known yet does the page show litres left.
- System page shows the fast memory free (MEM ...K, amber below 40 KB); a warning goes in the event log if it runs low. Large data moved out of fast memory as on the Pro.

## 2.0.13 — 11 Nov 2026
- **ATO days left estimate:** right after a reservoir reset the ReefATO+ has no days-left figure (it restarts its averages). The ATO page now shows "estimated days" from Reef Watch's own record of daily top-ups until the ATO's figure returns.
- Wi-Fi: restarts itself after 10 minutes without Wi-Fi; reconnects retried every 30 s; moves to a much stronger access point of the same network when the signal is weak.

## 2.0.12 — 11 Nov 2026
- **VPN (WireGuard)** for using the Lite away from home, e.g. at work: paste the home router's WireGuard client config into the new VPN section of the settings page (pre-shared key supported, router port editable). Only used when not on the home Wi-Fi; status on the settings page and the System page (VPN HOME); connections in the event log.
- **Second Wi-Fi network** (e.g. work): the Lite joins whichever of the two is in range; the first is home.

## 2.0.11 — 11 Nov 2026
- **Graphs.** Tap the Temperature, pH, Salinity, ORP or Power page for the last 24 hours (tap again for 7 days, again to close). The settings page has a Graphs page with 24 h / 7 days / 30 days for every reading plus daily top-up and dosing. History is one fixed ~30 KB file, saved every 30 minutes.

## 2.0.10 — 11 Nov 2026
- Event log: entries made just after a restart, before the clock is set, now get their real time instead of "--".

## 2.0.9 — 11 Nov 2026
- **Event log.** Devices switched on/off or changing mode, offline/online, pumps paused, sockets switched, probes disabled/enabled, alerts starting and clearing. Tap the System page to see the latest entries; the settings page has the last 30 days with filters and a CSV download. Capped at 256 KB of flash.
- Settings page: ATO reservoir size is entered in litres (used by Reef Watch Pro).

## 2.0.8 — 10 Nov 2026
- A named ReefControl Power socket set to off (e.g. UV) now shows *SWITCHED OFF* on the Power page, with the socket named in amber at the bottom (*UV OFF*). Spare sockets still called "Socket N" are ignored.
- A disabled probe's page reads *no reading · PROBE DISABLED* (disabled in the ReefBeat app or from a Reef Watch Pro).
- Every device is read every 30 s.

## 2.0.7 — 10 Nov 2026
- A device that is switched off now says so on its page: the title reads **SWITCHED OFF** in amber (ReefDose, ATO, ReefMat, each ReefLED and ReefWave, a paused return pump or skimmer). Ordinary warning: the rotation carries on.
- ReefDose read every 30 s (was 2 min) and ReefMat every minute (was 5), so changes show quickly.

## 2.0.6 — 10 Nov 2026
- The "Update failed" message after a roll-back stays on screen for 20 seconds.

## 2.0.5 — 10 Nov 2026
- *(A 10-second "Update failed" message was meant for this release but was left out of the build by mistake – it is in 2.0.6, at 20 seconds.)*
- Roll-back tested with a deliberately crashing firmware: back on the good version within about 20 seconds.

## 2.0.4 — 10 Nov 2026
- **Automatic roll-back after a bad update:** a new firmware must stay up for 90 seconds to be trusted; if it fails to on three starts in a row, Reef Watch goes back to the previous firmware by itself (no USB needed).
- No change to the screens.

## 2.0.3 — 9 Nov 2026
- Temperature page title while a backup source is in use shortened to "BACKUP SENSOR" so it fits.

## 2.0.2 — 9 Nov 2026
- Temperature source order with automatic fallback: pH/Temp probe, then Salinity/Temp probe, then the ReefATO+ sensor,
  then a probe on the ReefControl Power. A source is skipped if it isn't fitted, is switched off, reports an error or
  gives an implausible reading. The order can be changed on the settings page ("Temperature source").
- While a backup source is in use the Temperature page shows "BACKUP SENSOR" and which source, and the Home
  page label reads "BACKUP TEMP" (amber warning, doesn't stop the rotation).

## 2.0.1 — 9 Nov 2026
- Probes switched off in the ReefBeat app are detected: the page shows "probe switched off", no alarm, the page is skipped
  in the rotation, the calibration reminder is hidden and its 24-hour average restarts when it comes back.
- A probe reporting a sensor error shows "probe error" with an amber warning (doesn't stop the rotation).
- Previously a switched-off salinity probe read as 0.0000 SG and raised an alarm.

## 2.0.0 — 9 Nov 2026
- The round display is now **Reef Watch Lite**; groundwork for **Reef Watch Pro** (7" touch display with device control).
- Code split into a shared core (`src/core`) and per-edition screen layers (`src/lite`, later `src/pro`); build with `pio run -e lite`.
- No change to how the Lite works; only its name on the settings page and setup screen.

## 1.9.8 — 9 Nov 2026
- Added the "…" character to the small font so shortened names display correctly.

## 1.9.7 — 9 Nov 2026
- Dosing: choice of Red Sea bottle colours (default) or your own colour per head, set on the settings page.
- Dosing: optional short label per head; long supplement names are shortened automatically to fit.
- Optional second ReefDose with its own "REEFDOSE 2" page (address and page tick box on the settings page; off by default).
- System page: one ring segment per configured device, so a second ReefDose counts towards "devices online".

## 1.9.6 — 9 Nov 2026
- Reset menu: hold the System page for 10 s for **Reset password** (back to `reefota`, 3 s hold to confirm) or **Factory reset** (erases everything and restarts in setup mode, 5 s hold).

## 1.9.5 — 9 Nov 2026
- Renamed to **Reef Watch**: setup Wi-Fi `ReefWatch-Setup`, settings at `http://reefwatch.local`.
- Update password can be changed on the settings page (default `reefota`; current password required).
- Pages: tick boxes to hide pages you don't need; hidden pages are skipped when swiping and rotating, and the page dots close up.

## 1.9.1 – 1.9.4 — 7 Nov 2026
- Flow page: ring now shows the current program's forward (green, clockwise) and reverse (red, anticlockwise) run times, with direction arrows; read live from the ReefWave schedule.
- 1.9.2–1.9.4: positioned the direction arrows on the ring.

## 1.9.0 — 7 Nov 2026
- Lights: colour-temperature scale extended to 23,000 K (ring keeps following the live reading up to the new peak).

## 1.8.9 — 6 Nov 2026
- Moonlight arc scaled so 10 % (the ReefLED maximum) fills the ring.
- Moonlight read with decimals so the start of the ramp is detected.

## 1.8.8 — 6 Nov 2026
- Removed calibration reminders from the Temperature and ORP pages (only pH and salinity need calibrating).

## 1.8.6 – 1.8.7 — 6 Nov 2026
- Salinity shown as SG to 4 decimal places, truncated rather than rounded (1.8.6 used 3 decimals).

## 1.8.5 — 6 Nov 2026
- Moon drawn to the lights' actual phase with a curved shadow edge.

## 1.8.4 — 6 Nov 2026
- Lights ring and title tinted to LED 1's live colour temperature; purple moonlight accents.
- Cloud-level icon (none / light / medium / heavy) in the daytime Lights view.

## 1.8.3 — 6 Nov 2026
- Moonlight view only once every light has finished its (staggered) sunset; day view returns at the first sunrise.

## 1.8.1 – 1.8.2 — 6 Nov 2026
- Lights page moonlight view (night background, stars, moon phase); moon text removed from the day view.
- 1.8.2: moonlight title no longer scrolls.

## Before 1.8.1 — 5–6 Nov 2026
Detailed per-version notes weren't kept before 1.8.1. The main milestones, in order:
- First firmware for the Waveshare ESP32-S3-Touch-LCD-1.28: reads ReefControl, ReefATO+, ReefDose and ReefMat over the local network; settings website; Wi-Fi setup hotspot.
- Added ReefRun pumps, ReefLED, ReefControl Power sockets and ReefWave pages.
- LED colour temperature, 24-hour average power, skimmer overskim status.
- Auto-rotate (10 s per page) with attention mode that stops only for problems needing intervention.
- Salinity as SG; ml dosed vs daily target; probe calibration reminders (30 days, tracked on the board, auto-detected).
- ReefMat and ReefDose only pause the rotation when finished/empty or jammed.
- Alarm ranges read from the ReefBeat app.
- 24-hour averages for temperature, pH, salinity and ORP; all averages saved to flash every minute.
- Over-the-air updates.
- 3D-printed case for the Bambu P1S.
- "Reef Watch" visual redesign: per-subject colours, Red Sea Part 1–4 dosing colours, text kept clear of the rings, ATO water-level icon.
