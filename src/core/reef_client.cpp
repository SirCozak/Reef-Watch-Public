// ---------------------------------------------------------------------------
// Red Sea ReefBeat LOCAL API client.
//
// Every ReefBeat device runs a small HTTP server on port 80 of your LAN
// (no authentication). The endpoints used here are the same ones used by the
// open-source Home Assistant integration "ha-reefbeat-component":
//
//   GET /device-info             model / name / firmware
//   GET /dashboard               live values (probes, levels, volumes ...)
//   GET /head/<n>/settings       ReefDose head config (supplement name)
//
// Nothing here talks to the internet; the cloud API is not used.
// ---------------------------------------------------------------------------
#include "psram.h"
#include "reef_client.h"
#include "reef_data.h"
#include "avg24.h"
#include "settings.h"
#include "config.h"
#include "eventlog.h"
#include "feeder.h"
#include <WiFi.h>
#include <time.h>
#include <HTTPClient.h>
#include <vector>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

static volatile bool s_pollNow = false;
static volatile uint32_t s_pollAt = 0;      // a one-off read of every device due at this millis()

// ---------------------------------------------------------------- helpers --
static float num(JsonVariantConst v) {
  if (v.isNull()) return NAN;
  if (v.is<float>() || v.is<int>() || v.is<long>() || v.is<double>()) return v.as<float>();
  if (v.is<const char*>()) {
    const char* s = v.as<const char*>();
    if (!s || !*s) return NAN;
    return atof(s);
  }
  if (v.is<bool>()) return v.as<bool>() ? 1.f : 0.f;
  return NAN;
}

// First numeric value among several candidate keys (firmware versions differ).
static float firstNum(JsonObjectConst o, std::initializer_list<const char*> keys) {
  for (const char* k : keys) {
    float f = num(o[k]);
    if (!isnan(f)) return f;
  }
  return NAN;
}

static String str(JsonVariantConst v) {
  if (v.isNull()) return String();
  if (v.is<const char*>()) return String(v.as<const char*>());
  String out; serializeJson(v, out); return out;
}

String reefHttpGet(const String& ip, const String& path, int& httpCode, uint32_t timeoutMs) {
  httpCode = -1;
  if (ip.isEmpty() || WiFi.status() != WL_CONNECTED) return String();
  WiFiClient client;
  HTTPClient http;
  http.setConnectTimeout(timeoutMs);
  http.setTimeout(timeoutMs);
  http.setReuse(false);
  if (!http.begin(client, "http://" + ip + path)) return String();
  httpCode = http.GET();
  String body = (httpCode == 200) ? http.getString() : String();
  http.end();
  return body;
}

static bool getJson(const String& ip, const char* path, JsonDocument& doc, String& err) {
  int code;
  String body = reefHttpGet(ip, path, code, HTTP_TIMEOUT_MS);
  if (code != 200) { err = String(path) + (code < 0 ? " no reply" : " HTTP " + String(code)); return false; }
  DeserializationError e = deserializeJson(doc, body);
  if (e) { err = String(path) + " JSON " + e.c_str(); return false; }
  return true;
}

static String modelFromInfo(JsonDocument& info) {
  for (const char* k : {"hw_model", "model", "hwModel", "type"}) {
    if (info[k].is<const char*>()) return info[k].as<String>();
  }
  return String();
}


// ----------------------------------------------------------- ReefControl --
static ProbeRange rangeFrom(JsonVariantConst a) {
  ProbeRange r;
  if (a.is<JsonArrayConst>() && a.size() >= 4) {
    r.amin = num(a[0]); r.dmin = num(a[1]); r.dmax = num(a[2]); r.amax = num(a[3]);
  }
  return r;
}

// Verified on RSCONTROLPRO: /probe/config -> [{type,uid,ranges[4],unit?,temp:{ranges[4]}}]
static void loadProbeRanges(const String& ip) {
  JsonDocument cfgDoc; String err;
  if (!getJson(ip, "/probe/config", cfgDoc, err)) return;
  struct R { ProbeRange t, ph, sal, orp; bool salSg; } r{};
  r.salSg = true;
  for (JsonObjectConst p : cfgDoc.as<JsonArrayConst>()) {
    String type = p["type"] | "";
    if (type == "ph")  { r.ph = rangeFrom(p["ranges"]); if (!r.t.valid()) r.t = rangeFrom(p["temp"]["ranges"]); }
    else if (type == "ec")  { r.sal = rangeFrom(p["ranges"]); r.salSg = String(p["unit"] | "sg") == "sg";
                              if (!r.t.valid()) r.t = rangeFrom(p["temp"]["ranges"]); }
    else if (type == "orp") { r.orp = rangeFrom(p["ranges"]); }
    else if (type == "temperature") { r.t = rangeFrom(p["ranges"]); }   // a dedicated temp probe wins
  }
  reefStateUpdate([](ReefState& s, void* p) {
    R& x = *(R*)p; ControlState& c = s.control;
    c.devTemp = x.t; c.devPh = x.ph; c.devSal = x.sal; c.devOrp = x.orp; c.devSalIsSg = x.salSg;
    c.devRangesLoaded = true;
  }, &r);
}

