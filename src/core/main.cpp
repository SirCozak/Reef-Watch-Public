// ===========================================================================
//  Reef Watch – Red Sea ReefBeat monitor for the
//  Waveshare ESP32-S3-Touch-LCD-1.28 (240x240 round, GC9A01 + CST816S)
//
//  Everything runs on the board: it polls the Red Sea devices' local HTTP API
//  on your LAN, draws the UI with LVGL, and serves its own settings page.
//  No cloud services, no Home Assistant, no external server required.
// ===========================================================================
#ifdef REEF_PRO
#include "maint.h"
#endif
#include "psram.h"
#include <Arduino.h>
#include "esp_heap_caps.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include <lvgl.h>
#include "config.h"
#include "settings.h"
#include "display.h"
#include "ui.h"
#include "reef_client.h"
#include "reef_data.h"
#include "web.h"
#include <ArduinoOTA.h>
#include "avg24.h"
#include "safeboot.h"
#include "eventlog.h"
#include "history.h"
#include "vpn.h"
#include "suntimes.h"
#include "fw_update.h"
#ifdef REEF_PRO
#include "../pro/routines.h"
#endif
#if __has_include("test_override.h")
#include "test_override.h"   // test builds only (never committed)
#endif

static DNSServer dns;
static bool     apActive = false;
static uint32_t wifiStartMs = 0;
static bool     mdnsStarted = false;
static uint32_t rollbackNoticeUntil = 0;     // "Update failed" message stays up for 20 s after a roll-back

static void startAP() {
  if (apActive) return;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);
  dns.start(53, "*", WiFi.softAPIP());
  apActive = true;
  Serial.printf("[wifi] setup AP '%s' at %s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
}

static void stopAP() {
  if (!apActive) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apActive = false;
}

