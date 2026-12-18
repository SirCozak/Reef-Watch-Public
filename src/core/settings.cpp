#include "settings.h"
#include "eventlog.h"
#include "history.h"
#include "avg24.h"
#include <WiFi.h>
#include "config.h"
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

Settings g_settings;
static Preferences prefs;
static SemaphoreHandle_t s_lock = nullptr;   // created in settingsLoad() before any task starts

void settingsLock()   { xSemaphoreTakeRecursive(s_lock, portMAX_DELAY); }
void settingsUnlock() { xSemaphoreGiveRecursive(s_lock); }

String settingsGetTempOrder() {
  settingsLock(); String o = g_settings.tempOrder; settingsUnlock(); return o;
}

DeviceIps settingsGetIps() {
  settingsLock();
  const Settings& s = g_settings;
  DeviceIps ips{s.ipControl, s.ipAto, s.ipDose, s.ipMat, s.ipRun, s.ipPower, s.ipLed1, s.ipLed2, s.ipWave1, s.ipWave2, s.ipDose2, s.ipFeeder};
  settingsUnlock();
  return ips;
}

void settingsLoad() {
  if (!s_lock) s_lock = xSemaphoreCreateRecursiveMutex();
  prefs.begin("reef", true);
  Settings& s = g_settings;
  s.wifiSsid  = prefs.getString("ssid", DEFAULT_WIFI_SSID);
  s.wifiPass  = prefs.getString("pass", DEFAULT_WIFI_PASS);
  s.wifiSsid2 = prefs.getString("ssid2", "");
  s.wifiPass2 = prefs.getString("pass2", "");
  s.vpnOn     = prefs.getBool("vpnOn", false);
  s.vpnConf   = prefs.getString("vpnConf", "");
  s.vpnPort   = prefs.getInt("vpnPort", 0);
  s.ipControl = prefs.getString("ipCtl", DEFAULT_IP_CONTROL);
  s.ipAto     = prefs.getString("ipAto", DEFAULT_IP_ATO);
  s.ipDose    = prefs.getString("ipDose", DEFAULT_IP_DOSE);
  s.ipMat     = prefs.getString("ipMat", DEFAULT_IP_MAT);
  s.ipRun     = prefs.getString("ipRun", DEFAULT_IP_RUN);
  s.ipPower   = prefs.getString("ipPwr", DEFAULT_IP_POWER);
  s.ipLed1    = prefs.getString("ipLed1", DEFAULT_IP_LED1);
  s.ipLed2    = prefs.getString("ipLed2", DEFAULT_IP_LED2);
  s.ipWave1   = prefs.getString("ipWav1", DEFAULT_IP_WAVE1);
  s.ipWave2   = prefs.getString("ipWav2", DEFAULT_IP_WAVE2);
  s.tempMin = prefs.getFloat("tMin", s.tempMin);  s.tempMax = prefs.getFloat("tMax", s.tempMax);
  s.phMin   = prefs.getFloat("phMin", s.phMin);   s.phMax   = prefs.getFloat("phMax", s.phMax);
  s.salMin  = prefs.getFloat("sMin", s.salMin);   s.salMax  = prefs.getFloat("sMax", s.salMax);
  s.orpMin  = prefs.getFloat("oMin", s.orpMin);   s.orpMax  = prefs.getFloat("oMax", s.orpMax);
  s.salSG   = prefs.getBool("salSG", s.salSG);
  s.tempNLo = prefs.getFloat("tNL", NAN); s.tempNHi = prefs.getFloat("tNH", NAN); s.phNLo = prefs.getFloat("phNL", NAN); s.phNHi = prefs.getFloat("phNH", NAN);
  s.salNLo  = prefs.getFloat("sNL", NAN); s.salNHi  = prefs.getFloat("sNH", NAN); s.orpNLo = prefs.getFloat("oNL", NAN); s.orpNHi = prefs.getFloat("oNH", NAN);
  s.useDeviceRanges = prefs.getBool("devRng", s.useDeviceRanges);
  s.calDays = prefs.getInt("calDays2", s.calDays);   // new key: default changed 90 -> 30
  s.calPh  = prefs.getULong("calPh", 0);
  s.calSal = prefs.getULong("calSal", 0);
  s.calOrp = prefs.getULong("calOrp", 0);
  s.atoReservoirMl = prefs.getInt("atoRes", s.atoReservoirMl);
  s.atoWarnDays    = prefs.getInt("atoWarn", s.atoWarnDays);
  s.doseWarnDays   = prefs.getInt("doseWarn", s.doseWarnDays);
  s.matWarnDays    = prefs.getInt("matWarn", s.matWarnDays);
  s.matRollM       = prefs.getFloat("matRoll", s.matRollM);
  s.matRealM       = prefs.getFloat("matReal", NAN);
  s.matEndM        = prefs.getFloat("matEnd", NAN);
  s.autoRotate      = prefs.getBool("rot", s.autoRotate);
  s.autoRestore     = prefs.getBool("aRst", s.autoRestore);
  s.updateCheck     = prefs.getBool("updChk", s.updateCheck);
#ifdef REEF_PRO
  #define ROT_KEY "rotSp"     // Pro: own key, default 20 s per screen
#else
  #define ROT_KEY "rotS"
#endif
  s.rotateSec       = prefs.getUChar(ROT_KEY, s.rotateSec);
  s.brightness      = prefs.getUChar("bri", s.brightness);
  s.nightBrightness = prefs.getUChar("nbri", s.nightBrightness);
  s.nightStart      = prefs.getChar("nStart", s.nightStart);
  s.nightEnd        = prefs.getChar("nEnd", s.nightEnd);
  s.nightSun        = prefs.getBool("nSun", s.nightSun);
  s.nightShade      = prefs.getUChar("nShade", s.nightShade);
  s.screenOffMin    = prefs.getShort("scrOff", s.screenOffMin);
  s.screenOnMin     = prefs.getShort("scrOn", s.screenOnMin);
  s.nightSunOffset  = prefs.getShort("nSunOff", s.nightSunOffset);
  s.lat             = prefs.getFloat("lat", s.lat);
  s.lon             = prefs.getFloat("lon", s.lon);
  s.otaPass         = prefs.getString("otaPass", s.otaPass);
  s.webPass         = prefs.getString("webPass", "");
  s.tempOrder       = prefs.getString("tempOrd", s.tempOrder);
  if (prefs.isKey("pages2")) s.pagesMask = prefs.getUShort("pages2", s.pagesMask);
  else if (prefs.isKey("pages")) {                 // v1.9.5/6 layout had no Dosing 2 page: shift later pages up one
    uint16_t o = prefs.getUShort("pages", 0x1FFF);
    s.pagesMask = (o & 0x7F) | ((o & ~0x7F) << 1);
  }
  // (until 2.0.49 / 1.0.71 the old "pages" key was read again on every start once "pgFeed" existed, which
  //  unticked Dosing 2 and Feeder after each restart on units that came from 1.9.x; the key is dropped at the next save)
  if (!prefs.isKey("pgFeed")) s.pagesMask |= 1u << 14;   // Feeder page (2.0.36 / 1.0.41): ticked until the owner unticks it
  s.ipDose2    = prefs.getString("ipDose2", "");
  s.ipFeeder   = prefs.getString("ipFeed", "");
  s.doseRedSea = prefs.getBool("doseRS", true);
  for (int i = 0; i < 8; i++) {
    char k[8]; snprintf(k, sizeof k, "dl%d", i); s.doseLabel[i] = prefs.getString(k, "");
    snprintf(k, sizeof k, "dc%d", i);              s.doseColor[i] = prefs.getUInt(k, s.doseColor[i]);
    snprintf(k, sizeof k, "db%d", i);              s.doseBottleMl[i] = prefs.getInt(k, s.doseBottleMl[i]);
  }
  prefs.end();
}

