#include <esp_heap_caps.h>
#include "psram.h"
#include "suntimes.h"
#include "esp_heap_caps.h"
// ---------------------------------------------------------------------------
// On-board settings page + JSON API, served by the ESP32 itself.
//   http://reefwatch.local/             settings (Wi-Fi, device IPs, alarm ranges)
//   /api/state                         current readings + alerts (JSON)
//   /api/raw?dev=ato&path=/dashboard   raw JSON from a device (for checking fields)
//   /api/scan                          LAN discovery of Red Sea devices
// ---------------------------------------------------------------------------
#include <ArduinoOTA.h>
#include "web.h"
#include "eventlog.h"
#ifdef REEF_PRO
#include "maint.h"
#endif
#include "history.h"
#include "vpn.h"
#include "settings.h"
#include "reef_client.h"
#include "reef_data.h"
#include "avg24.h"
#include "config.h"
#include "ui.h"
#include "display.h"
#ifdef REEF_PRO
String proUiCommand(const String& cmd, int arg);   // src/pro/pro_shell.cpp
#endif
#include "safeboot.h"
#include <WebServer.h>
#include <Update.h>
#include <lvgl.h>
#include "ui.h"
#include "avg24.h"
#include <time.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include "fw_update.h"
#ifdef REEF_PRO
#include "../pro/routines.h"     // Pro only: routines
#include "../pro/routines_web.h"
#endif

static WebServer server(80);

#ifdef REEF_PRO
  #define DIM_FIELDS "<div style=\"grid-column:1/-1\"><label>Night shade (%, 0 = off) <small>(the screen can't dim its backlight, so at night a dark layer is laid over the picture)</small></label><input name=\"nightShade\" type=\"number\" min=\"0\" max=\"90\"></div>\n<div><label>Night starts (hour, -1 = off)</label><input name=\"nightStart\" type=\"number\" min=\"-1\" max=\"23\"></div>\n<div><label>Night ends (hour)</label><input name=\"nightEnd\" type=\"number\" min=\"0\" max=\"23\"></div>\n<div><label>Dim from sunset to sunrise (1 = yes, 0 = use the hours above)</label><input name=\"nightSun\" type=\"number\" min=\"0\" max=\"1\"></div><div><label>Minutes after sunset / before sunrise</label><input name=\"nightSunOffset\" type=\"number\" min=\"-180\" max=\"180\"></div>\n<div><label>Latitude <small>(for sunset and sunrise)</small></label><input name=\"lat\" type=\"number\" step=\"0.01\" min=\"-90\" max=\"90\"></div><div><label>Longitude <small>(west of Greenwich is negative)</small></label><input name=\"lon\" type=\"number\" step=\"0.01\" min=\"-180\" max=\"180\"></div>\n<small style=\"grid-column:1/-1\">Not sure? Search the web for your town&rsquo;s name followed by &ldquo;latitude longitude&rdquo;. Two decimal places are plenty, and the nearest town is fine.</small>\n<div class=\"mu\" style=\"grid-column:1/-1\">Today: <span id=\"sunToday\">-</span></div>"
#else
  #define DIM_FIELDS "<div><label>Brightness (0-255)</label><input name=\"brightness\" type=\"number\" min=\"5\" max=\"255\"></div>\n<div><label>Night brightness</label><input name=\"nightBrightness\" type=\"number\" min=\"0\" max=\"255\"></div>\n<div><label>Night starts (hour, -1 = off)</label><input name=\"nightStart\" type=\"number\" min=\"-1\" max=\"23\"></div>\n<div><label>Night ends (hour)</label><input name=\"nightEnd\" type=\"number\" min=\"0\" max=\"23\"></div>\n<div><label>Dim from sunset to sunrise (1 = yes, 0 = use the hours above)</label><input name=\"nightSun\" type=\"number\" min=\"0\" max=\"1\"></div><div><label>Minutes after sunset / before sunrise</label><input name=\"nightSunOffset\" type=\"number\" min=\"-180\" max=\"180\"></div>\n<div><label>Latitude <small>(for sunset and sunrise)</small></label><input name=\"lat\" type=\"number\" step=\"0.01\" min=\"-90\" max=\"90\"></div><div><label>Longitude <small>(west of Greenwich is negative)</small></label><input name=\"lon\" type=\"number\" step=\"0.01\" min=\"-180\" max=\"180\"></div>\n<small style=\"grid-column:1/-1\">Not sure? Search the web for your town&rsquo;s name followed by &ldquo;latitude longitude&rdquo;. Two decimal places are plenty, and the nearest town is fine.</small>\n<div class=\"mu\" style=\"grid-column:1/-1\">Today: <span id=\"sunToday\">-</span></div>"
#endif
#ifdef REEF_PRO
  #define BK_ROUTINES " and routines"
#else
  #define BK_ROUTINES ""
#endif
#define VPN_CARD "<div class=\"card\"><h2>VPN (use away from home)</h2><small>To use Reef Watch somewhere else, for example at work: create a WireGuard client on your home router, download its config file and paste the whole file below. The VPN is only used when Reef Watch is <b>not</b> on your home Wi-Fi (the first network above). The config contains a private key: it is kept on this unit and never shown again.</small><input type=\"hidden\" name=\"vpnSet\" value=\"1\"><label class=\"ck\"><input type=\"checkbox\" name=\"vpnOn\" id=\"vpnOn\"> Use the VPN when away from home</label><label>Router port <small>(blank = the port in the config, e.g. 51820)</small></label><input name=\"vpnPort\" type=\"number\" min=\"1\" max=\"65535\"><label>WireGuard config <small>(paste to replace; leave empty to keep the current one)</small></label><textarea name=\"vpnConf\" rows=\"7\" style=\"width:100%;font:12px monospace;background:#061A23;color:#E6F1F5;border:1px solid #1E4252;border-radius:8px;padding:8px\" placeholder=\"[Interface]&#10;PrivateKey = ...&#10;Address = 10.6.0.2/32&#10;&#10;[Peer]&#10;PublicKey = ...&#10;Endpoint = ...:51820\"></textarea><div class=\"mu\">Status: <span id=\"vpnStatus\">-</span> &middot; config: <span id=\"vpnHave\">-</span></div></div>"
#ifdef REEF_PRO
  #define EV_CARD_PRO ", and every command Reef Watch Pro sent"
  #define RESTORE_FIELD "<div style=\"grid-column:1/-1\"><label>Switch devices back on after a network drop (1 = on, 0 = off) <small>(some ReefBeat devices switch themselves off just after the Wi-Fi or ReefBeat cloud drops; within 10 minutes of that, Reef Watch Pro puts them back the way they were, at most twice an hour)</small></label><input name=\"autoRestore\" type=\"number\" min=\"0\" max=\"1\"></div>"
  #define MAINT_CARD "<div class=\"card\"><h2>Maintenance reminders</h2><small>Your own cleaning and replacement jobs. When one is due it shows in yellow (MAINTENANCE DUE) on the screen; press <b>Done</b> here once it's done, or on the screen: SYSTEM, Maintenance, hold the row. Up to 12.</small>\n<textarea name=\"maint\" style=\"display:none\"></textarea>\n<table id=\"mt\" style=\"margin-top:10px\"><tr><th>Name</th><th>Every</th><th>Last done</th><th>Status</th><th></th></tr></table>\n<div style=\"margin-top:10px\"><button type=\"button\" class=\"sec\" onclick=\"mtAdd()\">+ Add reminder</button> <span id=\"mtMsg\" class=\"mu\"></span></div></div>\n"
  #define PRO_CARD "<div class=\"card\"><h2>Routines</h2><small>Coral feeding, Water change and your own routines (buttons in the System view: tap SYSTEM at the top right of the screen).</small><br><a href=\"/routines\"><button type=\"button\">Edit routines</button></a></div>"
  #define ATO_RES_LABEL "ATO reservoir size (litres)"
#else
  #define EV_CARD_PRO ""
  #define PRO_CARD ""
  #define MAINT_CARD ""
  #define RESTORE_FIELD ""
  #define ATO_RES_LABEL "ATO reservoir size (litres)"