static uint32_t s_wifiLostSince = 0;         // when Wi-Fi was lost (0 = connected)
static int s_net = 0;                         // which saved network we are trying: 0 = home, 1 = second
static uint32_t s_netTryMs = 0;
static void beginNet() {
#ifdef WIFI_HOME_OVERRIDE
  String fake = WIFI_HOME_OVERRIDE;                         // test build: pretend home Wi-Fi is this (saved settings untouched)
  const String& ssid = s_net ? g_settings.wifiSsid2 : fake;
#ifdef WIFI_PASS_OVERRIDE
  String fakePass = WIFI_PASS_OVERRIDE;
  const String& pass = s_net ? g_settings.wifiPass2 : fakePass;
#else
  const String& pass = s_net ? g_settings.wifiPass2 : g_settings.wifiPass;
#endif
#else
  const String& ssid = s_net ? g_settings.wifiSsid2 : g_settings.wifiSsid;
  const String& pass = s_net ? g_settings.wifiPass2 : g_settings.wifiPass;
#endif
  // scan every channel and join the strongest access point for this network (not just the first one heard,
  // which with a mesh node can be a weak one outside)
  // (kept to the default scan for now: with AiMesh "binding" the strongest access point may refuse us)
  if (ssid.length()) { WiFi.begin(ssid.c_str(), pass.c_str()); Serial.printf("[wifi] connecting to '%s'\n", ssid.c_str()); }
  s_netTryMs = millis();
}
static void startSTA() {
  WiFi.mode(apActive ? WIFI_AP_STA : WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setSleep(false);                       // snappier HTTP + web page
  s_net = 0;
  beginNet();
  wifiStartMs = millis();
}

// Every 5 minutes, if the signal is weak, look (in the background) for a much stronger access point with the
// same network name - e.g. back to the main router after a reboot pushed us onto an outdoor mesh node.
static void roamTick() {
  static uint32_t lastCheck = 0; static bool scanning = false;
  if (!scanning) {
    if (millis() - lastCheck < 300000UL || WiFi.RSSI() > -67) return;
    lastCheck = millis();
    if (WiFi.scanNetworks(true, false, false, 300) == WIFI_SCAN_FAILED) return;   // async: the screen keeps running
    scanning = true; return;
  }
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return;
  scanning = false;
  if (n <= 0) { WiFi.scanDelete(); return; }
  String ssid = WiFi.SSID(), cur = WiFi.BSSIDstr(); int now = WiFi.RSSI(), best = -1, bestRssi = now;
  for (int i = 0; i < n; i++) if (WiFi.SSID(i) == ssid && WiFi.BSSIDstr(i) != cur && WiFi.RSSI(i) > bestRssi + 10) { best = i; bestRssi = WiFi.RSSI(i); }
  if (best >= 0) {
    uint8_t bssid[6]; memcpy(bssid, WiFi.BSSID(best), 6); int ch = WiFi.channel(best);
    const String& pass = ssid == g_settings.wifiSsid2 ? g_settings.wifiPass2 : g_settings.wifiPass;
    evLog(EV_SYSTEM, "Wi-Fi", "moved to a stronger access point (" + String(now) + " -> " + String(bestRssi) + " dBm)");
    WiFi.scanDelete();
    WiFi.begin(ssid.c_str(), pass.c_str(), ch, bssid);
    return;
  }
  WiFi.scanDelete();
}

static void wifiTick() {
  if (webWifiChanged()) { WiFi.disconnect(); delay(100); startSTA(); }

  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected) {
    if (!mdnsStarted) {
      MDNS.begin(HOSTNAME);
      MDNS.addService("http", "tcp", 80);
      configTzTime(TZ_INFO, NTP_SERVER);
      mdnsStarted = true;
      // ---- over-the-air updates from PlatformIO (pio run -e ota -t upload) ----
      ArduinoOTA.setHostname(HOSTNAME);
      ArduinoOTA.setPassword(g_settings.otaPass.c_str());
      ArduinoOTA.onStart([] {
        g_powerAvg.save(); g_probeAvg.save();          // keep the averages
        uiShowSetup(true, "Updating firmware", "0 %", "do not unplug");
        lv_timer_handler();
      });
      ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
        static int last = -1; int pct = total ? done * 100 / total : 0;
        if (pct != last) { last = pct; uiShowSetup(true, "Updating firmware", String(pct) + " %", "do not unplug"); lv_timer_handler(); }
      });
      ArduinoOTA.onError([](ota_error_t e) { uiShowSetup(true, "Update failed", "error " + String((int)e), "still running old version"); lv_timer_handler(); });
      ArduinoOTA.begin();
      log_w("[wifi] joined %s via %s ch %d rssi %d", WiFi.SSID().c_str(), WiFi.BSSIDstr().c_str(), WiFi.channel(), WiFi.RSSI());
      Serial.printf("[wifi] connected, IP %s  ->  http://%s.local/\n",
                    WiFi.localIP().toString().c_str(), HOSTNAME);
    }
    if (apActive && millis() - wifiStartMs > 5000) stopAP();
    { static String lastB; String b = WiFi.BSSIDstr(); if (b != lastB) { log_w("[wifi] on %s ch %d rssi %d", b.c_str(), WiFi.channel(), WiFi.RSSI()); lastB = b; } }
    s_wifiLostSince = 0;
    { static uint32_t lastR = 0; if (millis() - lastR > 30000) { lastR = millis(); Serial.printf("[wifi] rssi %d dBm ch %d %s\n", WiFi.RSSI(), WiFi.channel(), WiFi.BSSIDstr().c_str()); } }
    vpnTick();                                  // tunnel home when on the second (away) network
    roamTick();                                 // move to a much stronger access point of the same network
    if (!webUpdating() && !fwInstalling() && millis() > rollbackNoticeUntil) uiShowSetup(false, "", "", "");   // not mid-update: that pop-up stays (and the Pro stays dark)
    return;
  }

  vpnTick();                                    // drops the tunnel when Wi-Fi is lost
  // Last resort: Wi-Fi gone for 10 minutes even though it is set up (not in the setup screen by choice) -
  // restart, which is what a power cycle does. Routines and waiting manual doses carry on after a restart.
  { if (!s_wifiLostSince) s_wifiLostSince = millis();
    uint32_t lostSince = s_wifiLostSince;
    if (g_settings.wifiSsid.length() && millis() - lostSince > 600000UL && !webUpdating() && WiFi.softAPgetStationNum() == 0) {
      evLog(EV_SYSTEM, "Wi-Fi", "no Wi-Fi for 10 minutes - restarting"); evLoop();
      delay(200); ESP.restart();
    } }
  // Not connected: open the setup AP straight away if there are no credentials,
  // or after 45 s (75 s with two networks) of failed attempts so the user can fix them.
  bool two = g_settings.wifiSsid2.length() > 0;
  if (g_settings.wifiSsid.isEmpty() || millis() - wifiStartMs > (two ? 75000UL : 45000UL)) startAP();
  if (two && millis() - s_netTryMs > 15000) {   // two networks: try each in turn, 15 s each
    s_net = !s_net; WiFi.disconnect(); delay(50); beginNet();
  } else if (!two && g_settings.wifiSsid.length() && millis() - wifiStartMs > 30000 && millis() - s_netTryMs > 30000) {
    WiFi.disconnect(); delay(50); beginNet();   // fresh scan: joins the strongest access point, not the last one
  }
  if (apActive) {
    uiShowSetup(true,
                String("Join Wi-Fi\n") + AP_SSID,
                String("password: ") + AP_PASS,
                "then open\n" + WiFi.softAPIP().toString());
  }
}