// The ReefControl reports {"calibration_status":"unknown",...} when idle. When a calibration is
// run from the app the status changes; when it goes back to idle we record "calibrated now".
// (The exact in-progress wording isn't known yet, so anything other than idle counts.)
static void watchCalibration(const String& ip, const ReefState& snap) {
  static String lastStatus[3];
  const ProbeReading* probes[3] = {&snap.control.ph, &snap.control.sal, &snap.control.orp};
  for (int i = 0; i < 3; i++) {
    const ProbeReading& p = *probes[i];
    if (!p.present || p.disabled || p.uid.isEmpty()) continue;
    JsonDocument d; String err;
    String path = "/probe/calibration-status?type=" + p.type + "&uid=" + p.uid;
    if (!getJson(ip, path.c_str(), d, err)) continue;
    String st = d["calibration_status"] | "";
    bool idle = st.isEmpty() || st == "unknown" || st == "idle" || st == "none";
    bool done = st.indexOf("success") >= 0 || st.indexOf("done") >= 0 || st.indexOf("complete") >= 0;
    if (st != lastStatus[i]) Serial.printf("[cal] %s %s -> %s\n", p.type.c_str(), lastStatus[i].c_str(), st.c_str());
    bool wasBusy = lastStatus[i].length() && lastStatus[i] != "unknown" && lastStatus[i] != "idle" && lastStatus[i] != "none";
    time_t now = time(nullptr);
    if (now > 1700000000 && (done || (idle && wasBusy) )) {
      bool already = (p.type == "ph" && (uint32_t)now - g_settings.calPh < 3600) || (p.type == "ec" && (uint32_t)now - g_settings.calSal < 3600)
                  || (p.type == "orp" && (uint32_t)now - g_settings.calOrp < 3600);
      if (!already) { settingsMarkCalibrated(p.type, (uint32_t)now); Serial.printf("[cal] %s marked calibrated\n", p.type.c_str()); }
    }
    lastStatus[i] = st;
  }
}

// Rolling 24 h probe averages (temp, pH, ppt, SG, ORP), saved to flash every minute: see avg24.cpp
// Temperature: the first available source in the owner's order (default pH/Temp probe, Salinity/Temp probe,
// ATO sensor, then a probe plugged into the ReefControl Power). A source counts only if its device is set up and
// online, the probe isn't switched off or reporting an error, and the reading is plausible.
static bool plausibleTemp(float t) { return !isnan(t) && t > 5.0f && t < 40.0f; }
static String s_tempOrder = "ph,ec,ato,power";      // refreshed from settings by the poller task
static void resolveTemp(ReefState& s) {
  ControlState& c = s.control; const AtoState& a = s.ato; const PowerState& pw = s.power;
  String ord = s_tempOrder + ",";
  int start = 0, idx = 0; bool anyConfigured = c.configured || a.configured || pw.configured;
  while (true) {
    int comma = ord.indexOf(',', start); if (comma < 0) break;
    String k = ord.substring(start, comma); k.trim(); start = comma + 1;
    if (k.isEmpty()) continue;
    float v = NAN;
    if (k == "ph")         v = (c.online && c.tempPhOk) ? c.tempPh : NAN;
    else if (k == "ec")    v = (c.online && c.tempEcOk) ? c.tempEc : NAN;
    else if (k == "ato")   v = (a.configured && a.online && a.tempOk) ? a.tempC : NAN;
    else if (k == "power") v = (pw.configured && pw.online) ? pw.backupTempC : NAN;
    else continue;
    if (plausibleTemp(v)) {
      uint32_t cal = c.temp.calibrated;
      c.temp = ProbeReading(); c.temp.present = true; c.temp.type = "temperature"; c.temp.value = v; c.temp.calibrated = cal;
      c.tempSource = k; c.tempFromBackup = idx > 0; c.tempNone = false;
      return;
    }
    idx++;
  }
  c.temp = ProbeReading(); c.temp.present = anyConfigured; c.temp.type = "temperature"; c.temp.fault = anyConfigured;
  c.tempSource = ""; c.tempFromBackup = false; c.tempNone = anyConfigured;
}

static void probeAverages(ReefState& s) {
  ControlState& c = s.control;
  float v[5] = {c.temp.live() ? c.temp.value : NAN, c.ph.live() ? c.ph.value : NAN,
                c.sal.live() ? c.sal.value : NAN, c.sal.live() ? c.sg : NAN, c.orp.live() ? c.orp.value : NAN};
  // a probe switched off in the app: forget its average, so it starts fresh when it comes back
  if (c.temp.disabled) g_probeAvg.clearChannel(0);
  if (c.ph.disabled)   g_probeAvg.clearChannel(1);
  if (c.sal.disabled)  { g_probeAvg.clearChannel(2); g_probeAvg.clearChannel(3); }
  if (c.orp.disabled)  g_probeAvg.clearChannel(4);
  g_probeAvg.add(v);
  c.avgTemp = g_probeAvg.avg(0); c.avgPh = g_probeAvg.avg(1); c.avgSal = g_probeAvg.avg(2);
  c.avgSg = g_probeAvg.avg(3);   c.avgOrp = g_probeAvg.avg(4); c.avgHours = g_probeAvg.hours();
}

static void pollControl() {
  static uint32_t n = 0;
  const String ip = settingsGetIps().control;
  JsonDocument doc; String err;
  bool ok = !ip.isEmpty() && getJson(ip, "/dashboard", doc, err);
  if (ok && (n++ % 10) == 0) loadProbeRanges(ip);          // app ranges: first poll, then every ~5 min
  if (ok) { static ReefState& snap = *psNew<ReefState>(); reefStateCopyInto(snap); watchCalibration(ip, snap); }

  struct Ctx { JsonDocument* doc; bool ok; String err; bool cfg; } ctx{&doc, ok, err, !ip.isEmpty()};
  reefStateUpdate([](ReefState& s, void* p) {
    Ctx& x = *(Ctx*)p; ControlState& c = s.control;
    c.configured = x.cfg;
    if (!x.ok) { c.online = false; c.error = x.err; return; }
    c.online = true; c.lastOkMs = millis(); c.error = "";
    c.temp = c.ph = c.orp = c.sal = ProbeReading();
    c.tempPh = c.tempEc = NAN; c.tempPhOk = c.tempEcOk = false;
    c.leakPresent = false; c.leak = false;
    JsonObjectConst root = x.doc->as<JsonObjectConst>();
    for (JsonObjectConst p : root["probes"].as<JsonArrayConst>()) {
      String type = p["type"] | "";
      ProbeReading r; r.present = true; r.status = str(p["status"]);
      { float cd = num(p["last_adjustment_date"]); r.calibrated = isnan(cd) ? 0 : (uint32_t)cd; }
      r.uid = str(p["uid"]); r.type = type;
      r.disabled = r.status == "disabled";
      { String lv = str(p["level"]); r.fault = !r.disabled && lv.indexOf("error") >= 0; }
      bool off = r.disabled || r.fault;          // no trustworthy reading
      // a probe's own temperature counts only if the probe is on and its temperature isn't in error
      auto probeTemp = [&](float& out, bool& ok) {
        String tl = str(p["temp_level"]);
        out = num(p["temp_value"]);
        ok = !r.disabled && tl.indexOf("error") < 0 && !isnan(out);
      };
      if (type == "temperature") { r.value = off ? NAN : num(p["value"]); c.tempPh = r.value; c.tempPhOk = !off; }
      else if (type == "ph")     { r.value = off ? NAN : num(p["value"]); c.ph = r;
                                   if (!c.tempPhOk) probeTemp(c.tempPh, c.tempPhOk); }
      else if (type == "orp")    { r.value = off ? NAN : num(p["value"]); c.orp = r; }
      else if (type == "ec")     { r.value = off ? NAN : firstNum(p, {"ppt", "salinity", "value"}); c.sal = r;
                                   c.sg = off ? NAN : num(p["sg"]); probeTemp(c.tempEc, c.tempEcOk); }
      else if (type == "leak")   { c.leakPresent = true; c.leak = c.leak || (p["detected"] | false)
                                   || (String(p["leak_status"] | "dry") != "dry"); }
    }
    if (!root["leak_detector"].isNull() && root["leak_detector"].is<JsonObjectConst>()) {
      JsonObjectConst ld = root["leak_detector"];
      if (!ld["detected"].isNull()) { c.leakPresent = true; c.leak = c.leak || ld["detected"].as<bool>(); }
    }
  }, &ctx);
  reefStateUpdate([](ReefState& st, void* q) { resolveTemp(st); if (*(bool*)q) probeAverages(st); }, &ok);
}

