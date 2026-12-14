#pragma once
#include <Arduino.h>
#include "config.h"

// Runtime settings, persisted in NVS flash (Preferences).
struct Settings {
  String wifiSsid, wifiPass;                   // home Wi-Fi (the Lite's VPN is only used away from it)
  String wifiSsid2, wifiPass2;                 // optional second network, e.g. work
  bool   vpnOn = false;                        // WireGuard VPN home when away from the home Wi-Fi
  String vpnConf;                              // the router's WireGuard client config (contains the private key)
  int    vpnPort = 0;                          // router's WireGuard port; 0 = the port in the config's Endpoint
  String ipControl, ipAto, ipDose, ipMat;
  String ipRun, ipPower, ipLed1, ipLed2, ipWave1, ipWave2;
  String ipDose2;                              // optional second ReefDose (blank = none)
  String ipFeeder;                             // optional EHEIM autofeeder+ (Pro; blank = none)
  // Dosing page colours: Red Sea bottle colours from the supplement names, or the owner's own per head
  bool     doseRedSea = true;
  String   doseLabel[8];                       // optional short label per head (ReefDose 1 heads 1-4, ReefDose 2 heads 1-4)
  int      doseBottleMl[8] = {2000, 2000, 1000, 1000, 1000, 1000, 1000, 1000};   // full container per head (ml): Red Sea 4-part Large: 2 L / 2 L (Part 2 comes as two 2 L bottles, used one at a time) / 1 L / 1 L
  uint32_t doseColor[8] = {0xFF9F43, 0x54A0FF, 0xA3E635, 0xC084FC, 0xF472B6, 0xFACC15, 0x22D3EE, 0xFB7185};

  // Alarm ranges (outside = alarm, within 10 % of the edge = warning)
  float tempMin = 24.5f, tempMax = 26.5f;      // °C
  float phMin   = 7.8f,  phMax   = 8.4f;
  float salMin  = 33.5f, salMax  = 35.5f;      // ppt (always stored as ppt)
  bool  useDeviceRanges = true;                // use the alarm ranges set in the ReefBeat app (ReefControl)
  bool  salSG   = true;                        // show salinity as specific gravity (SG) instead of ppt
  float orpMin  = 200.f, orpMax  = 450.f;      // mV
  // the min/max above are the critical (alarm) limits; these are the normal range inside them (NAN = the outer 10 %
  // of min..max is the warning band, as before 2.0.23 / 1.0.22). Salinity in ppt.
  float tempNLo = NAN, tempNHi = NAN, phNLo = NAN, phNHi = NAN, salNLo = NAN, salNHi = NAN, orpNLo = NAN, orpNHi = NAN;

  int calDays        = 30;     // probe calibration interval (days, ReefBeat uses 30); info only, never an alert
  // Last calibration (unix time), kept on the board: the ReefControl doesn't report it locally.
  // Set automatically when the board sees a calibration run, or by hand on the settings page.
  uint32_t calPh = 0, calSal = 0, calOrp = 0;
  int atoReservoirMl = 0;      // ReefATO+ reservoir size (ml); Pro: "Reservoir refilled" resets the ATO to this (0 = not set)
  int atoWarnDays    = 3;      // warn when ATO reservoir < N days
  int doseWarnDays   = 7;      // warn when any dosing container < N days
  int matWarnDays    = 5;      // warn when fleece roll < N days
  float matRealM     = NAN;
  float matEndM      = NAN;    // the roll stopped at its end (ran out, or jammed near the end) after this much; recorded when a new roll is fitted    // what your last roll actually gave (m), measured when the ReefMat reported it ran out
  float matRollM     = 35.f;   // length of a new ReefMat roll (m): ReefMat 1200 = 35 m; the dial ring is roll left / this

  bool    autoRotate = true;   // cycle through pages when nobody is touching the screen
  bool    updateCheck = true;  // look for new firmware on GitHub once a day (nothing installs by itself)
  bool    autoRestore = true;  // Pro: switch devices back on when they turn themselves off just after a network drop
#ifdef REEF_PRO
  uint8_t rotateSec  = 20;     // seconds per dial screen
#else
  uint8_t rotateSec  = 10;     // seconds per page
#endif
  uint8_t brightness = 200;    // 0-255
  uint8_t nightBrightness = 15;
  int8_t  nightStart = 22;     // hour; -1 disables night dimming
  int8_t  nightEnd   = 7;
  int16_t screenOffMin = -1, screenOnMin = -1;   // screen off between these times (minutes past midnight); -1 = never
  uint8_t nightShade = 0;      // Pro: night shade over the picture, % (0 = off)
  bool    nightSun   = false;  // dim from sunset to sunrise (follows the time of year) instead of fixed hours
  int16_t nightSunOffset = 0;  // minutes after sunset to dim (and before sunrise to brighten); may be negative
  float   lat = NAN, lon = NAN;   // for sunset/sunrise: none until the owner enters them (no built-in location)
  String  otaPass    = OTA_PASSWORD;   // firmware-update password (changeable on the settings page)
  String  webPass;                     // settings-page password (empty = no password); user name "reefwatch"
  String  tempOrder  = "ph,ec,ato,power";   // temperature sources in order of preference
  uint16_t pagesMask = 0x7F7F;         // bit per page (UiPage order); Home and System always shown; Dosing 2 off; Feeder on
};

extern Settings g_settings;

// Thread-safe snapshot of the device IPs (poller runs on the other core).
struct DeviceIps { String control, ato, dose, mat, run, power, led1, led2, wave1, wave2, dose2, feeder; };
DeviceIps settingsGetIps();
String    settingsGetTempOrder();
void settingsLock();
void settingsUnlock();

void settingsLoad();
// Record "calibrated now" for a probe type ("ph", "ec", "orp"); thread-safe, saves to flash.
void settingsMarkCalibrated(const String& probeType, uint32_t unixTime);
void settingsSave();
// Reset options from the display (System page, hold 10 s)
void settingsResetOtaPassword();          // back to the default update password, everything else kept
void settingsFactoryReset();              // erase all settings + averages, then restart into setup mode