static bool s_alertWake = false;   // an alert that stops the page rotation (needs you) keeps the screen on
static void brightnessTick() {
  static int last = -1;
  const Settings& s = g_settings;
  int level = s.brightness;
  struct tm t;
  bool asleep = false;
  if (s.screenOffMin >= 0 && s.screenOnMin >= 0 && s.screenOffMin != s.screenOnMin && getLocalTime(&t, 0)) {
    int m = t.tm_hour * 60 + t.tm_min;                  // screen off between the two times; a touch wakes it for 15 min
    bool offTime = s.screenOffMin > s.screenOnMin ? (m >= s.screenOffMin || m < s.screenOnMin)
                                                  : (m >= s.screenOffMin && m < s.screenOnMin);
    asleep = offTime && !s_alertWake && millis() - displayLastTouchMs() > SCREEN_WAKE_MS;
  }
  displaySetAsleep(asleep);
  if (asleep) { if (last != 0) { displaySetBrightness(0); last = 0; } return; }
  bool dimNow = false;
  if (s.nightSun && !isnan(s.lat) && !isnan(s.lon) && getLocalTime(&t, 0)) {             // sunset to sunrise, worked out for today's date
    static int day = -1, rise = 0, set = 0; static bool ok = false;
    if (t.tm_yday != day) { day = t.tm_yday; ok = sunTimes(time(nullptr), s.lat, s.lon, rise, set); }
    if (ok) {
      int m = t.tm_hour * 60 + t.tm_min, dimAt = (set + s.nightSunOffset + 1440) % 1440, upAt = (rise - s.nightSunOffset + 1440) % 1440;
      bool night = dimAt > upAt ? (m >= dimAt || m < upAt) : (m >= dimAt && m < upAt);
      if (night && millis() - displayLastTouchMs() > UI_WAKE_MS) dimNow = true;
    }
  } else if (s.nightStart >= 0 && getLocalTime(&t, 0)) {
    int h = t.tm_hour;
    bool night = s.nightStart > s.nightEnd ? (h >= s.nightStart || h < s.nightEnd)
                                           : (h >= s.nightStart && h < s.nightEnd);
    if (night && millis() - displayLastTouchMs() > UI_WAKE_MS) dimNow = true;
  }
#ifdef REEF_PRO
  // the Pro's backlight can't dim: at night a dark shade over the picture does it instead (0 % = off)
  displaySetShade(dimNow ? s.nightShade : 0);
#else
  if (dimNow) level = s.nightBrightness;
#endif
  if (level != last) { displaySetBrightness(level); last = level; }
}

// "Connected but deaf": Wi-Fi reports connected, yet no Red Sea device has answered for 2 minutes (the
// router can see us but nothing gets through). Rejoin Wi-Fi; if still nothing 3 minutes later, restart.
static void deafTick(const ReefState& s) {
  static uint32_t rejoinedMs = 0;
  const DeviceMeta* devs[] = { &s.control, &s.ato, &s.dose, &s.dose2, &s.mat, &s.run, &s.power,
                               &s.led[0], &s.led[1], &s.wave[0], &s.wave[1] };
  bool any = false; uint32_t newest = 0;
  for (const DeviceMeta* d : devs) if (d->configured) { any = true; if (d->lastOkMs > newest) newest = d->lastOkMs; }
  uint32_t now = millis();
  static uint32_t connectedSince = 0;
  if (WiFi.status() != WL_CONNECTED) { connectedSince = 0; return; }
  if (!connectedSince) connectedSince = now;
  if (!any || webUpdating() || now - connectedSince < 120000) return;
  uint32_t lastHeard = max(newest, connectedSince);
  if (now - lastHeard < 120000) { rejoinedMs = 0; return; }
  if (!rejoinedMs) {
    Serial.printf("[wifi] connected but no device has answered for 2 min (rssi %d) - rejoining\n", WiFi.RSSI());
    evLog(EV_SYSTEM, "Wi-Fi", "connected but nothing answering for 2 min - rejoining Wi-Fi", 0, true); evLoop();
    WiFi.disconnect(); delay(200); beginNet(); rejoinedMs = now; connectedSince = 0;
  } else if (now - rejoinedMs > 180000) {
    evLog(EV_SYSTEM, "Wi-Fi", "still nothing answering after rejoining - restarting", 0, true); evLoop();
    delay(200); ESP.restart();
  }
}