// --------------------------------------------------------------- ReefATO+ --
static void pollAto() {
  const String ip = settingsGetIps().ato;
  JsonDocument doc; String err;
  bool ok = !ip.isEmpty() && getJson(ip, "/dashboard", doc, err);
  struct Ctx { JsonDocument* doc; bool ok; String err; bool cfg; } ctx{&doc, ok, err, !ip.isEmpty()};
  reefStateUpdate([](ReefState& s, void* p) {
    Ctx& x = *(Ctx*)p; AtoState& a = s.ato;
    a.configured = x.cfg;
    if (!x.ok) { a.online = false; a.error = x.err; return; }
    a.online = true; a.lastOkMs = millis(); a.error = "";
    JsonObjectConst d = x.doc->as<JsonObjectConst>();
    a.waterLevel   = str(d["water_level"]);
    a.mode         = str(d["mode"]);
    a.tempC        = num(d["ato_sensor"]["current_read"]);
    { JsonObjectConst as = d["ato_sensor"];
      a.tempOk = (as["connected"] | true) && (as["is_temp_enabled"] | true) && !(as["is_sensor_error"] | false); }
    a.leakStatus   = (d["leak_sensor"]["connected"] | false) ? str(d["leak_sensor"]["status"]) : String();
    a.volumeLeftMl = num(d["volume_left"]);
    a.todayMl      = num(d["today_volume_usage"]);
    a.dailyAvgMl   = num(d["daily_volume_average"]);
    a.daysLeft     = num(d["days_till_empty"]);
    float f = num(d["today_fills"]); a.todayFills = isnan(f) ? -1 : (int)f;
  }, &ctx);
  reefStateUpdate([](ReefState& st, void*) { resolveTemp(st); }, nullptr);
}

// --------------------------------------------------------------- ReefDose --
static void loadDoseNames(const String& ip, int heads, int which) {
  struct N { String n[4]; float c[4]; int which; } names; names.which = which;
  for (int i = 0; i < 4; i++) names.c[i] = NAN;
  for (int h = 1; h <= heads && h <= 4; h++) {
    JsonDocument doc; String err;
    char path[32]; snprintf(path, sizeof path, "/head/%d/settings", h);
    if (!getJson(ip, path, doc, err)) continue;
    JsonObjectConst sup = doc["supplement"];
    for (const char* k : {"display_name", "short_name", "name"})
      if (sup[k].is<const char*>() && strlen(sup[k].as<const char*>())) { names.n[h - 1] = sup[k].as<String>(); break; }
    if (doc["container_volume"].is<float>()) names.c[h - 1] = doc["container_volume"].as<float>();
  }
  reefStateUpdate([](ReefState& s, void* p) {
    N* n = (N*)p; DoseState& d = n->which ? s.dose2 : s.dose;
    for (int i = 0; i < 4; i++) { if (n->n[i].length()) d.heads[i].name = n->n[i]; if (!isnan(n->c[i])) d.heads[i].containerMl = n->c[i]; }
    d.namesLoaded = true;
  }, &names);
}