void settingsSave() {
  prefs.begin("reef", false);
  const Settings& s = g_settings;
  prefs.putString("ssid", s.wifiSsid);   prefs.putString("pass", s.wifiPass);
  prefs.putString("ssid2", s.wifiSsid2); prefs.putString("pass2", s.wifiPass2);
  prefs.putBool("vpnOn", s.vpnOn);       prefs.putString("vpnConf", s.vpnConf);
  prefs.putInt("vpnPort", s.vpnPort);
  prefs.putString("ipCtl", s.ipControl); prefs.putString("ipAto", s.ipAto);
  prefs.putString("ipDose", s.ipDose);   prefs.putString("ipMat", s.ipMat);
  prefs.putString("ipRun", s.ipRun);     prefs.putString("ipPwr", s.ipPower);
  prefs.putString("ipLed1", s.ipLed1);   prefs.putString("ipLed2", s.ipLed2);
  prefs.putString("ipWav1", s.ipWave1);  prefs.putString("ipWav2", s.ipWave2);
  prefs.putFloat("tMin", s.tempMin);  prefs.putFloat("tMax", s.tempMax);
  prefs.putFloat("phMin", s.phMin);   prefs.putFloat("phMax", s.phMax);
  prefs.putFloat("sMin", s.salMin);   prefs.putFloat("sMax", s.salMax);
  prefs.putFloat("oMin", s.orpMin);   prefs.putFloat("oMax", s.orpMax);
  prefs.putBool("salSG", s.salSG);
  prefs.putFloat("tNL", s.tempNLo); prefs.putFloat("tNH", s.tempNHi); prefs.putFloat("phNL", s.phNLo); prefs.putFloat("phNH", s.phNHi);
  prefs.putFloat("sNL", s.salNLo);  prefs.putFloat("sNH", s.salNHi);  prefs.putFloat("oNL", s.orpNLo); prefs.putFloat("oNH", s.orpNHi);
  prefs.putBool("devRng", s.useDeviceRanges);
  prefs.putInt("calDays2", s.calDays);
  prefs.putULong("calPh", s.calPh); prefs.putULong("calSal", s.calSal); prefs.putULong("calOrp", s.calOrp);
  prefs.putInt("atoRes", s.atoReservoirMl); prefs.putInt("atoWarn", s.atoWarnDays);
  prefs.putInt("doseWarn", s.doseWarnDays); prefs.putInt("matWarn", s.matWarnDays); prefs.putFloat("matRoll", s.matRollM); prefs.putFloat("matReal", s.matRealM); prefs.putFloat("matEnd", s.matEndM);
  prefs.putBool("aRst", s.autoRestore); prefs.putBool("updChk", s.updateCheck); prefs.putBool("rot", s.autoRotate); prefs.putUChar(ROT_KEY, s.rotateSec);
  prefs.putUChar("bri", s.brightness);  prefs.putUChar("nbri", s.nightBrightness);
  prefs.putChar("nStart", s.nightStart); prefs.putChar("nEnd", s.nightEnd);
  prefs.putShort("scrOff", s.screenOffMin); prefs.putShort("scrOn", s.screenOnMin);
  prefs.putBool("nSun", s.nightSun); prefs.putUChar("nShade", s.nightShade); prefs.putShort("nSunOff", s.nightSunOffset); prefs.putFloat("lat", s.lat); prefs.putFloat("lon", s.lon);
  prefs.putString("otaPass", s.otaPass); prefs.putString("webPass", s.webPass); prefs.putString("tempOrd", s.tempOrder); prefs.putUShort("pages2", s.pagesMask); prefs.putBool("pgFeed", true); if (prefs.isKey("pages")) prefs.remove("pages");
  prefs.putString("ipDose2", s.ipDose2); prefs.putBool("doseRS", s.doseRedSea); prefs.putString("ipFeed", s.ipFeeder);
  for (int i = 0; i < 8; i++) {
    char k[8]; snprintf(k, sizeof k, "dl%d", i); prefs.putString(k, s.doseLabel[i]);
    snprintf(k, sizeof k, "dc%d", i);              prefs.putUInt(k, s.doseColor[i]);
    snprintf(k, sizeof k, "db%d", i);              prefs.putInt(k, s.doseBottleMl[i]);
  }
  prefs.end();
}

void settingsMarkCalibrated(const String& t, uint32_t when) {
  settingsLock();
  if (t == "ph")       g_settings.calPh  = when;
  else if (t == "ec")  g_settings.calSal = when;
  else if (t == "orp") g_settings.calOrp = when;
  settingsSave();
  settingsUnlock();
}

void settingsResetOtaPassword() {
  settingsLock();
  g_settings.otaPass = OTA_PASSWORD;
  g_settings.webPass = "";                            // the reset also removes the settings-page password
  settingsSave();
  settingsUnlock();
}

void settingsFactoryReset() {
  settingsLock();
  prefs.begin("reef", false); prefs.clear(); prefs.end();     // Wi-Fi, device IPs, ranges, calibration, pages, password
  g_settings = Settings();
  settingsUnlock();
  g_powerAvg.reset(); g_probeAvg.reset();                     // 24 h averages
  evClear();                                                  // event log
  histClear();                                                // trend graphs
  WiFi.disconnect(true, true);                                // also forget any Wi-Fi the radio stored itself
  delay(300);
  ESP.restart();
}