void setup() {
  // Keep fast internal memory for Wi-Fi and the system: any ordinary allocation of 32 bytes or more
  // (text, web pages, device replies, lists, log entries) goes to PSRAM. Drivers that need internal or
  // DMA memory ask for it explicitly and are unaffected.
  heap_caps_malloc_extmem_enable(32);
  Serial.begin(115200);
  delay(200);
  Serial.println("\n" PRODUCT_NAME " " FW_VERSION);
  safebootBegin();                     // goes back to the previous firmware if this one keeps failing to start

  settingsLoad();
#ifdef REEF_PRO
  maintBegin();                          // maintenance reminders (Pro)
#endif
#if defined(WIFI_HOME_OVERRIDE) && defined(WIFI_PASS_OVERRIDE)
  g_settings.wifiSsid = WIFI_HOME_OVERRIDE; g_settings.wifiPass = WIFI_PASS_OVERRIDE;   // test build: in RAM only, not saved
#endif
  displayInit();
  uiInit();
  if (safebootRolledBack()) {
    uiShowSetup(true, "Update failed", "back on the previous version", "the new firmware did not start");
    rollbackNoticeUntil = millis() + 20000;
  }
  lv_timer_handler();

  startSTA();
  webStart();
  evBegin();
#ifndef NO_HIST_TEST
  histBegin();
#endif
  reefClientStart();
}

void loop() {
  static uint32_t lastUi = 0, lastWifi = 0;
  lv_timer_handler();
  safebootLoop();
#ifdef SAFEBOOT_CRASH_TEST
  // Test build only: crash 8 s after every start, to prove the automatic roll-back works
  if (millis() > 8000) { Serial.println("[safeboot] crash test build - crashing now"); delay(50); abort(); }
#endif
  webLoop();
  evLoop();
  fwUpdateTick();                                          // daily update check; runs an install the owner started
  if (mdnsStarted) ArduinoOTA.handle();
  if (apActive) dns.processNextRequest();

  uint32_t now = millis();
  if (now - lastWifi > 1000) { lastWifi = now; wifiTick(); brightnessTick(); }
  if (now - lastUi > 1000) {
    lastUi = now;
    static ReefState& s = *psNew<ReefState>();                 // static: keeps this large struct off the stack
    reefStateCopyInto(s);
    static std::vector<Alert> alerts;
    Level lvl = evaluateAlerts(s, alerts);
    evWatch(s, alerts);                  // event log: what changed since last second
#ifdef REEF_PRO
    maintTick();                         // event log: a maintenance reminder has come due
#endif
    { std::vector<Alert> wake = alerts;   // screen-off period: alerts that stop the rotation turn the screen on
#ifdef REEF_PRO
      routinesFilterAlerts(wake);         // (not the ones a running routine causes on purpose)
#endif
      bool w = false; for (const Alert& a : wake) if (a.pause) w = true; s_alertWake = w; }
    deafTick(s);                         // connected but nothing answering: rejoin, then restart
    { static uint32_t lastMemWarn = 0;                    // fast memory watch: early warning long before Wi-Fi suffers
      uint32_t minK = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024;
      if (minK < MEM_WARN_KB && (!lastMemWarn || millis() - lastMemWarn > 3600000UL)) {
        lastMemWarn = millis();
        evLog(EV_ALERT, "Reef Watch", "fast memory low: " + String(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024) + " KB free (lowest " + String(minK) + " KB)", 0, true);
      } }
#ifdef HEAP_LOG_TEST
    { static uint32_t lastH = 0; if (millis() - lastH > 10000) { lastH = millis();
        log_e("HEAP internal free %u largest %u min %u | psram free %u | wifi %d rssi %d",
              heap_caps_get_free_size(MALLOC_CAP_INTERNAL), heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
              heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL), heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
              (int)WiFi.status(), WiFi.RSSI()); } }
#endif
#ifdef WIFI_SCAN_TEST
    { static uint32_t lastScan = 0;                                  // test build: list every network heard
      if (millis() - lastScan > 20000) {
        WiFi.setAutoReconnect(false); WiFi.disconnect(); delay(200);
        int n = WiFi.scanNetworks(false, true);
        log_e("SCAN %d networks:", n);
        for (int i = 0; i < n; i++) log_e("SCAN  %4d dBm ch %2d enc %d  %s", WiFi.RSSI(i), WiFi.channel(i), (int)WiFi.encryptionType(i), WiFi.SSID(i).c_str());
        WiFi.scanDelete(); lastScan = millis();
      }
    }
#endif
    histTick(s);                         // trend graphs
    histSaveIfDue();
    uiUpdate(s, lvl, alerts);
    uiAutoTick(s, lvl, alerts);          // auto-rotate / jump to whatever needs attention
  }
  delay(5);
}