static void pollDose(int which) {            // 0 = ReefDose, 1 = optional second ReefDose
  DeviceIps ips = settingsGetIps();
  const String ip = which ? ips.dose2 : ips.dose;
  JsonDocument doc; String err;
  bool ok = !ip.isEmpty() && getJson(ip, "/dashboard", doc, err);
  // The ReefDose /dashboard has no "mode": read it from /mode (auto, off, ...)
  String mode;
  if (ok) { JsonDocument md; String e2; if (getJson(ip, "/mode", md, e2)) mode = str(md["mode"]); }
  struct Ctx { JsonDocument* doc; bool ok; String err; bool cfg; int heads; bool needNames; int which; String mode; }
    ctx{&doc, ok, err, !ip.isEmpty(), 0, false, which, mode};
  reefStateUpdate([](ReefState& s, void* p) {
    Ctx& x = *(Ctx*)p; DoseState& d = x.which ? s.dose2 : s.dose;
    d.configured = x.cfg;
    if (!x.ok) { d.online = false; d.error = x.err; return; }
    d.online = true; d.lastOkMs = millis(); d.error = "";
    d.mode = x.mode;
    d.bundled = (*x.doc)["bundled_heads"] | false;
    JsonVariantConst heads = (*x.doc)["heads"];
    auto parseHead = [&](int idx, JsonObjectConst h) {
      if (idx < 0 || idx > 3 || h.isNull()) return;
      DoseHead& dh = d.heads[idx];
      dh.present       = true;
      dh.remainingDays = firstNum(h, {"remaining_days", "days_left"});
      dh.remainingMl   = firstNum(h, {"remaining_volume", "container_volume_left", "volume_left"});
      float a = num(h["auto_dosed_today"]), m = num(h["manual_dosed_today"]);
      dh.dosedTodayMl  = !isnan(a) ? a + (isnan(m) ? 0 : m) : firstNum(h, {"dosed_today"});
      dh.dailyMl       = firstNum(h, {"daily_dose"});
      dh.manualTodayMl = m;
      dh.stockLevel    = str(h["stock_level"]);
      dh.state         = str(h["state"]);
      // dashboard gives "supplement" as a plain string ("Part 1: Calcium & Magnesium");
      // use the part before ":" until /head/<n>/settings supplies display_name.
      if (dh.name.isEmpty() && h["supplement"].is<const char*>()) {
        String sn = h["supplement"].as<const char*>(); int c = sn.indexOf(":");
        dh.name = c > 0 ? sn.substring(0, c) : sn;
      }
    };
    int count = 0;
    if (heads.is<JsonObjectConst>()) {              // {"1": {...}, "2": {...}}
      for (JsonPairConst kv : heads.as<JsonObjectConst>()) {
        int i = atoi(kv.key().c_str()) - 1; parseHead(i, kv.value()); count = max(count, i + 1);
      }
    } else if (heads.is<JsonArrayConst>()) {        // [{...}, {...}]
      int i = 0;
      for (JsonObjectConst h : heads.as<JsonArrayConst>()) { parseHead(i++, h); }
      count = i;
    }
    d.headCount = count;
    x.heads = count; x.needNames = !d.namesLoaded && count > 0;
  }, &ctx);
  // names once, container levels every 10 minutes (they change slowly; spares the ReefDose's small web server)
  static uint32_t lastHeads[2] = {0, 0};
  if (ctx.heads > 0 && (ctx.needNames || !lastHeads[which] || millis() - lastHeads[which] > 600000UL)) {
    loadDoseNames(ip, ctx.heads, which); lastHeads[which] = millis(); }
}

// ---------------------------------------------------------------- ReefMat --
static void pollMat() {
  const String ip = settingsGetIps().mat;
  JsonDocument doc; String err;
  bool ok = !ip.isEmpty() && getJson(ip, "/dashboard", doc, err);
  struct Ctx { JsonDocument* doc; bool ok; String err; bool cfg; } ctx{&doc, ok, err, !ip.isEmpty()};
  reefStateUpdate([](ReefState& s, void* p) {
    Ctx& x = *(Ctx*)p; MatState& m = s.mat;
    m.configured = x.cfg;
    if (!x.ok) { m.online = false; m.error = x.err; return; }
    m.online = true; m.lastOkMs = millis(); m.error = "";
    JsonObjectConst d = x.doc->as<JsonObjectConst>();
    float rl = num(d["remaining_length"]);
    m.rollRemainingM = isnan(rl) ? NAN : rl / 100.f;   // device reports cm
    m.daysLeft   = num(d["days_till_end_of_roll"]);
    m.todayCm    = num(d["today_usage"]);
    m.dailyAvgCm = num(d["daily_average_usage"]);
    m.mode       = str(d["mode"]);
    m.rollLevel  = str(d["roll_level"]);
    m.advancing  = d["is_advancing"] | false;
    JsonObjectConst mat = d["material"];
    if (!mat.isNull()) { m.matName = str(mat["name"]); m.matDiameter = num(mat["external_diameter"]); m.matThickness = num(mat["thickness"]); }
    float tu = num(d["total_usage"]); m.totalUsedM = isnan(tu) ? NAN : tu / 100.f;
    String rlv = m.rollLevel, md = m.mode; rlv.toLowerCase(); md.toLowerCase();
    m.finished = rlv.indexOf("end") >= 0 || rlv.indexOf("empty") >= 0 || rlv.indexOf("finish") >= 0
              || md.indexOf("end") >= 0 || md.indexOf("empty") >= 0 || md.indexOf("finish") >= 0;
    m.jammed = !m.finished && (md.indexOf("jam") >= 0 || md.indexOf("stuck") >= 0 || md.indexOf("error") >= 0
              || md.indexOf("fault") >= 0 || md.indexOf("block") >= 0 || md.indexOf("motor") >= 0);
    float real = g_settings.matRealM;
    m.learned = !isnan(real) && real > 5 && !isnan(m.totalUsedM);
    if (m.learned) {
      m.estRemainingM = max(0.f, real - m.totalUsedM);
      m.estDaysLeft = (!isnan(m.dailyAvgCm) && m.dailyAvgCm > 0) ? m.estRemainingM * 100.f / m.dailyAvgCm : m.daysLeft;
    } else { m.estRemainingM = m.rollRemainingM; m.estDaysLeft = m.daysLeft; }
    m.nearlyEmpty = !m.finished && !isnan(m.estRemainingM) && m.estRemainingM <= 0.05f;
    float expect = m.learned ? real : g_settings.matRollM;
    m.overrunM = (!isnan(m.totalUsedM) && expect > 0) ? max(0.f, m.totalUsedM - expect) : 0;
    m.nearEnd = !isnan(m.totalUsedM) && expect > 0 && m.totalUsedM >= 0.9f * expect;
  }, &ctx);
  // Learning the real roll length.
  //  - The ReefMat reports "end of roll": record what the roll gave straight away.
  //  - It stops at the end of the roll (end of roll, or a jam with 90 % or more used): note how far it got
  //    (kept in flash). When a new roll is fitted (usage drops back), that roll's final length is recorded.
  //  - A jam earlier on, or a roll swapped while still feeding normally, records nothing.
  if (ok) {
    static bool wasFinished = false;
    static float lastUsed = NAN;
    MatState now; reefStateUpdate([](ReefState& s, void* p) { *(MatState*)p = s.mat; }, &now);
    float used = now.totalUsedM;
    if (!isnan(used)) {
      float end = g_settings.matEndM;
      if (!isnan(end) && used < end - 5.f) {                       // a new roll was fitted
        float len = max(end, isnan(lastUsed) ? end : lastUsed);
        bool same = !isnan(g_settings.matRealM) && fabsf(g_settings.matRealM - len) < 0.05f;
        settingsLock(); if (len >= 5 && len <= 200) g_settings.matRealM = len; g_settings.matEndM = NAN; settingsSave(); settingsUnlock();
        if (!same && len >= 5 && len <= 200)
          evLog(EV_DEVICE, "ReefMat", "new roll fitted - the last roll gave " + String(len, 1) + " m; estimates use this length", 0, true);
      } else if ((now.finished || (now.jammed && now.nearEnd)) && used >= 5 && used <= 200 && (isnan(end) || used > end + 0.05f)) {
        settingsLock(); g_settings.matEndM = used; settingsSave(); settingsUnlock();   // stopped at the end of the roll
      }
      if (now.finished && !wasFinished && used >= 5 && used <= 200) {
        settingsLock(); g_settings.matRealM = used; settingsSave(); settingsUnlock();
        evLog(EV_DEVICE, "ReefMat", "roll ran out after " + String(used, 1) + " m - future estimates use this length", 0, true);
      }
      lastUsed = used;
    }
    wasFinished = now.finished;
  }
}