#endif
static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>)HTML" PRODUCT_NAME R"HTML(</title><style>
:root{--bg:#04121A;--card:#0B2430;--tx:#E6F1F5;--mu:#7F97A3;--ac:#2EC4B6;--ok:#3DDC97;--wa:#FFB020;--al:#FF4D4F}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--tx);font:15px/1.45 system-ui,sans-serif}
main{max-width:1040px;margin:auto;padding:16px 16px 90px}
.lay{display:flex;gap:18px;align-items:flex-start}#ct{flex:1;min-width:0;max-width:680px}
#nav{width:200px;flex:none;position:sticky;top:10px}#nav .g{color:var(--mu);font-size:11px;letter-spacing:1px;margin:14px 10px 4px}
#nav a{display:block;padding:7px 10px;border-radius:8px;color:var(--tx);text-decoration:none;font-size:14px;cursor:pointer}
#nav a.on{background:var(--card);color:var(--ac);font-weight:600}#nav a i{float:right;width:8px;height:8px;border-radius:4px;background:var(--wa);margin-top:7px;display:none}#nav a.ch i{display:block}
input.ch,select.ch,textarea.ch{border-color:var(--wa)!important}
#bar{position:fixed;left:0;right:0;bottom:0;background:#0B2430;border-top:2px solid var(--ac);padding:10px 18px;display:none;align-items:center;gap:12px;z-index:9}
#bar span{flex:1;color:var(--wa)}#bar button{margin:0}#bar.ok span{color:var(--ok)}
@media(max-width:760px){.lay{display:block}#nav{width:auto;position:sticky;top:0;z-index:8;background:var(--bg);display:flex;overflow-x:auto;gap:4px;padding:6px 0}#nav .g{display:none}#nav a{white-space:nowrap;background:var(--card)}}h1{font-size:22px;margin:4px 0 2px}h2{font-size:15px;color:var(--ac);margin:0 0 10px}
.card{background:var(--card);border-radius:12px;padding:14px 16px;margin:14px 0}
label{display:block;color:var(--mu);font-size:13px;margin-top:8px}
select,input{width:100%;padding:8px 10px;border-radius:8px;border:1px solid #1E4252;background:#061A23;color:var(--tx);font:inherit}
.row{display:grid;grid-template-columns:1fr 1fr;gap:10px}
button{background:var(--ac);color:#03222A;border:0;border-radius:8px;padding:9px 16px;font:600 14px system-ui;cursor:pointer;margin-top:12px}
button.sec{background:#1E4252;color:var(--tx)}small,.mu{color:var(--mu)}
pre{white-space:pre-wrap;word-break:break-all;background:#061A23;padding:10px;border-radius:8px;font-size:12px;max-height:300px;overflow:auto}
.ck{display:flex;gap:8px;align-items:center;color:var(--tx);font-size:14px}.ck input{width:auto;margin:0}
th{text-align:left;color:var(--mu);font-weight:500;font-size:13px;padding:3px 8px 3px 0}
.al{color:var(--al)}.wa{color:var(--wa)}.ok{color:var(--ok)}.due{color:#FFE04D;font-weight:600}#mt th{text-align:left;font-weight:500;color:var(--mu);font-size:12px}#mt td{padding:4px 6px 4px 0}#mt input,#mt select{margin:0}#mt select{width:auto}#mt .md{width:150px}#mt button{margin:0;padding:7px 12px}#mt button:disabled{opacity:.4;cursor:default}#mt .mst{white-space:nowrap}td{padding:3px 8px 3px 0}.rg td,.rg th{padding:3px 4px 3px 0}.rg input{padding:6px 6px}
</style></head><body><main>
<h1>)HTML" PRODUCT_NAME R"HTML(</h1><div class="mu">Red Sea ReefBeat monitor &middot; v)HTML" FW_VERSION R"HTML(</div>
<div id="otaWarn" class="card wa" style="display:none">The update password is still the default (<b>reefota</b>), so anyone on your network could install firmware on this unit. Set your own under <a href="#pass" onclick="go('pass');return false" style="color:inherit"><b>Passwords</b></a>.</div>

<div class="lay"><nav id="nav"></nav><div id="ct">
<div class="card"><h2>Status</h2><div id="st" class="mu">Loading&hellip;</div></div>

<form id="f">
<div class="card"><h2>Wi-Fi</h2>
<label>Network name (SSID)</label><input name="ssid">
<label>Password <small>(leave blank to keep current)</small></label><input name="pass" type="password">
<label>Second network (optional, e.g. work)</label><input name="ssid2">
<label>Second network password <small>(leave blank to keep current)</small></label><input name="pass2" type="password">
<small>Reef Watch joins whichever of the two is in range. The first one is treated as home.</small>
<div class="mu" style="margin-top:6px">Connected now: <span id="wifiNow">-</span></div>
</div>

<div class="card"><h2>Red Sea devices (local IP addresses)</h2>
<small>Tip: give each device a DHCP reservation in your router so its address never changes.</small>
<div class="row"><div><label>ReefControl</label><input name="ipControl" placeholder="192.168.1.x"></div>
<div><label>ReefATO+</label><input name="ipAto"></div>
<div><label>ReefDose</label><input name="ipDose"></div>
<div><label>ReefDose 2 (optional)</label><input name="ipDose2" placeholder="blank if you have one ReefDose"></div><div><label>EHEIM autofeeder+ (optional)</label><input name="ipFeeder" placeholder="blank if you have none"></div>
<div><label>ReefMat</label><input name="ipMat"></div>
<div><label>ReefRun</label><input name="ipRun"></div>
<div><label>ReefControl Power</label><input name="ipPower"></div>
<div><label>ReefLED 1</label><input name="ipLed1"></div>
<div><label>ReefLED 2</label><input name="ipLed2"></div>
<div><label>ReefWave 1</label><input name="ipWave1"></div>
<div><label>ReefWave 2</label><input name="ipWave2"></div></div>
<button type="button" class="sec" onclick="scan()">Scan network for devices</button>
<div id="scan" class="mu"></div>
</div>

<div class="card"><h2>Alarm ranges</h2><input type="hidden" name="rangesSet" value="1">
<label class="ck" style="margin-top:0"><input type="checkbox" name="useDeviceRanges" value="1" onchange="rgShow()"> Use the ranges set in the ReefBeat app</label>
<div id="rgApp"><small>Read from your ReefControl; change them in the ReefBeat app. Inside the <span class="ok">normal</span> range is fine, between normal and critical is a <span class="wa">warning</span>, beyond critical is an <span class="al">alarm</span>.</small>
<table id="rgAppT" style="margin-top:6px;width:100%"></table></div>
<div id="rgOwn"><small>Your own ranges (used when the box above is not ticked, or the ReefControl can't be read). Inside the <span class="ok">normal</span> range is fine, between normal and critical is a <span class="wa">warning</span>, beyond critical is an <span class="al">alarm</span>.</small>
<table class="rg" style="margin-top:6px;width:100%"><tr><th></th><th class="al">Critical below</th><th class="ok">Normal from</th><th class="ok">Normal to</th><th class="al">Critical above</th></tr>
<tr><td>Temp &deg;C</td><td><input name="tempMin" type="number" step="0.1"></td><td><input name="tempNLo" type="number" step="0.1"></td><td><input name="tempNHi" type="number" step="0.1"></td><td><input name="tempMax" type="number" step="0.1"></td></tr>
<tr><td>pH</td><td><input name="phMin" type="number" step="0.01"></td><td><input name="phNLo" type="number" step="0.01"></td><td><input name="phNHi" type="number" step="0.01"></td><td><input name="phMax" type="number" step="0.01"></td></tr>
<tr><td>Salinity</td><td><input name="salMin" type="number" step="any"></td><td><input name="salNLo" type="number" step="any"></td><td><input name="salNHi" type="number" step="any"></td><td><input name="salMax" type="number" step="any"></td></tr>
<tr><td>ORP mV</td><td><input name="orpMin" type="number"></td><td><input name="orpNLo" type="number"></td><td><input name="orpNHi" type="number"></td><td><input name="orpMax" type="number"></td></tr></table>
<small>Salinity in SG (e.g. 1.025) or ppt (e.g. 35), whichever is shown below.</small></div>
<div class="row"><div><label>Show salinity as</label><select name="salSG"><option value="1">SG (e.g. 1.026)</option><option value="0">ppt (e.g. 35.0)</option></select></div><div></div></div>
</div>

<div class="card"><h2>Warnings &amp; maintenance</h2><div class="row">
<div><label>)HTML" ATO_RES_LABEL R"HTML(</label><input name="atoReservoirL" type="number" step="0.1" min="0"></div><div><label>ATO warn below (days)</label><input name="atoWarnDays" type="number"></div>
<div><label>Probe calibration interval (days)</label><input name="calDays" type="number" min="7" max="365"></div>
<div><label>pH probe last calibrated</label><input name="calPh" type="date"></div>
<div><label>Salinity probe last calibrated</label><input name="calSal" type="date"></div>
<div><label>Dose warn below (days)</label><input name="doseWarnDays" type="number"></div><div><label>Fleece warn below (days)</label><input name="matWarnDays" type="number"></div><div><label>ReefMat new roll length (m) <small>(ReefMat 1200: 35)</small></label><input name="matRollM" type="number" step="0.5" min="1" max="200"><small id="matRealInfo"></small></div>
)HTML" RESTORE_FIELD R"HTML(<div style="grid-column:1/-1"><label>Check for firmware updates once a day (1 = on, 0 = off) <small>(asks GitHub, where Reef Watch is published, whether there is a newer version; nothing is installed unless you choose to)</small></label><input name="updateCheck" type="number" min="0" max="1"></div></div></div>

<div class="card"><h2>Display</h2><div class="row">
<div><label>Auto-rotate pages (1 = on, 0 = off)</label><input name="autoRotate" type="number" min="0" max="1"></div>
<div><label>Seconds per page</label><input name="rotateSec" type="number" min="3" max="120"></div>
<div><label>Screen off at <small>(blank = never)</small></label><input name="screenOff" type="time"></div><div><label>Screen on at</label><input name="screenOn" type="time"></div>
<small style="grid-column:1/-1">Between these times the screen is off. Touch it to turn it on for 15 minutes; that first touch only wakes it. A problem that needs you (one that stops the page rotation, such as a leak or an empty ATO) turns the screen on and keeps it on until it is cleared.</small>
)HTML" DIM_FIELDS R"HTML(
</div></div>
)HTML" MAINT_CARD R"HTML(<div class="card"><h2>Temperature source</h2><small>The display shows the first source in this list that is fitted, switched on and giving a sensible reading; if it drops out, the next one takes over.</small><div class="row"><div><label>1st choice</label><select name="ts0"><option value="ph">pH/Temp probe (ReefControl)</option><option value="ec">Salinity/Temp probe (ReefControl)</option><option value="ato">ATO sensor (ReefATO+)</option><option value="power">Probe on ReefControl Power</option><option value="none">(none)</option></select></div><div><label>2nd choice</label><select name="ts1"><option value="ph">pH/Temp probe (ReefControl)</option><option value="ec">Salinity/Temp probe (ReefControl)</option><option value="ato">ATO sensor (ReefATO+)</option><option value="power">Probe on ReefControl Power</option><option value="none">(none)</option></select></div><div><label>3rd choice</label><select name="ts2"><option value="ph">pH/Temp probe (ReefControl)</option><option value="ec">Salinity/Temp probe (ReefControl)</option><option value="ato">ATO sensor (ReefATO+)</option><option value="power">Probe on ReefControl Power</option><option value="none">(none)</option></select></div><div><label>4th choice</label><select name="ts3"><option value="ph">pH/Temp probe (ReefControl)</option><option value="ec">Salinity/Temp probe (ReefControl)</option><option value="ato">ATO sensor (ReefATO+)</option><option value="power">Probe on ReefControl Power</option><option value="none">(none)</option></select></div></div></div>
<div class="card"><h2>Dosing</h2><input type="hidden" name="doseSet" value="1"><label class="ck" style="margin-top:0"><input type="checkbox" name="doseRedSea" value="1"> Use Red Sea bottle colours (Part 1&ndash;4 from the supplement names)</label>
<small>Untick to choose your own colour for each head. Short label is optional: leave it blank and long names are shortened automatically. Bottle is the full container size for that head: the ring on the Dosing dial shows how much is left in it (Red Sea 4-part Large: 2000 / 2000 / 1000 / 1000 - Part 2 comes as two 2 L bottles).</small>
<table style="margin-top:8px;width:100%"><tr><th>Head &middot; name in ReefBeat</th><th>Short label</th><th>Colour</th><th>Bottle (ml)</th></tr><tr><td class="mu" style="white-space:nowrap">ReefDose 1 &middot; head 1<br><span id="dn0" style="color:var(--tx)"></span></td><td><input name="dl0" maxlength="12" style="width:120px"></td><td><input type="color" name="dc0" style="width:46px;height:34px;padding:2px"></td><td><input name="db0" type="number" min="10" max="20000" step="10" style="width:84px"></td></tr><tr><td class="mu" style="white-space:nowrap">ReefDose 1 &middot; head 2<br><span id="dn1" style="color:var(--tx)"></span></td><td><input name="dl1" maxlength="12" style="width:120px"></td><td><input type="color" name="dc1" style="width:46px;height:34px;padding:2px"></td><td><input name="db1" type="number" min="10" max="20000" step="10" style="width:84px"></td></tr><tr><td class="mu" style="white-space:nowrap">ReefDose 1 &middot; head 3<br><span id="dn2" style="color:var(--tx)"></span></td><td><input name="dl2" maxlength="12" style="width:120px"></td><td><input type="color" name="dc2" style="width:46px;height:34px;padding:2px"></td><td><input name="db2" type="number" min="10" max="20000" step="10" style="width:84px"></td></tr><tr><td class="mu" style="white-space:nowrap">ReefDose 1 &middot; head 4<br><span id="dn3" style="color:var(--tx)"></span></td><td><input name="dl3" maxlength="12" style="width:120px"></td><td><input type="color" name="dc3" style="width:46px;height:34px;padding:2px"></td><td><input name="db3" type="number" min="10" max="20000" step="10" style="width:84px"></td></tr><tr><td class="mu" style="white-space:nowrap">ReefDose 2 &middot; head 1<br><span id="dn4" style="color:var(--tx)"></span></td><td><input name="dl4" maxlength="12" style="width:120px"></td><td><input type="color" name="dc4" style="width:46px;height:34px;padding:2px"></td><td><input name="db4" type="number" min="10" max="20000" step="10" style="width:84px"></td></tr><tr><td class="mu" style="white-space:nowrap">ReefDose 2 &middot; head 2<br><span id="dn5" style="color:var(--tx)"></span></td><td><input name="dl5" maxlength="12" style="width:120px"></td><td><input type="color" name="dc5" style="width:46px;height:34px;padding:2px"></td><td><input name="db5" type="number" min="10" max="20000" step="10" style="width:84px"></td></tr><tr><td class="mu" style="white-space:nowrap">ReefDose 2 &middot; head 3<br><span id="dn6" style="color:var(--tx)"></span></td><td><input name="dl6" maxlength="12" style="width:120px"></td><td><input type="color" name="dc6" style="width:46px;height:34px;padding:2px"></td><td><input name="db6" type="number" min="10" max="20000" step="10" style="width:84px"></td></tr><tr><td class="mu" style="white-space:nowrap">ReefDose 2 &middot; head 4<br><span id="dn7" style="color:var(--tx)"></span></td><td><input name="dl7" maxlength="12" style="width:120px"></td><td><input type="color" name="dc7" style="width:46px;height:34px;padding:2px"></td><td><input name="db7" type="number" min="10" max="20000" step="10" style="width:84px"></td></tr></table></div>
<div class="card"><h2>Pages</h2><small>Untick pages you don&rsquo;t need, e.g. for devices you don&rsquo;t own. Home and System are always shown.</small><input type="hidden" name="pagesSet" value="1">
<div class="row"><label class="ck"><input type="checkbox" name="pg1" value="1"> Temperature</label><label class="ck"><input type="checkbox" name="pg2" value="1"> pH</label><label class="ck"><input type="checkbox" name="pg3" value="1"> Salinity</label><label class="ck"><input type="checkbox" name="pg4" value="1"> ORP</label><label class="ck"><input type="checkbox" name="pg5" value="1"> ATO</label><label class="ck"><input type="checkbox" name="pg6" value="1"> Dosing</label><label class="ck"><input type="checkbox" name="pg7" value="1"> Dosing 2</label><label class="ck"><input type="checkbox" name="pg8" value="1"> ReefMat</label><label class="ck"><input type="checkbox" name="pg9" value="1"> Pumps</label><label class="ck"><input type="checkbox" name="pg10" value="1"> Power</label><label class="ck"><input type="checkbox" name="pg11" value="1"> Lights</label><label class="ck"><input type="checkbox" name="pg12" value="1"> Flow</label><label class="ck"><input type="checkbox" name="pg14" value="1"> Feeder</label></div></div>
)HTML" VPN_CARD R"HTML(<div class="card"><h2>Passwords</h2><small><b>Update password:</b> needed to install new firmware. Every unit starts with <b>reefota</b> &ndash; set your own so nobody else on your network can change the firmware.</small><div class="row">
<div><label>Current update password</label><input name="curOta" type="password" autocomplete="off"></div><div><label>New update password (4+ characters)</label><input name="newOta" type="password" autocomplete="new-password"></div>
</div><input type="hidden" name="webPassSet" value="1"><small style="display:block;margin-top:12px"><b>Settings page password</b> (optional): when set, your browser asks for it before showing this page; user name <b>reefwatch</b>. Status: <span id="webPassState">-</span>. Holding the System page for 10 seconds and choosing <i>Reset password</i> removes it and puts the update password back to reefota.</small>
<div class="row"><div><label>New settings page password (6+ characters)</label><input name="newWeb" type="password" autocomplete="new-password"></div><div><label class="ck" style="margin-top:30px"><input type="checkbox" name="webPassOff" value="1"> No settings page password</label></div></div>
</div>
<span id="msg" class="ok" style="display:none"></span>
</form>

<div class="card"><h2>About</h2><small>Reef Watch is free, open-source software (GPL-3.0) and is not affiliated with or endorsed by Red Sea. If it's useful to you, you can support its development at <a href="https://github.com/sponsors/SirCozak" target="_blank" style="color:var(--ac)">github.com/sponsors/SirCozak</a>. Source, updates and print files: <a href="https://github.com/SirCozak/Reef-Watch-Public" target="_blank" style="color:var(--ac)">github.com/SirCozak/Reef-Watch-Public</a>.<br>Built with Arduino-ESP32 (LGPL-2.1), LVGL (MIT), LovyanGFX (FreeBSD), ArduinoJson (MIT), WireGuard-ESP32 (BSD-3-Clause) and the Barlow Condensed and Inter fonts (SIL Open Font Licence).</small></div>
<div class="card"><h2>Firmware update</h2>
<div id="fwBox" class="mu">Checking for updates...</div>
<small>Current version )HTML" FW_VERSION R"HTML(. Choose a <b>firmware.bin</b> (in <code>.pio\build\lite\</code> after a build) and the update password.</small>
<form id="up"><input type="file" id="fw" accept=".bin" style="margin-top:8px"><label>Update password</label><input type="password" id="upw">
<button type="submit">Upload &amp; install</button> <span id="upmsg" class="mu"></span></form></div>

<div class="card"><h2>Backup &amp; restore</h2><small>Download every setting to a file: Wi-Fi, device addresses, alarm ranges, pages, screen, dosing labels)HTML" BK_ROUTINES R"HTML(. Keep it somewhere safe &ndash; it contains your Wi-Fi password. Load it back here, or onto a replacement or second unit, to set it up in one go.</small>
<label class="ck"><input type="checkbox" id="bkVpn"> Include the VPN config (contains its private key)</label>
<button type="button" onclick="bkDown()">Download backup</button>
<label>Restore from a backup file</label><input type="file" id="bkFile" accept=".json"><button type="button" onclick="bkRestore()">Restore</button> <span id="bkmsg" class="mu"></span></div>

<div class="card"><h2>Graphs</h2><small>Temperature, pH, salinity, ORP and power over 24 hours, 7 days or 30 days, plus top-up and dosing per day.</small><br><a href="/graphs"><button type="button">Open graphs</button></a></div>

<div class="card"><h2>Event log</h2><small>Everything that happened to your devices in the last 30 days: switched on/off, mode changes, offline, alerts)HTML" EV_CARD_PRO R"HTML(.</small><br><a href="/events"><button type="button">Open event log</button></a></div>

<div class="card"><h2>Raw device data</h2>
<small>Shows exactly what a device returns &ndash; useful if a value shows &ldquo;--&rdquo;.</small>
<div class="row"><div><label>Device</label><input id="rd" value="ato" list="devs"></div><div><label>Path</label><input id="rp" value="/dashboard"></div></div>
<datalist id="devs"><option>control<option>ato<option>dose<option>dose2<option>mat<option>run<option>power<option>led1<option>led2<option>wave1<option>wave2</datalist>
<button type="button" class="sec" onclick="raw()">Fetch</button><pre id="raw"></pre></div>
)HTML" PRO_CARD R"HTML(</div></div>
<div id="bar"><span id="barT"></span><button type="button" class="sec" onclick="undoAll()">Undo</button><button type="button" onclick="saveAll()">Save changes</button></div>
</main><script>
const f=document.getElementById('f');
fetch('/api/settings').then(r=>r.json()).then(s=>{for(const k in s){if(k=='appRanges')continue;if(f[k]){if(f[k].type=='checkbox')f[k].checked=!!s[k];else f[k].value=s[k]}else{const e=document.getElementById(k);if(e)e.textContent=s[k]}}rgFill(s.appRanges);rgShow();document.getElementById('otaWarn').style.display=s.otaDefault?'':'none';document.getElementById('webPassState').textContent=s.webPassOn?'set':'none';f.webPassOff.checked=false;base();mtLoad()});
function rgShow(){const a=f.useDeviceRanges.checked;document.getElementById('rgApp').style.display=a?'':'none';document.getElementById('rgOwn').style.display=a?'none':''}
function rgFill(A){const t=document.getElementById('rgAppT');if(!A){t.innerHTML='<tr><td class="wa">Not read from the ReefControl yet - your own ranges below are used until it is.</td></tr>';document.getElementById('rgOwn').style.display='';return}
 const N=[['temp','Temp &deg;C'],['ph','pH'],['sal','Salinity'],['orp','ORP mV']];let h='<tr><th></th><th class="al">Critical below</th><th class="ok">Normal</th><th class="al">Critical above</th></tr>';
 for(const[k,l]of N){const r=A[k];if(!r)continue;h+=`<tr><td>${l}</td><td>${r[0]??'-'}</td><td>${r[1]} &ndash; ${r[2]}</td><td>${r[3]??'-'}</td></tr>`}t.innerHTML=h}
f.onsubmit=e=>{e.preventDefault();saveAll()};
function cls(l){return l==3?'al':l==2?'wa':'ok'}
function bkDown(){location.href='/api/backup?vpn='+(document.getElementById('bkVpn').checked?1:0)}
async function bkRestore(){const m=document.getElementById('bkmsg'),fl=document.getElementById('bkFile').files[0];
 if(!fl){m.textContent='Choose a backup file first.';return}
 let b;try{b=JSON.parse(await fl.text())}catch(e){m.textContent='That is not a Reef Watch backup file.';return}
 if(!b.reefwatch_backup||!b.settings){m.textContent='That is not a Reef Watch backup file.';return}
 if(!confirm('Replace the settings on this unit with the backup from '+(b.made||'?')+' ('+b.edition+' '+b.firmware+')?'))return;
 const S=b.settings,q=new URLSearchParams();q.append('pagesSet','1');q.append('vpnSet','1');q.append('doseSet','1');
 for(const k in S){const v=S[k];if(v===null||typeof v==='object')continue;
  if(/^pg\d+$/.test(k)||k=='vpnOn'||k=='doseRedSea'){if(v==1||v===true)q.append(k,'1')}else q.append(k,v)}
 m.textContent='Restoring settings...';
 let t=await (await fetch('/api/settings',{method:'POST',body:q})).text();
 if(b.routines){const r=await fetch('/api/routines',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({routines:b.routines})});if(r.status!=404)t+=' '+await r.text()}
 m.textContent='Restored. '+t;setTimeout(()=>location.reload(),3000)}
function st(){fetch('/api/state').then(r=>r.json()).then(s=>{let h='';
 h+=s.alerts.length?s.alerts.map(a=>`<div class="${cls(a.level)}">&#9679; ${a.text}</div>`).join(''):'<div class="ok">All parameters OK</div>';
 h+='<table style="margin-top:8px">';for(const[k,v]of Object.entries(s.devices))h+=`<tr><td>${k}</td><td class="${v.online?'ok':(v.configured?'al':'mu')}">${v.configured?(v.online?'online':'offline'):'not set'}</td><td class="mu">${v.model||''} ${v.error||''}</td></tr>`;
 document.getElementById('st').innerHTML=h+'</table>'}).catch(()=>{})}
st();setInterval(st,10000);
function esc(t){return String(t).replace(/[&<>]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;'}[c]))}
function fwShow(){fetch('/api/fw').then(r=>r.json()).then(s=>{let h='';
 if(s.state=='preparing'||s.state=='downloading')h=`Installing ${esc(s.latest)}: ${s.progress}% &ndash; the unit restarts by itself when it is done.`;
 else if(s.available)h=`<b class="ok">Version ${esc(s.latest)} is available</b> (this unit has ${esc(s.installed)}).`+(s.notes?`<pre style="white-space:pre-wrap">${esc(s.notes)}</pre>`:'')+`Type the update password in the box below, then <button type="button" onclick="fwGo()">Install ${esc(s.latest)}</button>`;
 else if(s.latest)h=`Up to date: ${esc(s.installed)} is the latest version.`;
 else h=s.state=='checking'?'Checking GitHub...':'Not checked yet.';
 if(s.error)h+=`<div class="wa">${esc(s.error)}</div>`;
 if(s.state!='downloading'&&s.state!='preparing')h+=` <button type="button" class="sec" onclick="fetch('/api/fw/check',{method:'POST'});document.getElementById('fwBox').textContent='Checking GitHub...';setTimeout(fwShow,8000)">Check now</button>`;
 document.getElementById('fwBox').innerHTML=h}).catch(()=>{})}
function fwGo(){if(!confirm('Install the new version now? The unit restarts by itself when it is done (about a minute); your settings are kept.'))return;
 fetch('/api/fw/install?pw='+encodeURIComponent(document.getElementById('upw').value),{method:'POST'}).then(r=>r.text()).then(t=>{alert(t);setInterval(fwShow,3000)})}
fwShow();
function scan(){fetch('/api/scan',{method:'POST'});const el=document.getElementById('scan');
 const t=setInterval(()=>fetch('/api/scan').then(r=>r.json()).then(s=>{
  el.innerHTML=(s.running?`Scanning&hellip; ${Math.round(s.progress/2.54)}%`:'Scan complete')+'<br>'+
   (s.found.length?s.found.map(d=>`${d.ip} &mdash; <b>${d.model}</b> ${d.name}`).join('<br>'):'No devices found yet');
  if(!s.running)clearInterval(t)}),1500)}
document.getElementById('up').onsubmit=e=>{e.preventDefault();const f=fw.files[0];if(!f)return;
 const x=new XMLHttpRequest();x.open('POST','/update?pw='+encodeURIComponent(upw.value));
 x.upload.onprogress=p=>upmsg.textContent='Uploading '+Math.round(100*p.loaded/p.total)+'%';
 x.onload=()=>{upmsg.textContent=x.responseText;if(x.status==200)setTimeout(()=>location.reload(),15000)};
 x.onerror=()=>upmsg.textContent='Upload failed';const d=new FormData();d.append('fw',f);x.send(d)};

// ---- sections, and one Save bar that sends only what changed ----------------------------------------
const SEC=[['Setup',[['status','Status'],['devices','Red Sea devices','Red Sea devices'],['wifi','Wi-Fi'],['vpn','VPN','VPN']]],
 ['Screen',[['display','Display'],['pages','Pages'],['dosing','Dosing']]],
 ['Alerts',[['ranges','Alarm ranges'],['warn','Warnings &amp; maintenance','Warnings'],['maint','Maintenance reminders','Maintenance reminders'],['temp','Temperature source']]],
 ['System',[['routines','Routines'],['pass','Passwords'],['fw','Firmware update'],['backup','Backup &amp; restore','Backup']]],
 ['Tools',[['graphs','Graphs'],['events','Event log'],['raw','Raw device data'],['about','About']]]];
const cards=[...document.querySelectorAll('#ct .card')];let cur='status';
function secOf(c){const h=c.querySelector('h2');if(!h)return'';const t=h.textContent;
 for(const[,L]of SEC)for(const[k,n,p]of L){const m=(p||n).replace('&amp;','&');if(t.startsWith(m))return k}return''}
cards.forEach(c=>c.dataset.sec=secOf(c));
(function(){let h='';for(const[g,L]of SEC){const have=L.filter(([k])=>cards.some(c=>c.dataset.sec==k));if(!have.length)continue;
 h+=`<div class="g">${g.toUpperCase()}</div>`+have.map(([k,n])=>`<a data-k="${k}" onclick="go('${k}')">${n}<i></i></a>`).join('')}
 document.getElementById('nav').innerHTML=h;go(location.hash.slice(1)||'status')})();
function go(k){if(!cards.some(c=>c.dataset.sec==k))k='status';cur=k;cards.forEach(c=>c.style.display=c.dataset.sec==k?'':'none');
 document.querySelectorAll('#nav a').forEach(a=>a.classList.toggle('on',a.dataset.k==k));history.replaceState(null,'','#'+k);window.scrollTo(0,0)}
const els=()=>[...f.elements].filter(e=>e.name&&e.type!='hidden'&&e.type!='submit'&&e.type!='button'&&e.type!='file');
let B={};const val=e=>e.type=='checkbox'?e.checked:e.value;
function base(){B={};els().forEach(e=>B[e.name]=val(e));mark()}
const secret=e=>e.type=='password'||e.name=='vpnConf';
function changed(){return els().filter(e=>secret(e)?e.value!='':B[e.name]!==val(e))}
function mark(){const c=changed();els().forEach(e=>e.classList.toggle('ch',c.includes(e)));
 const s=new Set(c.map(e=>e.closest('.card')?.dataset.sec));document.querySelectorAll('#nav a').forEach(a=>a.classList.toggle('ch',s.has(a.dataset.k)));
 const bar=document.getElementById('bar');bar.classList.remove('ok');
 if(c.length){const names=[...s].map(k=>{for(const[,L]of SEC)for(const[kk,n]of L)if(kk==k)return n.replace('&amp;','&');return k});
  document.getElementById('barT').textContent=`\u25CF ${c.length} unsaved change${c.length>1?'s':''} \u00B7 ${names.join(', ')}`;bar.style.display='flex'}
 else if(!bar.dataset.msg)bar.style.display='none'}
f.addEventListener('input',mark);f.addEventListener('change',mark);
// settings that only make sense together are always sent together (the unit reads the whole group)
const GRP=[['pagesSet',n=>/^pg\d+$/.test(n)],['rangesSet',n=>n=='useDeviceRanges'],['doseSet',n=>/^d[lcb]\d$/.test(n)||n=='doseRedSea'],
 ['vpnSet',n=>/^vpn/.test(n)],['webPassSet',n=>n=='newWeb'||n=='webPassOff'],['',n=>/^ts\d$/.test(n)],['',n=>n=='curOta'||n=='newOta']];
function saveAll(){const c=changed();if(!c.length)return;const q=new URLSearchParams(),done=new Set();
 const add=e=>{if(done.has(e.name))return;done.add(e.name);if(e.type=='checkbox'){if(e.checked)q.append(e.name,e.value||'1')}else q.append(e.name,e.value)};
 for(const e of c){const g=GRP.find(([,t])=>t(e.name));if(g){if(g[0]&&!done.has(g[0])){q.append(g[0],'1');done.add(g[0])}els().filter(x=>g[1](x.name)).forEach(add)}else add(e)}
 const bar=document.getElementById('bar');document.getElementById('barT').textContent='Saving\u2026';
 fetch('/api/settings',{method:'POST',body:q}).then(r=>r.text()).then(t=>{els().filter(secret).forEach(e=>e.value='');base();if(q.has('maint'))mtLoad();
  bar.classList.add('ok');bar.dataset.msg=1;document.getElementById('barT').textContent='\u2713 '+t;bar.style.display='flex';
  setTimeout(()=>{delete bar.dataset.msg;mark()},6000)}).catch(()=>{document.getElementById('barT').textContent='Not saved - check the connection and try again'})}
function undoAll(){if(f.maint&&B.maint!==undefined&&f.maint.value!==B.maint)setTimeout(mtLoad,0);els().forEach(e=>{if(secret(e))e.value='';else if(e.type=='checkbox')e.checked=B[e.name];else e.value=B[e.name]});if(f.useDeviceRanges)rgShow();mark()}
window.addEventListener('beforeunload',e=>{if(changed().length){e.preventDefault();e.returnValue=''}});

// ---- maintenance reminders: a table kept in step with the hidden "maint" field (saved with the Save bar) ----
let MT=[];
const mtEsc=t=>String(t).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
function mtDue(r){if(!r.d)return 0;const p=r.d.split('-').map(Number);let d=new Date(p[0],p[1]-1,p[2]);
 if(r.u=='m'){const day=p[2];d=new Date(p[0],p[1]-1+r.k,1);d.setDate(Math.min(day,new Date(d.getFullYear(),d.getMonth()+1,0).getDate()))}else d.setDate(d.getDate()+r.k*(r.u=='w'?7:1));
 const t=new Date();t.setHours(0,0,0,0);return Math.round((d-t)/86400000)}
function mtTxt(n){return n<0?`Overdue ${-n} day${n==-1?'':'s'}`:n==0?'Due today':`In ${n} day${n==1?'':'s'}`}
function mtRead(){return [...document.querySelectorAll('#mt tr[data-i]')].map(tr=>{const q=c=>tr.querySelector(c);return {n:q('.mn').value.trim(),k:Math.max(1,parseInt(q('.mk').value)||1),u:q('.mu2').value,d:q('.md').value,i:+tr.dataset.i}}).filter(r=>r.n)}
function mtSync(){f.maint.value=JSON.stringify(mtRead().map(r=>({n:r.n,k:r.k,u:r.u,d:r.d})));
 document.querySelectorAll('#mt tr[data-i]').forEach(tr=>{const r={k:Math.max(1,parseInt(tr.querySelector('.mk').value)||1),u:tr.querySelector('.mu2').value,d:tr.querySelector('.md').value};
  const n=mtDue(r),st=tr.querySelector('.mst');st.textContent=mtTxt(n);st.className='mst '+(n<=0?'due':'mu')});
 const dirty=B.maint!==undefined&&f.maint.value!==B.maint;document.querySelectorAll('#mt .mdone').forEach(b=>{b.disabled=dirty||b.dataset.i<0;b.title=dirty?'Save your changes first':''});
 document.getElementById('mtMsg').textContent=dirty?'Save to keep the changes; Done works again after saving.':'';mark()}
function mtRow(r,i){const tr=document.createElement('tr');tr.dataset.i=i;
 tr.innerHTML=`<td><input class="mn" maxlength="32" style="width:170px" value="${mtEsc(r.n)}"></td><td style="white-space:nowrap"><input class="mk" type="number" min="1" max="999" style="width:56px" value="${r.k}"> <select class="mu2"><option value="d">days</option><option value="w">weeks</option><option value="m">months</option></select></td><td><input class="md" type="date" value="${r.d||''}"></td><td class="mst"></td><td style="white-space:nowrap"><button type="button" class="mdone" data-i="${i}">Done</button> <button type="button" class="sec" title="Remove" onclick="this.closest('tr').remove();mtSync()">&times;</button></td>`;
 tr.querySelector('.mu2').value=r.u||'m';tr.querySelector('.mdone').onclick=()=>mtDone(i);
 tr.querySelectorAll('input,select').forEach(e=>{e.removeAttribute('name');e.addEventListener('input',mtSync);e.addEventListener('change',mtSync)});
 document.getElementById('mt').appendChild(tr)}
function mtLoad(){if(!document.getElementById('mt'))return;fetch('/api/maint').then(r=>r.json()).then(j=>{MT=j.items||[];document.querySelectorAll('#mt tr[data-i]').forEach(t=>t.remove());
 MT.map((r,i)=>({r,i,n:mtDue(r)})).sort((a,b)=>a.n-b.n).forEach(x=>mtRow(x.r,x.i));
 mtSync();B.maint=f.maint.value;mtSync()}).catch(()=>{})}
function mtAdd(){if(document.querySelectorAll('#mt tr[data-i]').length>=12){document.getElementById('mtMsg').textContent='12 reminders at most.';return}
 const t=new Date(),d=t.getFullYear()+'-'+String(t.getMonth()+1).padStart(2,'0')+'-'+String(t.getDate()).padStart(2,'0');
 mtRow({n:'',k:3,u:'m',d},-1);document.querySelector('#mt tr:last-child .mn').focus();mtSync()}
function mtDone(i){fetch('/api/maint/done?i='+i,{method:'POST'}).then(r=>r.text()).then(t=>{document.getElementById('mtMsg').textContent=t;mtLoad()})}
function raw(){document.getElementById('raw').textContent='Loading...';
 fetch(`/api/raw?dev=${rd.value}&path=${encodeURIComponent(rp.value)}`).then(r=>r.text()).then(t=>{
  try{t=JSON.stringify(JSON.parse(t),null,2)}catch(e){} document.getElementById('raw').textContent=t})}
</script></body></html>)HTML";

// Optional settings-page password (HTTP basic auth, user name "reefwatch"). Off when none is set.
// /update is not covered: it has its own update password.
bool webAuthOk() {
  if (g_settings.webPass.isEmpty()) return true;
  if (server.authenticate("reefwatch", g_settings.webPass.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, PRODUCT_NAME);
  return false;
}
static std::function<void()> A(std::function<void()> f) { return [f] { if (webAuthOk()) f(); }; }

static void sendJson(const JsonDocument& doc) {
  String out; serializeJson(doc, out);
  server.send(200, "application/json", out);
}

static void settingsToJson(JsonDocument& d) {
  const Settings& s = g_settings;
  d["ssid"] = s.wifiSsid; d["ssid2"] = s.wifiSsid2;
  d["wifiNow"] = WiFi.isConnected() ? WiFi.SSID() + " \xC2\xB7 access point " + WiFi.BSSIDstr() + " \xC2\xB7 channel " + String(WiFi.channel()) + " \xC2\xB7 " + String(WiFi.RSSI()) + " dBm" : String("not connected");
  d["vpnOn"] = s.vpnOn; if (s.vpnPort) d["vpnPort"] = s.vpnPort; d["vpnHave"] = s.vpnConf.length() ? "saved" : "none"; d["vpnStatus"] = vpnStatus();
  d["ipControl"] = s.ipControl; d["ipAto"] = s.ipAto; d["ipDose"] = s.ipDose; d["ipMat"] = s.ipMat;
  d["ipRun"] = s.ipRun; d["ipPower"] = s.ipPower; d["ipLed1"] = s.ipLed1; d["ipLed2"] = s.ipLed2;
  d["ipWave1"] = s.ipWave1; d["ipWave2"] = s.ipWave2;
  d["tempMin"] = s.tempMin; d["tempMax"] = s.tempMax; d["phMin"] = s.phMin; d["phMax"] = s.phMax;
  d["salSG"] = s.salSG ? 1 : 0;
  d["useDeviceRanges"] = s.useDeviceRanges ? 1 : 0;
  d["otaDefault"] = s.otaPass == OTA_PASSWORD;          // nag until the owner sets their own update password
  d["webPassOn"] = s.webPass.length() > 0;
  if (s.salSG) { d["salMin"] = serialized(String(pptToSg(s.salMin), 4)); d["salMax"] = serialized(String(pptToSg(s.salMax), 4)); }
  else         { d["salMin"] = s.salMin; d["salMax"] = s.salMax; } d["orpMin"] = s.orpMin; d["orpMax"] = s.orpMax;
  {   // normal ranges as in effect (no own normal range set: the 10 % rule), in the display unit
    const char* lo[4] = {"tempNLo", "phNLo", "salNLo", "orpNLo"}; const char* hi[4] = {"tempNHi", "phNHi", "salNHi", "orpNHi"};
    const int dp[4] = {1, 2, 4, 0};
    for (int k = 0; k < 4; k++) {
      ProbeRange r = ownProbeRange((ProbeKind)k);
      int p = (k == 2 && !s.salSG) ? 1 : dp[k];
      d[lo[k]] = serialized(String(r.dmin, p)); d[hi[k]] = serialized(String(r.dmax, p));
    }
  }
  {   // the ReefControl's own ranges (ReefBeat app), display unit, for the read-only table
    ReefState st; reefStateCopyInto(st);
    if (st.control.devRangesLoaded) {
      JsonObject a = d["appRanges"].to<JsonObject>(); const char* nm[4] = {"temp", "ph", "sal", "orp"}; const int dp[4] = {1, 2, 3, 0};
      for (int k = 0; k < 4; k++) {
        ProbeRange r = deviceProbeRange(st.control, (ProbeKind)k);
        if (!r.valid()) continue;
        int p = (k == 2 && !s.salSG) ? 1 : dp[k];
        JsonArray v = a[nm[k]].to<JsonArray>();
        auto add = [&](float x) { if (isnan(x)) v.add(nullptr); else v.add(serialized(String(x, p))); };
        add(r.amin); add(r.dmin); add(r.dmax); add(r.amax);
      }
    }
  }
  d["atoReservoirL"] = s.atoReservoirMl / 1000.0; d["atoWarnDays"] = s.atoWarnDays;
  d["calDays"] = s.calDays;
  auto ymd = [](uint32_t t) -> String { if (!t) return String(); time_t tt = t; struct tm tmv; localtime_r(&tt, &tmv);
                                        char b[12]; strftime(b, sizeof b, "%Y-%m-%d", &tmv); return String(b); };
  d["calPh"] = ymd(s.calPh); d["calSal"] = ymd(s.calSal); d["calOrp"] = ymd(s.calOrp);
  d["doseWarnDays"] = s.doseWarnDays; d["matWarnDays"] = s.matWarnDays; d["matRollM"] = s.matRollM;
  d["matRealInfo"] = isnan(s.matRealM) ? String("Not measured yet: when a roll runs out, Reef Watch records how much it really gave and uses that for the days and metres left.")
                   : "Your last roll gave " + String(s.matRealM, 1) + " m; days and metres left use this.";
  d["autoRotate"] = s.autoRotate ? 1 : 0; d["rotateSec"] = s.rotateSec; d["autoRestore"] = s.autoRestore ? 1 : 0; d["updateCheck"] = s.updateCheck ? 1 : 0;
  d["brightness"] = s.brightness; d["nightBrightness"] = s.nightBrightness;
  d["nightStart"] = s.nightStart; d["nightEnd"] = s.nightEnd;
  { auto hm = [](int m) -> String { if (m < 0) return String(); char b[6]; snprintf(b, sizeof b, "%02d:%02d", m / 60, m % 60); return b; };
    d["screenOff"] = hm(s.screenOffMin); d["screenOn"] = hm(s.screenOnMin); }
  d["nightSun"] = s.nightSun ? 1 : 0; d["nightSunOffset"] = s.nightSunOffset; d["nightShade"] = s.nightShade;
  if (!isnan(s.lat)) d["lat"] = serialized(String(s.lat, 2)); else d["lat"] = "";
  if (!isnan(s.lon)) d["lon"] = serialized(String(s.lon, 2)); else d["lon"] = "";
  { int r, st; time_t now = time(nullptr); char b[64] = "clock not set yet";
    if (isnan(s.lat) || isnan(s.lon)) snprintf(b, sizeof b, "enter your latitude and longitude first");
    else if (now > 1700000000 && sunTimes(now, s.lat, s.lon, r, st)) {
      int dim = (st + s.nightSunOffset + 1440) % 1440, up = (r - s.nightSunOffset + 1440) % 1440;
      snprintf(b, sizeof b, "sunrise %02d:%02d, sunset %02d:%02d - dims %02d:%02d to %02d:%02d", r / 60, r % 60, st / 60, st % 60, dim / 60, dim % 60, up / 60, up % 60); }
    d["sunToday"] = b; }
  for (int p = 1; p <= 14; p++) if (p != PG_SYS) d["pg" + String(p)] = (s.pagesMask >> p) & 1;
  {   // temperature source order -> ts0..ts3
    String o = s.tempOrder + ","; int st = 0, i = 0;
    while (i < 4) { int cm = o.indexOf(',', st); if (cm < 0) break; String k = o.substring(st, cm); st = cm + 1; if (k.length()) d["ts" + String(i++)] = k; }
    while (i < 4) d["ts" + String(i++)] = "none";
  }
  d["ipFeeder"] = s.ipFeeder;
#ifdef REEF_PRO
  d["maint"] = maintJson();
#endif
  d["ipDose2"] = s.ipDose2; d["doseRedSea"] = s.doseRedSea ? 1 : 0;
  for (int i = 0; i < 8; i++) {
    char hx[8]; snprintf(hx, sizeof hx, "#%06X", (unsigned)(s.doseColor[i] & 0xFFFFFF));
    d["dl" + String(i)] = s.doseLabel[i]; d["dc" + String(i)] = hx; d["db" + String(i)] = s.doseBottleMl[i];
  }
  {                                              // names as set in ReefBeat, shown beside each row
    static ReefState& snap = *psNew<ReefState>(); reefStateCopyInto(snap);
    for (int i = 0; i < 8; i++) { const DoseHead& h = (i < 4 ? snap.dose : snap.dose2).heads[i % 4];
      d["dn" + String(i)] = h.present ? (h.name.length() ? h.name : String("(no name)")) : String("not fitted"); }
  }
}
static void handleGetSettings() { JsonDocument d; settingsToJson(d); sendJson(d); }

// Backup: every setting (plus routines on the Pro) as one JSON file. Wi-Fi passwords are included so a
// restore is complete; the VPN config only when asked for (it holds a private key).
static void handleBackup() {
  JsonDocument d;
  d["reefwatch_backup"] = 1; d["edition"] = EDITION; d["firmware"] = FW_VERSION;
  { time_t t = time(nullptr); char b[24] = ""; if (t > 1700000000) { struct tm tmv; localtime_r(&t, &tmv); strftime(b, sizeof b, "%Y-%m-%d %H:%M", &tmv); } d["made"] = b; }
  JsonDocument sj; settingsToJson(sj);
  for (const char* k : {"wifiNow", "vpnStatus", "vpnHave", "sunToday"}) sj.remove(k);
  for (int i = 0; i < 8; i++) sj.remove("dn" + String(i));
  sj["pass"] = g_settings.wifiPass; sj["pass2"] = g_settings.wifiPass2;
  if (server.arg("vpn") == "1" && g_settings.vpnConf.length()) sj["vpnConf"] = g_settings.vpnConf;
  d["settings"] = sj;
#ifdef REEF_PRO
  { JsonDocument r; if (!deserializeJson(r, routinesJson())) d["routines"] = r["routines"]; }
#endif
  String name = "reefwatch-" + String(EDITION) + "-backup";
  { time_t t = time(nullptr); if (t > 1700000000) { struct tm tmv; localtime_r(&t, &tmv); char b[12]; strftime(b, sizeof b, "-%Y%m%d", &tmv); name += b; } }
  name.toLowerCase();
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + name + ".json\"");
  String out; serializeJsonPretty(d, out);
  server.send(200, "application/json", out);
}


static bool s_wifiChanged = false;
static bool s_updating = false, s_updateAuthOk = false;
bool webUpdating() { return s_updating; }

// Firmware upload. Lite: streamed straight into the spare app partition. Pro: received whole into PSRAM
// first, then written to flash in one go - the 7" panel's picture shares the memory bus with flash, and
// writing as the data arrives made uploads slow and could hang them (as with updates from GitHub).
#ifdef REEF_PRO
static uint8_t* s_upBuf = nullptr; static size_t s_upCap = 0, s_upLen = 0; static bool s_upOverflow = false;
#endif
static bool s_upFail = false;
static void handleUpdateUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    s_updateAuthOk = server.arg("pw") == g_settings.otaPass;
    if (!s_updateAuthOk) return;
    s_updating = true; s_upFail = false;
    g_powerAvg.save(); g_probeAvg.save();
    uiShowSetup(true, "Updating firmware", "receiving...", "do not unplug");
#ifdef REEF_PRO
    s_upLen = 0; s_upOverflow = false;
    size_t want = server.clientContentLength();
    s_upCap = (want > 65536 && want < 6 * 1024 * 1024) ? want : 4 * 1024 * 1024;
    s_upBuf = (uint8_t*)heap_caps_malloc(s_upCap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_upBuf && !Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);   // no room: stream as before
#else
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
#endif
  } else if (up.status == UPLOAD_FILE_WRITE && s_updateAuthOk) {
#ifdef REEF_PRO
    if (s_upBuf) {
      if (s_upLen + up.currentSize <= s_upCap) { memcpy(s_upBuf + s_upLen, up.buf, up.currentSize); s_upLen += up.currentSize; }
      else s_upOverflow = true;
    } else
#endif
    if (Update.write(up.buf, up.currentSize) != up.currentSize) Update.printError(Serial);
    static uint32_t lastUi = 0;
    if (millis() - lastUi > 3000) { lastUi = millis();   // (each redraw pauses the upload)
      uiShowSetup(true, "Updating firmware", "receiving " + String(up.totalSize / 1024) + " KB", "do not unplug"); lv_timer_handler(); }
  } else if (up.status == UPLOAD_FILE_END && s_updateAuthOk) {
#ifdef REEF_PRO
    if (s_upBuf) {
      bool good = !s_upOverflow && s_upLen > 65536 && s_upBuf[0] == 0xE9;
      if (good) fwBlankWarning();                    // 10 s countdown, then dark while flash is written
      bool ok = good && !s_upOverflow && s_upLen > 65536 && s_upBuf[0] == 0xE9 && Update.begin(s_upLen, U_FLASH);
      for (size_t off = 0; ok && off < s_upLen; off += 4096) { size_t n = min((size_t)4096, s_upLen - off); ok = Update.write(s_upBuf + off, n) == n; }
      if (ok) ok = Update.end(true);
      if (!ok) { Update.abort(); s_upFail = true; displaySetBrightness(255); }
      heap_caps_free(s_upBuf); s_upBuf = nullptr;
      if (!ok) Update.printError(Serial);
      return;
    }
#endif
    if (!Update.end(true)) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
#ifdef REEF_PRO
    if (s_upBuf) { heap_caps_free(s_upBuf); s_upBuf = nullptr; }
#endif
    Update.abort(); s_updating = false;
  }
}

static void handleUpdateDone() {
  if (!s_updateAuthOk) { server.send(403, "text/plain", "Wrong update password"); return; }
  bool ok = !Update.hasError() && !s_upFail;
  server.send(ok ? 200 : 500, "text/plain", ok ? "Update installed - restarting..." : "Update failed - still on the old version");
  if (ok) { uiShowSetup(true, "Update installed", "restarting...", ""); lv_timer_handler(); delay(500); ESP.restart(); }
  s_updating = false;
  uiShowSetup(false, "", "", "");
}
bool webWifiChanged() { bool c = s_wifiChanged; s_wifiChanged = false; return c; }


static const char PAGE_EV[] PROGMEM = R"HTML(<!doctype html><html><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Event log</title><style>
:root{--bg:#04121A;--card:#0B2430;--tx:#E6F1F5;--mu:#7F97A3;--ac:#2EC4B6;--ok:#3DDC97;--wa:#FFB020;--al:#FF4D4F}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--tx);font:15px/1.45 system-ui,sans-serif}
main{max-width:860px;margin:auto;padding:16px}h1{font-size:22px;margin:4px 0 2px}a{color:var(--ac)}
.card{background:var(--card);border-radius:12px;padding:14px 16px;margin:14px 0}
select{padding:7px 9px;border-radius:8px;border:1px solid #1E4252;background:#061A23;color:var(--tx);font:inherit}
button{background:var(--ac);color:#03222A;border:0;border-radius:8px;padding:8px 14px;font:600 14px system-ui;cursor:pointer}
button.sec{background:#1E4252;color:var(--tx)}.mu{color:var(--mu)}
.bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
table{width:100%;border-collapse:collapse}td,th{padding:6px 8px;border-bottom:1px solid #12313E;vertical-align:top;text-align:left}
th{color:var(--mu);font-weight:500;font-size:13px}td.w{white-space:nowrap;color:var(--mu)}
.alert{color:var(--wa)}.alarm{color:var(--al)}.cleared{color:var(--ok)}.by{color:var(--ac);font-size:12px}
</style></head><body><main>
<h1>Event log</h1><div class="mu"><a href="/">&larr; Settings</a> &middot; last 30 days, newest first</div>
<div class="card bar">
<select id="ty"><option value="">Everything</option><option value="dev">Devices (on/off, mode, offline)</option><option value="alert">Alerts</option><option value="cmd">Reef Watch commands, routines, doses</option><option value="system">System</option></select>
<select id="dv"><option value="">All devices</option></select>
<button class="sec" onclick="load()">Refresh</button><button onclick="csv()">Download CSV</button><span id="n" class="mu"></span></div>
<div class="card"><table><thead><tr><th>When</th><th>Device</th><th>What happened</th></tr></thead><tbody id="tb"><tr><td colspan=3 class=mu>Loading&hellip;</td></tr></tbody></table></div>
</main><script>
let E=[];const $=i=>document.getElementById(i);
const grp=t=>t=='device'||t=='mode'?'dev':t=='alert'||t=='cleared'?'alert':t=='command'||t=='routine'||t=='dose'?'cmd':'system';
function esc(s){return s.replace(/[&<>]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;'})[c])}
function shown(){const t=$('ty').value,d=$('dv').value;return E.filter(e=>(!t||grp(e.type)==t)&&(!d||e.dev==d))}
function draw(){const v=shown();$('n').textContent=v.length+' of '+E.length+' events';
 $('tb').innerHTML=v.map(e=>{let c=e.type=='alert'?(e.text.startsWith('ALARM')?'alarm':'alert'):e.type=='cleared'?'cleared':'';
  return '<tr><td class=w>'+e.when+'</td><td>'+esc(e.dev||'')+'</td><td class="'+c+'">'+esc(e.text)+(e.n>1?' <span class=mu>(x'+e.n+')</span>':'')+(e.by?' <span class=by>Reef Watch</span>':'')+'</td></tr>'}).join('')||'<tr><td colspan=3 class=mu>Nothing logged yet</td></tr>'}
function load(){fetch('/api/events').then(r=>r.json()).then(d=>{E=d.reverse();const ds=[...new Set(E.map(e=>e.dev).filter(x=>x))].sort();
 const cur=$('dv').value;$('dv').innerHTML='<option value="">All devices</option>'+ds.map(x=>'<option'+(x==cur?' selected':'')+'>'+esc(x)+'</option>').join('');draw()})}
function csv(){const q=s=>'"'+String(s).replace(/"/g,'""')+'"';const rows=[['time','type','device','event','count','by Reef Watch']].concat(shown().map(e=>[e.t?new Date(e.t*1000).toISOString():'',e.type,e.dev,e.text,e.n,e.by?'yes':'']));
 const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([rows.map(r=>r.map(q).join(',')).join('\n')],{type:'text/csv'}));a.download='reefwatch-events.csv';a.click()}
$('ty').onchange=draw;$('dv').onchange=draw;load();
</script></body></html>)HTML";


static const char PAGE_GR[] PROGMEM = R"HTML(<!doctype html><html><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Graphs</title><style>
:root{--bg:#04121A;--card:#0B2430;--tx:#E6F1F5;--mu:#7F97A3;--ac:#2EC4B6}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--tx);font:15px/1.45 system-ui,sans-serif}
main{max-width:860px;margin:auto;padding:16px}h1{font-size:22px;margin:4px 0 2px}a{color:var(--ac)}
.card{background:var(--card);border-radius:12px;padding:12px 14px;margin:14px 0}
.hd{display:flex;justify-content:space-between;align-items:baseline;gap:8px;flex-wrap:wrap}.hd b{font-size:15px}
.st{color:var(--mu);font-size:13px}canvas{width:100%;height:170px;display:block;margin-top:6px}
.seg{display:inline-flex;background:#061A23;border-radius:9px;padding:3px;gap:3px}
.seg button{background:none;border:0;color:var(--mu);padding:6px 12px;border-radius:7px;font:600 14px system-ui;cursor:pointer}
.seg button.on{background:var(--ac);color:#03222A}.mu{color:var(--mu)}
</style></head><body><main>
<h1>Graphs</h1><div class="mu"><a href="/">&larr; Settings</a></div>
<div class="card hd"><div class="seg" id="seg"><button data-r="24" class="on">24 hours</button><button data-r="168">7 days</button><button data-r="720">30 days</button></div><span class="st">Averages: 5 min (24 h, 7 days), hourly (30 days)</span></div>
<div id="charts"></div>
<div class="card"><div class="hd"><b>Top-up (ATO) per day</b><span class="st" id="st_ato"></span></div><canvas id="c_ato"></canvas></div>
<div class="card"><div class="hd"><b>Dosing per day</b><span class="st" id="st_dose"></span></div><canvas id="c_dose"></canvas></div>
</main><script>
const M=[{m:0,c:'#FF7A59'},{m:1,c:'#9B8CFF'},{m:2,c:'#3FC1E8'},{m:3,c:'#B6E35A'},{m:4,c:'#F2C14E'}];
const HEADC=['#3FC1E8','#62D26F','#C86BD6','#FF5A6E','#F2C14E','#9B8CFF','#FF7A59','#B6E35A'];
let R=24;const $=i=>document.getElementById(i);
$('charts').innerHTML=M.map(x=>'<div class="card"><div class="hd"><b id="n'+x.m+'"></b><span class="st" id="s'+x.m+'"></span></div><canvas id="c'+x.m+'"></canvas></div>').join('');
function setup(cv){const r=cv.getBoundingClientRect(),d=devicePixelRatio||1;cv.width=r.width*d;cv.height=r.height*d;const g=cv.getContext('2d');g.scale(d,d);return [g,r.width,r.height]}
function fmtT(t,step,span){const d=new Date(t*1000);return span>2*86400?d.toLocaleDateString([], {day:'numeric',month:'short'}):d.toLocaleTimeString([], {hour:'2-digit',minute:'2-digit',hour12:false})}
function line(cv,d,col){const [g,W,H]=setup(cv);const v=d.v,n=v.length,ok=v.filter(x=>x!==null);g.font='11px system-ui';g.fillStyle='#7F97A3';
 if(!ok.length){g.fillText('No readings yet',8,H/2);return}
 let lo=Math.min(...ok),hi=Math.max(...ok);const minSpan=4*Math.pow(10,-d.dec);if(hi-lo<minSpan){const c=(hi+lo)/2;lo=c-minSpan/2;hi=c+minSpan/2}const pad=(hi-lo)*0.12;lo-=pad;hi+=pad;
 const L=44,B=18,x=i=>L+(W-L-6)*i/Math.max(1,n-1),y=val=>4+(H-B-8)*(1-(val-lo)/(hi-lo));
 g.strokeStyle='#12313E';g.lineWidth=1;for(let k=0;k<=3;k++){const yy=4+(H-B-8)*k/3;g.beginPath();g.moveTo(L,yy);g.lineTo(W-6,yy);g.stroke();g.fillText((hi-(hi-lo)*k/3).toFixed(d.dec),2,yy+4)}
 const span=d.step*n;for(let k=0;k<=4;k++){const i=Math.round((n-1)*k/4);const t=d.end-(n-1-i)*d.step;const tx=fmtT(t,d.step,span);g.fillText(tx,Math.min(x(i)-12,W-40),H-3)}
 g.strokeStyle=col;g.lineWidth=2;g.beginPath();let on=false;v.forEach((val,i)=>{if(val===null){on=false;return}on?g.lineTo(x(i),y(val)):g.moveTo(x(i),y(val));on=true});g.stroke()}
function bars(cv,sets,labels){const [g,W,H]=setup(cv);g.font='11px system-ui';g.fillStyle='#7F97A3';const n=sets[0].v.length;
 let hi=0;sets.forEach(s=>s.v.forEach(x=>{if(x!==null&&x>hi)hi=x}));if(!hi){g.fillText('No data yet',8,H/2);return}hi*=1.1;
 const L=44,B=18,bw=(W-L-6)/n,y=val=>4+(H-B-8)*(1-val/hi);
 g.strokeStyle='#12313E';for(let k=0;k<=3;k++){const yy=4+(H-B-8)*k/3;g.beginPath();g.moveTo(L,yy);g.lineTo(W-6,yy);g.stroke();g.fillText((hi-hi*k/3).toFixed(hi<10?1:0),2,yy+4)}
 for(let i=0;i<n;i++){const w=bw*0.8/sets.length;sets.forEach((s,k)=>{const val=s.v[i];if(val===null)return;g.fillStyle=s.c;g.fillRect(L+i*bw+bw*0.1+k*w,y(val),w-1,(H-B-4)-y(val))});
  if(i%5==4||i==n-1){g.fillStyle='#7F97A3';g.fillText(labels[i],L+i*bw,H-3)}}}
function load(){M.forEach(x=>fetch('/api/history?m='+x.m+'&r='+R).then(r=>r.json()).then(d=>{$('n'+x.m).textContent=d.name+(d.unit?' ('+d.unit+')':'');
 const ok=d.v.filter(v=>v!==null);$('s'+x.m).textContent=ok.length?'min '+Math.min(...ok).toFixed(d.dec)+' · avg '+(ok.reduce((a,b)=>a+b,0)/ok.length).toFixed(d.dec)+' · max '+Math.max(...ok).toFixed(d.dec):'';line($('c'+x.m),d,x.c)}))}
function loadDaily(){fetch('/api/daily').then(r=>r.json()).then(d=>{const lab=d.ato.map((_,i)=>{const t=new Date((d.end-(d.ato.length-1-i)*86400)*1000);return t.getDate()+'/'+(t.getMonth()+1)});
 const a=d.ato.map(x=>x===null?null:x/1000);bars($('c_ato'),[{v:a,c:'#5B8CFF'}],lab);const ok=a.filter(x=>x!==null);$('st_ato').textContent=ok.length?'litres · avg '+(ok.reduce((p,q)=>p+q,0)/ok.length).toFixed(1)+' L/day':'';
 const hs=d.heads.map((h,i)=>({v:h.v,c:HEADC[i],n:h.name}));if(hs.length){bars($('c_dose'),hs,lab);$('st_dose').innerHTML='ml · '+hs.map(h=>'<span style="color:'+h.c+'">'+h.n+'</span>').join(' · ')}})}
document.querySelectorAll('#seg button').forEach(b=>b.onclick=()=>{document.querySelectorAll('#seg button').forEach(x=>x.classList.remove('on'));b.classList.add('on');R=+b.dataset.r;load()});
load();loadDaily();
</script></body></html>)HTML";

static void handlePostSettings() {
#ifdef REEF_PRO
  if (server.hasArg("maint")) maintSetJson(server.arg("maint"));   // maintenance reminders (Pro): the whole list
#endif
  Settings& s = g_settings;
  auto argS = [](const char* k, String& v) { if (server.hasArg(k)) { v = server.arg(k); v.trim(); } };
  auto argF = [](const char* k, float& v) { if (server.hasArg(k) && server.arg(k).length()) v = server.arg(k).toFloat(); };
  auto argI = [](const char* k, int& v)   { if (server.hasArg(k) && server.arg(k).length()) v = server.arg(k).toInt(); };

  settingsLock();
  // a device's address entered for the first time turns its dial on (the Pages ticks are for hiding one)
  struct DevPg { String* ip; uint16_t bits; } devPg[] = {
    {&s.ipControl, (1u << PG_TEMP) | (1u << PG_PH) | (1u << PG_SAL) | (1u << PG_ORP)}, {&s.ipAto, 1u << PG_ATO},
    {&s.ipDose, 1u << PG_DOSE}, {&s.ipDose2, 1u << PG_DOSE2}, {&s.ipMat, 1u << PG_MAT}, {&s.ipRun, 1u << PG_RUN},
    {&s.ipPower, 1u << PG_POWER}, {&s.ipLed1, 1u << PG_LED}, {&s.ipLed2, 1u << PG_LED}, {&s.ipWave1, 1u << PG_WAVE},
    {&s.ipWave2, 1u << PG_WAVE}, {&s.ipFeeder, 1u << PG_FEED} };
  bool hadIp[sizeof devPg / sizeof devPg[0]];
  for (size_t i = 0; i < sizeof devPg / sizeof devPg[0]; i++) hadIp[i] = devPg[i].ip->length() > 0;
  String oldSsid = s.wifiSsid, oldSsid2 = s.wifiSsid2;
  argS("ssid", s.wifiSsid);
  if (server.hasArg("pass") && server.arg("pass").length()) s.wifiPass = server.arg("pass");
  argS("ssid2", s.wifiSsid2);
  if (server.hasArg("pass2") && server.arg("pass2").length()) s.wifiPass2 = server.arg("pass2");
  String vpnMsg;
  if (server.hasArg("vpnSet")) { s.vpnOn = server.hasArg("vpnOn"); int vp = server.arg("vpnPort").toInt(); s.vpnPort = (vp > 0 && vp < 65536) ? vp : 0; }
  if (server.hasArg("vpnConf") && server.arg("vpnConf").length()) {
    String c = server.arg("vpnConf"), err;
    if (vpnConfigValid(c, err)) { s.vpnConf = c; vpnMsg = " VPN config saved."; }
    else vpnMsg = " VPN config NOT saved: " + err + ".";
  }
  argS("ipControl", s.ipControl); argS("ipAto", s.ipAto); argS("ipDose", s.ipDose); argS("ipMat", s.ipMat);
  argS("ipRun", s.ipRun); argS("ipPower", s.ipPower); argS("ipLed1", s.ipLed1); argS("ipLed2", s.ipLed2);
  argS("ipWave1", s.ipWave1); argS("ipWave2", s.ipWave2);
  argF("tempMin", s.tempMin); argF("tempMax", s.tempMax); argF("phMin", s.phMin); argF("phMax", s.phMax);
  argF("salMin", s.salMin); argF("salMax", s.salMax);
  argF("tempNLo", s.tempNLo); argF("tempNHi", s.tempNHi); argF("phNLo", s.phNLo); argF("phNHi", s.phNHi);
  argF("salNLo", s.salNLo); argF("salNHi", s.salNHi); argF("orpNLo", s.orpNLo); argF("orpNHi", s.orpNHi);
  if (!isnan(s.salNLo) && s.salNLo < 2.f) s.salNLo = sgToPpt(s.salNLo);
  if (!isnan(s.salNHi) && s.salNHi < 2.f) s.salNHi = sgToPpt(s.salNHi);
  // Values under 2 are SG (1.0xx); convert to ppt for storage
  if (s.salMin < 2.f) s.salMin = sgToPpt(s.salMin);
  if (s.salMax < 2.f) s.salMax = sgToPpt(s.salMax);
  { int sgv = s.salSG; argI("salSG", sgv); s.salSG = sgv != 0; }
  if (server.hasArg("rangesSet")) s.useDeviceRanges = server.hasArg("useDeviceRanges");      // tick box on the page
  else { int dr = s.useDeviceRanges; argI("useDeviceRanges", dr); s.useDeviceRanges = dr != 0; }   // backups: 1 / 0 argF("orpMin", s.orpMin); argF("orpMax", s.orpMax);
  { float l = s.atoReservoirMl / 1000.f; argF("atoReservoirL", l); if (l >= 0 && l < 1000) s.atoReservoirMl = (int)lroundf(l * 1000.f); }  // entered in litres, kept in ml
  argI("atoWarnDays", s.atoWarnDays);
  argI("doseWarnDays", s.doseWarnDays); argI("calDays", s.calDays);
  // dates "YYYY-MM-DD" -> unix (local noon); empty = leave as is
  auto argDate = [](const char* k, uint32_t& v) {
    if (!server.hasArg(k)) return; String a = server.arg(k); if (a.length() != 10) return;
    struct tm tmv = {}; tmv.tm_year = a.substring(0, 4).toInt() - 1900; tmv.tm_mon = a.substring(5, 7).toInt() - 1;
    tmv.tm_mday = a.substring(8, 10).toInt(); tmv.tm_hour = 12; tmv.tm_isdst = -1;
    time_t t = mktime(&tmv); if (t > 1600000000) v = (uint32_t)t; };
  argDate("calPh", s.calPh); argDate("calSal", s.calSal); argDate("calOrp", s.calOrp); argI("matWarnDays", s.matWarnDays);
  { float r = s.matRollM; argF("matRollM", r); if (r >= 1 && r <= 200) s.matRollM = r; }
  int rot = s.autoRotate, rs = s.rotateSec;
  argI("autoRotate", rot); argI("rotateSec", rs);
  s.autoRotate = rot != 0; s.rotateSec = constrain(rs, 3, 120);
  { int ar = s.autoRestore ? 1 : 0; argI("autoRestore", ar); s.autoRestore = ar != 0; }
  { int uc = s.updateCheck ? 1 : 0; argI("updateCheck", uc); s.updateCheck = uc != 0; }
  int b = s.brightness, nb = s.nightBrightness, ns = s.nightStart, ne = s.nightEnd;
  argI("brightness", b); argI("nightBrightness", nb); argI("nightStart", ns); argI("nightEnd", ne);
  s.brightness = constrain(b, 5, 255); s.nightBrightness = constrain(nb, 0, 255);
  s.nightStart = constrain(ns, -1, 23); s.nightEnd = constrain(ne, 0, 23);
  { auto hm = [](const char* k, int16_t& v) { if (!server.hasArg(k)) return; String a = server.arg(k); a.trim();
      if (!a.length()) { v = -1; return; } int c = a.indexOf(':'); if (c < 1) return;
      int h = a.substring(0, c).toInt(), m = a.substring(c + 1).toInt(); if (h >= 0 && h < 24 && m >= 0 && m < 60) v = h * 60 + m; };
    hm("screenOff", s.screenOffMin); hm("screenOn", s.screenOnMin); }
  { int sh = s.nightShade; argI("nightShade", sh); s.nightShade = constrain(sh, 0, 90); }
  { int sun = s.nightSun, so = s.nightSunOffset; argI("nightSun", sun); argI("nightSunOffset", so); s.nightSun = sun != 0; s.nightSunOffset = constrain(so, -180, 180); }
  { float la = s.lat, lo = s.lon; argF("lat", la); argF("lon", lo); if (la >= -90 && la <= 90) s.lat = la; if (lo >= -180 && lo <= 180) s.lon = lo; }
  argS("ipDose2", s.ipDose2);
  argS("ipFeeder", s.ipFeeder);
  if (server.hasArg("ts0")) {                  // temperature source order (no duplicates, "none" skipped)
    String o;
    for (int i = 0; i < 4; i++) {
      String k = server.arg("ts" + String(i));
      if ((k == "ph" || k == "ec" || k == "ato" || k == "power") && o.indexOf(k) < 0) o += (o.length() ? "," : "") + k;
    }
    if (o.length()) s.tempOrder = o;
  }
  if (server.hasArg("doseSet")) {
    s.doseRedSea = server.hasArg("doseRedSea");
    for (int i = 0; i < 8; i++) {
      String k = "dl" + String(i); if (server.hasArg(k)) { s.doseLabel[i] = server.arg(k); s.doseLabel[i].trim(); }
      k = "dc" + String(i);
      if (server.hasArg(k) && server.arg(k).length() == 7) s.doseColor[i] = strtoul(server.arg(k).c_str() + 1, nullptr, 16);
      k = "db" + String(i);
      if (server.hasArg(k) && server.arg(k).length()) { int v = server.arg(k).toInt(); if (v >= 10 && v <= 20000) s.doseBottleMl[i] = v; }
    }
  }
  if (server.hasArg("pagesSet")) {
    uint16_t m = (1u << PG_HOME) | (1u << PG_SYS);
    for (int p = 1; p <= 14; p++) if (p != PG_SYS && server.hasArg("pg" + String(p))) m |= (1u << p);
    s.pagesMask = m;
  }
  for (size_t i = 0; i < sizeof devPg / sizeof devPg[0]; i++)
    if (!hadIp[i] && devPg[i].ip->length()) s.pagesMask |= devPg[i].bits;
  String pwMsg;
  if (server.hasArg("webPassSet")) {
    if (server.hasArg("webPassOff")) { if (s.webPass.length()) pwMsg += " Settings page password removed."; s.webPass = ""; }
    else if (server.arg("newWeb").length()) {
      if (server.arg("newWeb").length() < 6) pwMsg += " Settings page password NOT set: use 6 or more characters.";
      else { s.webPass = server.arg("newWeb"); pwMsg += " Settings page password set (user name reefwatch)."; }
    }
  }
  if (server.hasArg("newOta") && server.arg("newOta").length()) {
    if (server.arg("curOta") != s.otaPass)         pwMsg += " Update password NOT changed: current password is wrong.";
    else if (server.arg("newOta").length() < 4)    pwMsg += " Update password NOT changed: use 4 or more characters.";
    else { s.otaPass = server.arg("newOta"); ArduinoOTA.setPassword(s.otaPass.c_str()); pwMsg += " Update password changed."; }
  }
  settingsSave();
  settingsUnlock();
  reefClientPollNow();
  if (s.wifiSsid != oldSsid || s.wifiSsid2 != oldSsid2 || (server.hasArg("pass") && server.arg("pass").length()) || (server.hasArg("pass2") && server.arg("pass2").length())) {
    s_wifiChanged = true;
    server.send(200, "text/plain", "Saved. Reconnecting to Wi-Fi..." + pwMsg + vpnMsg);
  } else {
    server.send(200, "text/plain", "Saved." + pwMsg + vpnMsg);
  }
}

static void addDev(JsonObject o, const DeviceMeta& d) {
  o["configured"] = d.configured; o["online"] = d.online; o["model"] = d.model;
  o["error"] = d.error; o["age_s"] = d.lastOkMs ? (long)((millis() - d.lastOkMs) / 1000) : -1L;
}
static void putNum(JsonObject o, const char* k, float v) { if (!isnan(v)) o[k] = v; else o[k] = nullptr; }

static void handleState() {
  static ReefState& s = *psNew<ReefState>();
  reefStateCopyInto(s);
  std::vector<Alert> alerts;
  Level lvl = evaluateAlerts(s, alerts);
  JsonDocument d;
  d["level"] = (int)lvl;
  JsonObject ui = d["ui"].to<JsonObject>();          // diagnostics: what the screen is doing
  ui["page"] = uiCurrentPage();
  d["firmware"] = String(FW_VERSION) + " in " + safebootInfo();
  { JsonObject w = d["wifi"].to<JsonObject>(); w["ssid"] = WiFi.SSID(); w["bssid"] = WiFi.BSSIDstr(); w["channel"] = WiFi.channel(); w["rssi"] = WiFi.RSSI(); w["uptime_s"] = millis() / 1000; w["vpn"] = vpnStatus(); }
  d["reefbeat_cloud"] = s.internet == 1 ? "online" : s.internet == 2 ? "offline" : s.internet == 3 ? "partial" : "unknown";   // each device's /cloud link
  if (s.cloudOff) { JsonArray a = d["reefbeat_offline"].to<JsonArray>(); for (int i = 0; i < CLOUD_N; i++) if (s.cloudOff & (1u << i)) a.add(CLOUD_NAMES[i]); }
  { JsonObject m = d["mem"].to<JsonObject>();        // fast (internal) memory: Wi-Fi needs it to receive
    m["internal_free"] = heap_caps_get_free_size(MALLOC_CAP_INTERNAL); m["internal_min"] = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
    m["internal_largest"] = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL); m["psram_free"] = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    m["warn_kb"] = MEM_WARN_KB; }
  ui["idle_s"] = (millis() - displayLastTouchMs()) / 1000;
  ui["auto_rotate"] = g_settings.autoRotate;
  ui["rotate_s"] = g_settings.rotateSec;
  JsonObject rg = d["ranges"].to<JsonObject>();      // ranges in use (display units)
  rg["from_app"] = g_settings.useDeviceRanges && s.control.devRangesLoaded;
  const char* nm[4] = {"temp", "ph", "sal", "orp"};
  for (int k = 0; k < 4; k++) {
    ProbeRange r = probeRange(s.control, (ProbeKind)k);
    JsonArray a = rg[nm[k]].to<JsonArray>();
    a.add(r.amin); a.add(r.dmin); a.add(r.dmax); a.add(r.amax);
  }
  JsonArray al = d["alerts"].to<JsonArray>();
  for (auto& a : alerts) { JsonObject o = al.add<JsonObject>(); o["level"] = (int)a.level; o["text"] = a.text; }
  JsonObject dev = d["devices"].to<JsonObject>();
  addDev(dev["ReefControl"].to<JsonObject>(), s.control);
  addDev(dev["ReefATO+"].to<JsonObject>(), s.ato);
  addDev(dev["ReefDose"].to<JsonObject>(), s.dose);
  if (s.dose2.configured) addDev(dev["ReefDose 2"].to<JsonObject>(), s.dose2);
  if (s.feeder.configured) addDev(dev["Autofeeder+"].to<JsonObject>(), s.feeder);
  addDev(dev["ReefMat"].to<JsonObject>(), s.mat);
  addDev(dev["ReefRun"].to<JsonObject>(), s.run);
  addDev(dev["ReefPower"].to<JsonObject>(), s.power);
  addDev(dev["ReefLED 1"].to<JsonObject>(), s.led[0]);
  addDev(dev["ReefLED 2"].to<JsonObject>(), s.led[1]);
  addDev(dev["ReefWave 1"].to<JsonObject>(), s.wave[0]);
  addDev(dev["ReefWave 2"].to<JsonObject>(), s.wave[1]);
  JsonObject v = d["values"].to<JsonObject>();
  putNum(v, "temperature", s.control.temp.value); v["temperature_source"] = s.control.tempSource; v["temperature_backup_in_use"] = s.control.tempFromBackup;
  putNum(v, "power_backup_temperature", s.power.backupTempC); putNum(v, "ph", s.control.ph.value);
  putNum(v, "salinity_ppt", s.control.sal.value); putNum(v, "orp_mv", s.control.orp.value);
  v["leak"] = s.control.leak;
  putNum(v, "avg24_temperature", s.control.avgTemp); putNum(v, "avg24_ph", s.control.avgPh);
  putNum(v, "avg24_salinity_ppt", s.control.avgSal); putNum(v, "avg24_sg", s.control.avgSg);
  putNum(v, "avg24_orp_mv", s.control.avgOrp); putNum(v, "avg24_hours", s.control.avgHours);
  putNum(v, "ato_volume_left_ml", s.ato.volumeLeftMl); putNum(v, "ato_days_left", s.ato.daysLeft); { float avg = histAtoRateMl(s.ato); putNum(v, "ato_days_estimate", (isnan(s.ato.daysLeft) && !isnan(s.ato.volumeLeftMl) && avg > 50) ? s.ato.volumeLeftMl / avg : NAN); }
  putNum(v, "ato_today_ml", s.ato.todayMl); v["ato_mode"] = s.ato.mode; v["ato_water_level"] = s.ato.waterLevel;
  putNum(v, "mat_roll_m", s.mat.rollRemainingM); putNum(v, "mat_days_left", s.mat.daysLeft); putNum(v, "mat_roll_est_m", s.mat.estRemainingM); putNum(v, "mat_days_est", s.mat.estDaysLeft); putNum(v, "mat_used_m", s.mat.totalUsedM); putNum(v, "mat_overrun_m", s.mat.overrunM); v["mat_finished"] = s.mat.finished; v["mat_nearly_empty"] = s.mat.nearlyEmpty;
  JsonArray heads = v["dose_heads"].to<JsonArray>();
  for (int i = 0; i < s.dose.headCount && i < 4; i++) {
    JsonObject h = heads.add<JsonObject>(); h["name"] = s.dose.heads[i].name;
    putNum(h, "days_left", s.dose.heads[i].remainingDays); putNum(h, "ml_left", s.dose.heads[i].remainingMl);
    putNum(h, "dosed_today_ml", s.dose.heads[i].dosedTodayMl); putNum(h, "daily_target_ml", s.dose.heads[i].dailyMl);
  }
  JsonArray pumps = v["run_pumps"].to<JsonArray>();
  for (auto& p : s.run.pumps) if (p.present) {
    JsonObject o = pumps.add<JsonObject>(); o["name"] = p.name; o["type"] = p.type; o["state"] = p.state;
    o["intensity"] = p.intensity; putNum(o, "temp_c", p.tempC);
  }
  JsonArray socks = v["power_sockets"].to<JsonArray>();
  for (int i = 0; i < s.power.count; i++) {
    const PowerSocket& so = s.power.sockets[i];
    JsonObject o = socks.add<JsonObject>(); o["name"] = so.name; o["mode"] = so.mode; o["state"] = so.state;
    o["on"] = so.isOn(); putNum(o, "watts", so.watts); putNum(o, "avg_24h_w", so.avgW);
  }
  putNum(v, "power_total_w", s.power.totalW); putNum(v, "power_avg_24h_w", s.power.avgTotalW);
  v["skimmer_overskim_guard"] = s.run.overskimEnabled; v["skimmer_overskim_active"] = s.run.overskimActive();
  JsonArray leds = v["leds"].to<JsonArray>();
  for (auto& l : s.led) if (l.configured) {
    JsonObject o = leds.add<JsonObject>(); o["mode"] = l.mode; o["program"] = l.program;
    o["intensity"] = l.intensity; o["kelvin"] = l.kelvin; putNum(o, "temp_c", l.tempC); o["moon"] = l.moonName;
  }
  JsonArray waves = v["waves"].to<JsonArray>();
  for (auto& w : s.wave) if (w.configured) { JsonObject o = waves.add<JsonObject>(); o["mode"] = w.mode; o["programs"] = w.schedCount; }
  sendJson(d);
}

static void handleRaw() {
  String dev = server.arg("dev"), path = server.arg("path");
  if (!path.startsWith("/")) path = "/" + path;
  DeviceIps ips = settingsGetIps();
  String ip = dev == "control" ? ips.control : dev == "ato" ? ips.ato : dev == "dose" ? ips.dose
            : dev == "mat" ? ips.mat : dev == "run" ? ips.run : dev == "power" ? ips.power
            : dev == "led1" ? ips.led1 : dev == "led2" ? ips.led2 : dev == "wave1" ? ips.wave1
            : dev == "wave2" ? ips.wave2 : dev == "dose2" ? ips.dose2 : String();
  if (ip.isEmpty()) { server.send(400, "text/plain", "Unknown device or IP not set"); return; }
  int code;
  String body = reefHttpGet(ip, path, code, 6000);
  if (code != 200) { server.send(502, "text/plain", "Device replied: " + String(code)); return; }
  for (const char* key : {"\"api_key\":\"", "\"api_secret\":\""}) {      // never pass on the device's ReefBeat cloud key
    int i = body.indexOf(key);
    while (i >= 0) { int a = i + strlen(key), b = body.indexOf('"', a); if (b < 0) break; body = body.substring(0, a) + "(hidden)" + body.substring(b); i = body.indexOf(key, a); }
  }
  server.send(200, "application/json", body);
}

// GET /api/screenshot?page=N  ->  24-bit BMP of that page as drawn on the display
static void handleScreenshot() {
  int page = server.hasArg("page") ? server.arg("page").toInt() : uiCurrentPage();
  const uint32_t W = UI_W, H = UI_H, N = W * H * 2;
  uint8_t* px = (uint8_t*)ps_malloc(N);
  if (!px) { server.send(500, "text/plain", "no memory"); return; }
  if (!uiSnapshot(page, px, N)) { free(px); server.send(400, "text/plain", "bad page"); return; }
  const uint32_t rowBytes = W * 3, img = rowBytes * H;
  uint8_t hdr[54] = {'B','M'};
  auto put32 = [&](int o, uint32_t v) { hdr[o] = v; hdr[o+1] = v >> 8; hdr[o+2] = v >> 16; hdr[o+3] = v >> 24; };
  put32(2, 54 + img); put32(10, 54); put32(14, 40); put32(18, W); put32(22, (uint32_t)(-(int32_t)H));
  hdr[26] = 1; hdr[28] = 24; put32(34, img);
  server.setContentLength(54 + img);
  server.send(200, "image/bmp", "");
  server.sendContent((const char*)hdr, 54);
  static uint8_t* row = (uint8_t*)psAlloc(W * 3);
  const uint16_t* p16 = (const uint16_t*)px;
  for (uint32_t y = 0; y < H; y++) {
    for (uint32_t x = 0; x < W; x++) {
      uint16_t c = p16[y * W + x];
      row[x*3+0] = (c & 0x1F) << 3; row[x*3+1] = ((c >> 5) & 0x3F) << 2; row[x*3+2] = (c >> 11) << 3;
    }
    server.sendContent((const char*)row, W * 3);
  }
  free(px);
}

static void handleScanGet() {
  String out = "{\"running\":" + String(reefScanRunning() ? "true" : "false") +
               ",\"progress\":" + String(reefScanProgress()) +
               ",\"found\":" + reefScanResultsJson() + "}";
  server.send(200, "application/json", out);
}

void webStart() {
  server.on("/", HTTP_GET, A([] { server.send_P(200, "text/html", PAGE); }));
  server.on("/api/settings", HTTP_GET, A(handleGetSettings));
  server.on("/api/backup", HTTP_GET, A(handleBackup));
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  // firmware from the public releases: status, check now, install (needs the update password, like an upload)
  server.on("/api/fw", HTTP_GET, A([] {
    const FwInfo& f = fwInfo(); JsonDocument d;
    static const char* ST[] = {"idle", "checking", "ready", "preparing", "downloading", "failed"};
    d["installed"] = FW_VERSION; d["latest"] = f.latest; d["available"] = fwUpdateAvailable(); d["notes"] = f.notes;
    d["state"] = ST[(int)f.state]; d["progress"] = f.progress; d["error"] = f.error;
    String o; serializeJson(d, o); server.send(200, "application/json", o); }));
  server.on("/api/fw/check", HTTP_POST, A([] { fwCheckNow(); server.send(202, "text/plain", "checking"); }));
  server.on("/api/fw/install", HTTP_POST, A([] {
    if (server.arg("pw") != g_settings.otaPass) { server.send(403, "text/plain", "Wrong update password - type it in the box first."); return; }
    bool ok = fwInstall(server.arg("force") == "1");
    server.send(ok ? 202 : 409, "text/plain", ok ? "Installing - the unit restarts by itself when it is done (about a minute)." : "Nothing to install, or an update is already running."); }));
  server.on("/api/settings", HTTP_POST, A(handlePostSettings));
#ifdef REEF_PRO
  server.on("/api/maint", HTTP_GET, A([]() {          // maintenance reminders, stored order
    String out = "{\"clock\":" + String(maintClockOk() ? "true" : "false") + ",\"items\":" + maintJson() + "}";
    server.send(200, "application/json", out); }));
  server.on("/api/maint/done", HTTP_POST, A([]() {    // Done: last done = today
    int i = server.arg("i").toInt();
    if (!maintClockOk()) { server.send(409, "text/plain", "The clock isn't set yet - try again in a minute."); return; }
    bool ok = maintDone(i);
    server.send(ok ? 200 : 400, "text/plain", ok ? "Done - countdown restarted." : "That reminder no longer exists - reload the page."); }));
#endif
  server.on("/api/state", HTTP_GET, A(handleState));
  server.on("/api/screenshot", HTTP_GET, A(handleScreenshot));
#ifdef REEF_PRO
  // GET /api/ui?do=screen|open|close|sched|refill|events|whatsnew|graph&n=<number>   (Pro: views for screenshots)
  server.on("/api/ui", HTTP_GET, A([] {
    server.send(200, "text/plain", proUiCommand(server.arg("do"), server.hasArg("n") ? server.arg("n").toInt() : 1));
  }));
  // GET /api/routine                         -> status
  // GET /api/routine?pw=<update pw>&start=<n>[&test=1] | &end=1   (Pro only)
  server.on("/api/routine", HTTP_GET, A([] {
    String msg;
    if (server.hasArg("start") || server.hasArg("end")) {
      if (server.arg("pw") != g_settings.otaPass) { server.send(403, "text/plain", "wrong password"); return; }
      if (server.hasArg("start")) msg = routineBegin(server.arg("start").toInt(), server.arg("test") == "1") ? "started" : "not started";
      else { routineFinish(); msg = "finishing"; }
    }
    RoutineStatus r = routineStatus();
    JsonDocument d;
    d["msg"] = msg; d["active"] = r.active; d["starting"] = r.starting; d["test"] = r.test; d["name"] = r.name;
    d["running_s"] = r.runningS; d["until_finished"] = r.untilFinished; d["problem"] = r.problem; d["items"] = r.items;
    String out; serializeJsonPretty(d, out);
    server.send(200, "application/json", out);
  }));
  proWebRoutes(server);                            // /routines editor page + /api/routines
#endif
  // 1 jammed (as the roll is now), 2 roll finished, 3 jammed part-way, 4 normal roll, 0 off. The dial only: no alarm, nothing sent.
  server.on("/api/preview-mat", HTTP_GET, A([] { uiPreviewMat = constrain((int)server.arg("s").toInt(), 0, 4); uiPreviewMatUntil = millis() + 60000; server.send(200, "text/plain", "ReefMat preview " + String(uiPreviewMat)); }));
  // 1 desired, 2 below, 3 above, 4 running out, 5 reservoir empty, 0 off. The dial only.
  server.on("/api/preview-ato", HTTP_GET, A([] { uiPreviewAto = constrain((int)server.arg("s").toInt(), 0, 5); uiPreviewAtoUntil = millis() + 60000; server.send(200, "text/plain", "ReefATO preview " + String(uiPreviewAto)); }));
  server.on("/api/preview-moonlight", HTTP_GET, A([] { uiPreviewMoonlight = server.arg("on") == "1"; server.send(200, "text/plain", uiPreviewMoonlight ? "moonlight preview on" : "moonlight preview off"); }));
  server.on("/api/raw", HTTP_GET, A(handleRaw));
  server.on("/graphs", HTTP_GET, A([] { server.send_P(200, "text/html", PAGE_GR); }));
  server.on("/api/history", HTTP_GET, A([] {
    int m = server.arg("m").toInt(), r = server.hasArg("r") ? server.arg("r").toInt() : 24;
    if (m < 0 || m >= HM_COUNT) m = 0;
    if (r != 24 && r != 168 && r != 720) r = 24;
    HistSeries hs = histSeries((HistMetric)m, r, r == 168 ? 672 : 0);   // 7 days: 15-minute points
    int dp = histDecimals((HistMetric)m) + 1;
    String o; o.reserve(hs.v.size() * 8 + 120);
    o = "{\"name\":\"" + String(histName((HistMetric)m)) + "\",\"unit\":\"" + histUnit((HistMetric)m) + "\",\"dec\":" + histDecimals((HistMetric)m) +
        ",\"step\":" + hs.stepS + ",\"end\":" + hs.endUnix + ",\"v\":[";
    for (size_t i = 0; i < hs.v.size(); i++) { if (i) o += ','; o += isnan(hs.v[i]) ? String("null") : String(hs.v[i], dp); }
    o += "]}";
    server.send(200, "application/json", o);
  }));
  server.on("/api/daily", HTTP_GET, A([] {
    static ReefState& snap = *psNew<ReefState>(); reefStateCopyInto(snap);
    auto arr = [](const HistSeries& h, int dp) { String o = "["; for (size_t i = 0; i < h.v.size(); i++) { if (i) o += ','; o += isnan(h.v[i]) ? String("null") : String(h.v[i], dp); } return o + "]"; };
    HistSeries a = histDaily(0, 30);
    String o = "{\"end\":" + String(a.endUnix) + ",\"ato\":" + arr(a, 0) + ",\"heads\":[";
    bool first = true;
    for (int k = 0; k < 2; k++) {
      const DoseState& ds = k ? snap.dose2 : snap.dose;
      if (!ds.configured) continue;
      for (int h = 0; h < 4; h++) {
        if (!ds.heads[h].present) continue;
        String nm = ds.heads[h].name.length() ? ds.heads[h].name : "Head " + String(h + 1);
        if (k) nm = "D2 " + nm;
        o += String(first ? "" : ",") + "{\"name\":\"" + nm + "\",\"v\":" + arr(histDaily(1 + k * 4 + h, 30), 1) + "}"; first = false;
      }
    }
    server.send(200, "application/json", o + "]}");
  }));
  server.on("/events", HTTP_GET, A([] { server.send_P(200, "text/html", PAGE_EV); }));
  server.on("/api/events", HTTP_GET, A([] {
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "application/json", "");
    evStream([](const String& part) { server.sendContent(part); });
    server.sendContent("");
  }));
  server.on("/api/scan", HTTP_GET, A(handleScanGet));
  server.on("/api/scan", HTTP_POST, A([] { reefScanStart(); server.send(202, "text/plain", "started"); }));
  server.on("/api/reboot", HTTP_POST, A([] { g_powerAvg.save(); g_probeAvg.save(); server.send(200, "text/plain", "rebooting"); delay(300); ESP.restart(); }));
  server.on("/api/save-averages", HTTP_POST, A([] { g_powerAvg.save(); g_probeAvg.save(); server.send(200, "text/plain", "saved"); }));
  server.onNotFound([] {   // captive-portal style: send everything to the settings page
    server.sendHeader("Location", "/", true); server.send(302, "text/plain", "");
  });
  server.begin();
}

void webLoop() { server.handleClient(); }