// --------------------------------------------------------------- ReefRun --
// Verified on RSRUN: /dashboard -> mode, pump_1/pump_2 {name,type,state,intensity,temperature,missing_pump}
static void pollRun(bool withSettings) {
  const String ip = settingsGetIps().run;
  JsonDocument doc, set; String err, err2;
  bool ok = !ip.isEmpty() && getJson(ip, "/dashboard", doc, err);
  bool setOk = ok && withSettings && getJson(ip, "/pump/settings", set, err2);
  if (setOk) {
    struct S { JsonDocument* set; } sc{&set};
    reefStateUpdate([](ReefState& s, void* p) {
      JsonDocument& j = *((S*)p)->set; RunState& r = s.run;
      r.settingsLoaded    = true;
      r.overskimEnabled   = j["overskimming"]["enabled"] | false;
      float t = num(j["overskimming"]["threshold"]); r.overskimThreshold = isnan(t) ? -1 : (int)t;
      r.fullcupEnabled    = j["fullcup_enabled"] | false;
    }, &sc);
  }
  struct Ctx { JsonDocument* doc; bool ok; String err; bool cfg; } ctx{&doc, ok, err, !ip.isEmpty()};
  reefStateUpdate([](ReefState& s, void* p) {
    Ctx& x = *(Ctx*)p; RunState& r = s.run;
    r.configured = x.cfg;
    if (!x.ok) { r.online = false; r.error = x.err; return; }
    r.online = true; r.lastOkMs = millis(); r.error = "";
    JsonObjectConst d = x.doc->as<JsonObjectConst>();
    r.mode = str(d["mode"]);
    for (int i = 0; i < 2; i++) {
      JsonObjectConst pj = d[i == 0 ? "pump_1" : "pump_2"];
      RunPump& pm = r.pumps[i];
      pm = RunPump();
      if (pj.isNull()) continue;
      pm.present   = true;
      pm.name      = str(pj["name"]);
      pm.type      = str(pj["type"]);
      pm.state     = str(pj["state"]);
      float in     = num(pj["intensity"]); pm.intensity = isnan(in) ? -1 : (int)in;
      pm.tempC     = num(pj["temperature"]);
      pm.missing   = pj["missing_pump"] | false;
      pm.scheduleEnabled = pj["schedule_enabled"] | true;
    }
  }, &ctx);
}

// ------------------------------------------------------------- ReefPower --
// Verified on RSPOWER6: /dashboard -> sockets[] {number,name,mode,state,consumption}
// The sockets only report live watts, so the board keeps its own 24 h average (avg24.cpp, saved in flash).
static void powerAccumulate(const float* watts, int n, float* avgOut, float& avgTotal, float& hours) {
  float v[8]; for (int i = 0; i < 8; i++) v[i] = i < n ? watts[i] : NAN;
  g_powerAvg.add(v);
  avgTotal = 0; bool any = false;
  for (int i = 0; i < 8; i++) { avgOut[i] = i < n ? g_powerAvg.avg(i) : NAN; if (!isnan(avgOut[i])) { avgTotal += avgOut[i]; any = true; } }
  if (!any) avgTotal = NAN;
  hours = g_powerAvg.hours();
}

static void pollPower() {
  const String ip = settingsGetIps().power;
  JsonDocument doc; String err;
  bool ok = !ip.isEmpty() && getJson(ip, "/dashboard", doc, err);
  float avg[8]; float avgTotal = NAN, hours = 0;
  if (ok) {
    float w[8]; int n = 0;
    for (JsonObjectConst sj : doc["sockets"].as<JsonArrayConst>()) { if (n >= 8) break; w[n++] = num(sj["consumption"]); }
    powerAccumulate(w, n, avg, avgTotal, hours);
  }
  struct Ctx { JsonDocument* doc; bool ok; String err; bool cfg; float* avg; float avgTotal, hours; }
    ctx{&doc, ok, err, !ip.isEmpty(), avg, avgTotal, hours};
  reefStateUpdate([](ReefState& s, void* p) {
    Ctx& x = *(Ctx*)p; PowerState& pw = s.power;
    pw.configured = x.cfg;
    if (!x.ok) { pw.online = false; pw.error = x.err; pw.backupTempC = NAN; return; }
    pw.online = true; pw.lastOkMs = millis(); pw.error = "";
    JsonObjectConst d = x.doc->as<JsonObjectConst>();
    pw.mode = str(d["mode"]);
    {   // backup temperature sensor: "temperature" is null when none is plugged in
      JsonVariantConst t = d["temperature"];
      pw.backupTempC = t.is<JsonObjectConst>() ? firstNum(t.as<JsonObjectConst>(), {"value", "current", "temperature", "temp"}) : num(t);
    }
    int n = 0; float total = 0; bool anyW = false;
    for (JsonObjectConst sj : d["sockets"].as<JsonArrayConst>()) {
      if (n >= 8) break;
      PowerSocket& so = pw.sockets[n++];
      so.present = true;
      so.name  = str(sj["name"]);
      so.number = sj["number"] | (n - 1);
      so.prevMode = str(sj["prev_mode"]);
      so.mode  = str(sj["mode"]);
      so.state = str(sj["state"]);
      so.watts = num(sj["consumption"]);
      if (!(sj["enabled"] | true)) so.mode = "disabled";
      if (!isnan(so.watts)) { total += so.watts; anyW = true; }
    }
    for (int i = n; i < 8; i++) pw.sockets[i] = PowerSocket();
    for (int i = 0; i < n; i++) pw.sockets[i].avgW = x.avg[i];
    pw.count = n; pw.totalW = anyW ? total : NAN;
    pw.avgTotalW = x.avgTotal; pw.avgHours = x.hours;
  }, &ctx);
  reefStateUpdate([](ReefState& st, void*) { resolveTemp(st); }, nullptr);
}

// --------------------------------------------------------------- ReefLED --
// Verified on RSLED170 G2: /dashboard -> mode, current_program.name, manual.{intensity,temperature,fan},
// moon_phase.{name,intensity,enabled}, acclimation.enabled
static void pollLed(int idx) {
  DeviceIps ips = settingsGetIps();
  const String ip = idx == 0 ? ips.led1 : ips.led2;
  JsonDocument doc; String err;
  bool ok = !ip.isEmpty() && getJson(ip, "/dashboard", doc, err);
  // Today's schedule: sunrise/sunset times, the cloud period and the staggered-sunrise offset. Read when the day
  // (active_preset) changes and every 30 minutes. Verified on RSLED170 G2: /auto/<day> -> color.{rise,set} and
  // /clouds/<day> -> {from,to,intensity Low|Medium|High} or {} (minutes since the start of the week, day 1 at 0);
  // /offset -> {"offset":15} or {} (not on every firmware: 404 = no stagger).
  struct Sched { bool got = false; int day = -1, rise = -1, set = -1, cf = -1, ct = -1, off = 0; int8_t ck = -1; } sc;
  if (ok) {
    int day = doc["current_program"]["active_preset"] | -1;
    static int lastDay[2] = {-1, -1}; static uint32_t lastMs[2] = {0, 0};
    if (day >= 1 && day <= 7 && (day != lastDay[idx] || !lastMs[idx] || millis() - lastMs[idx] > 30UL * 60000UL)) {
      lastDay[idx] = day; lastMs[idx] = millis() | 1;
      const int base = (day - 1) * 1440;
      auto dayMin = [&](int m) { if (m < 0) return -1; int r = m - base; return (r >= 0 && r < 2880) ? r : m % 1440; };
      JsonDocument a; String e2;
      sc.day = day; sc.got = true;
      if (getJson(ip, ("/auto/" + String(day)).c_str(), a, e2)) {
        sc.rise = dayMin(a["color"]["rise"] | -1); sc.set = dayMin(a["color"]["set"] | -1);
      }
      a.clear();
      if (getJson(ip, ("/clouds/" + String(day)).c_str(), a, e2)) {
        if (a["from"].is<int>() && a["to"].is<int>()) {
          sc.cf = dayMin(a["from"].as<int>()); sc.ct = dayMin(a["to"].as<int>());
          String in = str(a["intensity"]); in.toLowerCase();
          sc.ck = in == "low" ? 1 : in == "medium" ? 2 : in == "high" ? 3 : 2;
        } else sc.ck = 0;
      }
      a.clear();
      if (getJson(ip, "/offset", a, e2)) sc.off = a["offset"] | 0;
    }
  }
  struct Ctx { JsonDocument* doc; bool ok; String err; bool cfg; int idx; Sched* sc; } ctx{&doc, ok, err, !ip.isEmpty(), idx, &sc};
  reefStateUpdate([](ReefState& s, void* p) {
    Ctx& x = *(Ctx*)p; LedState& l = s.led[x.idx];
    l.configured = x.cfg;
    if (!x.ok) { l.online = false; l.error = x.err; return; }
    l.online = true; l.lastOkMs = millis(); l.error = "";
    JsonObjectConst d = x.doc->as<JsonObjectConst>();
    l.mode    = str(d["mode"]);
    l.program = str(d["current_program"]["name"]);
    float in  = num(d["manual"]["intensity"]); l.intensity = isnan(in) ? -1 : (int)in;
    l.tempC   = num(d["manual"]["temperature"]);
    l.fanPct  = num(d["manual"]["fan"]);
    l.white   = num(d["manual"]["white"]);
    l.blue    = num(d["manual"]["blue"]);
    l.moon    = num(d["manual"]["moon_full"]);              // decimal (0.66), so the ramp start isn't read as 0
    if (isnan(l.moon)) l.moon = num(d["manual"]["moon"]);
    float k   = num(d["manual"]["kelvin"]); l.kelvin = isnan(k) ? -1 : (int)k;
    bool moonOn = d["moon_phase"]["enabled"] | false;
    l.moonName = moonOn ? str(d["moon_phase"]["name"]) : String();
    float mi = num(d["moon_phase"]["intensity"]); l.moonPct = (moonOn && !isnan(mi)) ? (int)mi : -1;
    l.acclimation = d["acclimation"]["enabled"] | false;
    if (x.sc->got) {
      const Sched& c = *x.sc;
      l.day = c.day; l.riseMin = c.rise; l.setMin = c.set; l.cloudFrom = c.cf; l.cloudTo = c.ct;
      l.cloudKind = c.ck; l.offsetMin = c.off; l.schedMs = millis();
    }
  }, &ctx);
}

// -------------------------------------------------------------- ReefWave --
// Verified on RSWAVE45: no /dashboard. /mode -> {"mode"}; /auto -> intervals[] {name,type,direction,fti,rti,st(min)}
static void pollWave(int idx, bool withSchedule) {
  DeviceIps ips = settingsGetIps();
  const String ip = idx == 0 ? ips.wave1 : ips.wave2;
  JsonDocument mode, sched; String err;
  bool ok = !ip.isEmpty() && getJson(ip, "/mode", mode, err);
  bool schedOk = ok && withSchedule && getJson(ip, "/auto", sched, err);
  struct Ctx { JsonDocument *mode, *sched; bool ok, schedOk; String err; bool cfg; int idx; }
    ctx{&mode, &sched, ok, schedOk, err, !ip.isEmpty(), idx};
  reefStateUpdate([](ReefState& s, void* p) {
    Ctx& x = *(Ctx*)p; WaveState& w = s.wave[x.idx];
    w.configured = x.cfg;
    if (!x.ok) { w.online = false; w.error = x.err; return; }
    w.online = true; w.lastOkMs = millis(); w.error = "";
    w.mode = str((*x.mode)["mode"]);
    if (x.schedOk) {
      int n = 0;
      for (JsonObjectConst iv : (*x.sched)["intervals"].as<JsonArrayConst>()) {
        if (n >= 16) break;
        WaveInterval& wi = w.sched[n++];
        wi.name = str(iv["name"]); wi.type = str(iv["type"]); wi.direction = str(iv["direction"]);
        float f;
        f = num(iv["fti"]); wi.fti = isnan(f) ? -1 : (int)f;
        f = num(iv["rti"]); wi.rti = isnan(f) ? -1 : (int)f;
        f = num(iv["st"]);  wi.st  = isnan(f) ? -1 : (int)f;
        f = num(iv["frt"]); wi.frt = isnan(f) ? -1 : (int)f;
        f = num(iv["rrt"]); wi.rrt = isnan(f) ? -1 : (int)f;
      }
      w.schedCount = n;
    }
  }, &ctx);
}

// Read /device-info once per device to show the model on the System page.
static void loadModel(const String& ip, DeviceMeta* (*pick)(ReefState&)) {
  if (ip.isEmpty()) return;
  JsonDocument info; String err;
  if (!getJson(ip, "/device-info", info, err)) return;
  struct Ctx { String model; DeviceMeta* (*pick)(ReefState&); } ctx{modelFromInfo(info), pick};
  reefStateUpdate([](ReefState& s, void* p) { Ctx& x = *(Ctx*)p; x.pick(s)->model = x.model; }, &ctx);
}

// ReefBeat cloud, as each device reports it on /cloud ("connected": its link to Red Sea's servers). This catches
// a ReefBeat outage or maintenance, which the devices' is_internet_connected flag does not (their internet is fine).
// Only "connected" is kept; the reply also holds the device's cloud key, which is dropped with the document.
// A device counts as not connected after two readings in a row (one blip doesn't raise a warning).
static uint8_t s_cloudBad[CLOUD_N];
static void pollCloud(int idx, const String& ip) {
  int st = 0;                                       // 0 unknown, 1 connected, 2 not connected
  if (!ip.isEmpty()) {
    JsonDocument d; String err;
    if (getJson(ip, "/cloud", d, err) && d["connected"].is<bool>()) {
      if (d["connected"].as<bool>()) { s_cloudBad[idx] = 0; st = 1; }
      else if (++s_cloudBad[idx] >= 2) { s_cloudBad[idx] = 2; st = 2; }
      else return;                                  // first "not connected": wait for the next reading
    }
  }
  struct C { uint16_t bit; int st; } c{(uint16_t)(1u << idx), st};
  reefStateUpdate([](ReefState& s, void* p) {
    C& c = *(C*)p;
    s.cloudOn &= ~c.bit; s.cloudOff &= ~c.bit;
    if (c.st == 1) s.cloudOn |= c.bit; else if (c.st == 2) s.cloudOff |= c.bit;
    s.internet = (!s.cloudOn && !s.cloudOff) ? 0 : !s.cloudOff ? 1 : !s.cloudOn ? 2 : 3;
  }, &c);
}

// ------------------------------------------------------------ poller task --
static void pollerTask(void*) {
  constexpr int N = 11;
  uint32_t last[N] = {0};
  const uint32_t every[N] = {POLL_CONTROL_MS, POLL_ATO_MS, POLL_DOSE_MS, POLL_MAT_MS, POLL_RUN_MS,
                             POLL_POWER_MS, POLL_LED_MS, POLL_LED_MS, POLL_WAVE_MS, POLL_WAVE_MS, POLL_DOSE_MS};
  uint32_t waveCount[2] = {0, 0}, runCount = 0, cloudLast = 0;
  int cloudIdx = 0;
  bool modelsLoaded = false;
  String lastIps;

  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
      DeviceIps cur = settingsGetIps();
      s_tempOrder = settingsGetTempOrder();
      String ips = cur.control + "|" + cur.ato + "|" + cur.dose + "|" + cur.mat + "|" + cur.run + "|" +
                   cur.power + "|" + cur.led1 + "|" + cur.led2 + "|" + cur.wave1 + "|" + cur.wave2 + "|" + cur.dose2;
      if (ips != lastIps) {               // settings changed -> refresh everything
        lastIps = ips; modelsLoaded = false; s_pollNow = true; waveCount[0] = waveCount[1] = 0; runCount = 0;
        memset(s_cloudBad, 0, sizeof s_cloudBad);
        reefStateUpdate([](ReefState& s, void*) {
          s.cloudOn = s.cloudOff = 0; s.internet = 0;
          for (DoseState* d : {&s.dose, &s.dose2}) { d->namesLoaded = false; for (auto& h : d->heads) h = DoseHead(); }
        }, nullptr);
      }
      if (!modelsLoaded) {
        loadModel(cur.control, [](ReefState& s) -> DeviceMeta* { return &s.control; });
        loadModel(cur.ato,     [](ReefState& s) -> DeviceMeta* { return &s.ato; });
        loadModel(cur.dose,    [](ReefState& s) -> DeviceMeta* { return &s.dose; });
        loadModel(cur.dose2,   [](ReefState& s) -> DeviceMeta* { return &s.dose2; });
        loadModel(cur.mat,     [](ReefState& s) -> DeviceMeta* { return &s.mat; });
        loadModel(cur.run,     [](ReefState& s) -> DeviceMeta* { return &s.run; });
        loadModel(cur.power,   [](ReefState& s) -> DeviceMeta* { return &s.power; });
        loadModel(cur.led1,    [](ReefState& s) -> DeviceMeta* { return &s.led[0]; });
        loadModel(cur.led2,    [](ReefState& s) -> DeviceMeta* { return &s.led[1]; });
        loadModel(cur.wave1,   [](ReefState& s) -> DeviceMeta* { return &s.wave[0]; });
        loadModel(cur.wave2,   [](ReefState& s) -> DeviceMeta* { return &s.wave[1]; });
        modelsLoaded = true;
      }
      uint32_t now = millis();
      if (s_pollAt && (int32_t)(now - s_pollAt) >= 0) { s_pollAt = 0; s_pollNow = true; }
      bool force = s_pollNow; s_pollNow = false;
      for (int i = 0; i < N; i++) {
        if (!(force || last[i] == 0 || now - last[i] >= every[i])) continue;
        switch (i) {
          case 0: pollControl(); break;
          case 1: pollAto(); break;
          case 2: pollDose(0); break;
          case 3: pollMat(); break;
          case 4: pollRun(runCount++ % 10 == 0); break;          // settings every ~5 min
          case 5: pollPower(); break;
          case 6: pollLed(0); break;
          case 7: pollLed(1); break;
          case 8: pollWave(0, waveCount[0]++ % 10 == 0); break;   // schedule every ~10 min
          case 9: pollWave(1, waveCount[1]++ % 10 == 0); break;
          case 10: pollDose(1); break;
        }
        last[i] = millis();
      }
      if (millis() - cloudLast >= POLL_CLOUD_STEP_MS) {      // one device's cloud link per step (all of them every ~2.5 min)
        const String* byIdx[CLOUD_N] = {&cur.control, &cur.ato, &cur.dose, &cur.dose2, &cur.mat, &cur.run, &cur.power,
                                        &cur.led1, &cur.led2, &cur.wave1, &cur.wave2};
        for (int k = 0; k < CLOUD_N; k++) {                   // skip unset devices (clearing their bits)
          int i = cloudIdx; cloudIdx = (cloudIdx + 1) % CLOUD_N;
          pollCloud(i, *byIdx[i]);
          if (!byIdx[i]->isEmpty()) break;
        }
        cloudLast = millis();
      }
      { static uint32_t feedLast = 0;                         // EHEIM autofeeder+ (if set): every 5 min (its level only
        // changes when it feeds; a small device, so it isn't asked more than it needs), every minute while it
        // isn't answering, and straight away for a command
        bool fdOn = false; reefStateUpdate([](ReefState& s, void* p) { *(bool*)p = s.feeder.online; }, &fdOn);
        uint32_t every = fdOn ? 300000UL : 60000UL;
        if (feederPending() || feederFollowDue() || !feedLast || millis() - feedLast >= every || force) { feederPoll(); feedLast = millis(); }
        else feederIdle(); }
    }
    g_powerAvg.saveIfDue();                 // averages to flash once a minute
    g_probeAvg.saveIfDue();
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

void reefClientStart() {
  reefStateInit();
  g_powerAvg.load();
  g_probeAvg.load();
  xTaskCreatePinnedToCore(pollerTask, "reefpoll", 12288, nullptr, 1, nullptr, 0);
}

void reefClientPollNow() { s_pollNow = true; }
void reefClientPollSoon(uint32_t ms) { s_pollAt = millis() + ms; if (!s_pollAt) s_pollAt = 1; }

// ------------------------------------------------------------- discovery --
static std::vector<FoundDevice> s_found;
static volatile bool s_scanRunning = false;
static volatile int  s_scanProgress = 0;
static SemaphoreHandle_t s_scanMutex = nullptr;

static void scanTask(void*) {
  IPAddress base = WiFi.localIP();
  IPAddress self = WiFi.localIP();
  for (int i = 1; i < 255; i++) {
    s_scanProgress = i;
    IPAddress ip(base[0], base[1], base[2], i);
    if (ip == self) continue;
    WiFiClient probe;
    if (!probe.connect(ip, 80, 150)) continue;      // quick TCP check
    probe.stop();
    int code;
    String body = reefHttpGet(ip.toString(), "/device-info", code, 1500);
    if (code != 200) continue;
    JsonDocument info;
    if (deserializeJson(info, body)) continue;
    String model = modelFromInfo(info);
    String all = model; all.toUpperCase();
    String raw = body; raw.toUpperCase();
    if (!(all.startsWith("RS") || raw.indexOf("REEF") >= 0 || raw.indexOf("RSATO") >= 0)) continue;
    FoundDevice f{ip.toString(), model, info["name"] | ""};
    xSemaphoreTake(s_scanMutex, portMAX_DELAY); s_found.push_back(f); xSemaphoreGive(s_scanMutex);
    Serial.printf("[scan] %s  %s  %s\n", f.ip.c_str(), f.model.c_str(), f.name.c_str());
  }
  s_scanProgress = 254;
  s_scanRunning = false;
  vTaskDelete(nullptr);
}

void reefScanStart() {
  if (s_scanRunning || WiFi.status() != WL_CONNECTED) return;
  if (!s_scanMutex) s_scanMutex = xSemaphoreCreateMutex();
  xSemaphoreTake(s_scanMutex, portMAX_DELAY); s_found.clear(); xSemaphoreGive(s_scanMutex);
  s_scanRunning = true; s_scanProgress = 0;
  xTaskCreatePinnedToCore(scanTask, "reefscan", 8192, nullptr, 1, nullptr, 0);
}
bool reefScanRunning() { return s_scanRunning; }
int  reefScanProgress() { return s_scanProgress; }

String reefScanResultsJson() {
  JsonDocument doc; JsonArray arr = doc.to<JsonArray>();
  if (s_scanMutex) {
    xSemaphoreTake(s_scanMutex, portMAX_DELAY);
    for (auto& f : s_found) { JsonObject o = arr.add<JsonObject>(); o["ip"] = f.ip; o["model"] = f.model; o["name"] = f.name; }
    xSemaphoreGive(s_scanMutex);
  }
  String out; serializeJson(doc, out); return out;
}
