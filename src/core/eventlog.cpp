// Reef Watch event log (see eventlog.h).
#include "eventlog.h"
#include "settings.h"
#include "config.h"
#include <LittleFS.h>
#include <map>
#include <time.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static const char* FILE_NEW = "/ev_a.log";      // being written
static const char* FILE_OLD = "/ev_b.log";      // previous one, deleted when FILE_NEW fills again
static const size_t FILE_MAX = 128 * 1024;
static const uint32_t KEEP_S = 30UL * 86400UL;
static const int RECENT_MAX = 40;
static const uint32_t FLUSH_MS = 60000;
static const uint32_t FOLD_S = 600;             // the same event again within 10 min is folded into a count

static SemaphoreHandle_t s_mtx = nullptr;
static std::vector<EvEntry> s_pending;           // not written yet
static std::vector<EvEntry> s_recent;            // newest last, for the screen
static bool s_fsOk = false, s_urgent = false;
static uint32_t s_lastFlush = 0;
struct Fold { uint32_t t; uint16_t extra; };
static std::map<String, Fold> s_fold;            // dev|text -> last time logged, repeats since

static void lock()   { if (s_mtx) xSemaphoreTake(s_mtx, portMAX_DELAY); }
static void unlock() { if (s_mtx) xSemaphoreGive(s_mtx); }
static uint32_t nowUnix() { time_t t = time(nullptr); return t > 1700000000 ? (uint32_t)t : 0; }

const char* evTypeName(uint8_t type) {
  switch (type) {
    case EV_SYSTEM: return "system"; case EV_DEVICE: return "device"; case EV_MODE: return "mode";
    case EV_ALERT: return "alert"; case EV_CLEAR: return "cleared"; case EV_COMMAND: return "command";
    case EV_ROUTINE: return "routine"; case EV_DOSE: return "dose";
  }
  return "event";
}
String evTimeText(uint32_t t) {
  if (!t) return "--";
  time_t tt = t; struct tm lt; localtime_r(&tt, &lt);
  char b[24]; strftime(b, sizeof b, "%d %b %H:%M", &lt);
  return b;
}

static String clean(String s) { s.replace("|", "/"); s.replace("\n", " "); s.replace("\r", " "); return s; }
static String toLine(const EvEntry& e) {
  return String(e.t) + "|" + e.type + "|" + e.src + "|" + e.count + "|" + clean(e.dev) + "|" + clean(e.text) + "\n";
}
static bool fromLine(const String& l, EvEntry& e) {
  int p[5], at = -1;
  for (int i = 0; i < 5; i++) { at = l.indexOf('|', at + 1); if (at < 0) return false; p[i] = at; }
  e.t = strtoul(l.substring(0, p[0]).c_str(), nullptr, 10);
  e.type = l.substring(p[0] + 1, p[1]).toInt(); e.src = l.substring(p[1] + 1, p[2]).toInt();
  e.count = l.substring(p[2] + 1, p[3]).toInt(); e.dev = l.substring(p[3] + 1, p[4]);
  e.text = l.substring(p[4] + 1); e.text.trim();
  return true;
}

void evBegin() {
  if (!s_mtx) s_mtx = xSemaphoreCreateMutex();
  s_fsOk = LittleFS.begin(true);
  if (!s_fsOk) return;
  // last entries back into memory for the screen
  std::vector<EvEntry> tail;
  for (const char* f : {FILE_OLD, FILE_NEW}) {
    File fh = LittleFS.open(f, "r"); if (!fh) continue;
    while (fh.available()) {
      String l = fh.readStringUntil('\n'); EvEntry e;
      if (fromLine(l, e)) { tail.push_back(e); if (tail.size() > RECENT_MAX) tail.erase(tail.begin()); }
    }
    fh.close();
  }
  lock(); s_recent = tail; unlock();
}

void evLog(EvType type, const String& dev, const String& text, uint8_t src, bool urgent) {
  if (!s_mtx) s_mtx = xSemaphoreCreateMutex();
  uint32_t t = nowUnix();
  String key = dev + "|" + text;
  lock();
  auto it = s_fold.find(key);
  if (it != s_fold.end() && t && t - it->second.t < FOLD_S && type != EV_COMMAND && type != EV_DOSE) {
    it->second.extra++;                                   // same thing again soon: count it, don't log it
    // keep the newest copy of it on screen up to date
    for (int i = (int)s_recent.size() - 1; i >= 0; i--) if (s_recent[i].dev == dev && s_recent[i].text == text) { s_recent[i].count++; break; }
    for (int i = (int)s_pending.size() - 1; i >= 0; i--) if (s_pending[i].dev == dev && s_pending[i].text == text) { s_pending[i].count++; break; }
    unlock(); return;
  }
  s_fold[key] = Fold{t, 0};
  if (s_fold.size() > 200) s_fold.clear();
  EvEntry e; e.t = t; e.type = type; e.src = src; e.dev = dev; e.text = text; e.ms = millis();
  s_pending.push_back(e);
  if (s_pending.size() > 200) s_pending.erase(s_pending.begin());   // flash not working: don't grow
  s_recent.push_back(e);
  if (s_recent.size() > RECENT_MAX) s_recent.erase(s_recent.begin());
  if (urgent || type == EV_COMMAND || type == EV_DOSE || type == EV_ROUTINE) s_urgent = true;
  unlock();
  Serial.printf("[event] %s %s %s\n", evTypeName(type), dev.c_str(), text.c_str());
}

void evLoop() {
  uint32_t now = millis();
  // entries logged before the clock was set (just after a restart) get their time once it is known
  uint32_t un = nowUnix();
  if (un) { lock();
    for (EvEntry& e : s_pending) if (!e.t) e.t = un - (now - e.ms) / 1000;
    for (EvEntry& e : s_recent)  if (!e.t && e.ms) e.t = un - (now - e.ms) / 1000;
    unlock(); }
  else if (now < 600000) return;                           // wait for the clock (up to 10 min after a restart)
  if (!s_fsOk || (!s_urgent && now - s_lastFlush < FLUSH_MS)) return;
  s_lastFlush = now;
  lock();
  if (s_pending.empty()) { s_urgent = false; unlock(); return; }
  std::vector<EvEntry> out; out.swap(s_pending); s_urgent = false;
  unlock();
  File f = LittleFS.open(FILE_NEW, "a");
  if (!f) return;
  for (const EvEntry& e : out) f.print(toLine(e));
  size_t sz = f.size(); f.close();
  if (sz > FILE_MAX) {                                     // full: the older file goes, this one becomes it
    LittleFS.remove(FILE_OLD);
    LittleFS.rename(FILE_NEW, FILE_OLD);
  }
}

std::vector<EvEntry> evRecent(int n) {
  std::vector<EvEntry> v;
  lock();
  for (int i = (int)s_recent.size() - 1; i >= 0 && (int)v.size() < n; i--) v.push_back(s_recent[i]);
  unlock();
  return v;
}

static String jsonEsc(const String& s) {
  String o; o.reserve(s.length() + 8);
  for (unsigned i = 0; i < s.length(); i++) { char c = s[i]; if (c == '"' || c == '\\') { o += '\\'; o += c; } else if ((uint8_t)c >= 32) o += c; }
  return o;
}
static String toJson(const EvEntry& e) {
  return "{\"t\":" + String(e.t) + ",\"when\":\"" + evTimeText(e.t) + "\",\"type\":\"" + evTypeName(e.type) + "\",\"by\":" + e.src +
         ",\"n\":" + e.count + ",\"dev\":\"" + jsonEsc(e.dev) + "\",\"text\":\"" + jsonEsc(e.text) + "\"}";
}
void evStream(void (*send)(const String&)) {
  evLoop();                                                // anything waiting goes to flash first
  lock(); std::vector<EvEntry> pend = s_pending; unlock();
  uint32_t now = nowUnix(), from = now > KEEP_S ? now - KEEP_S : 0;
  bool first = true;
  send("[");
  auto one = [&](const EvEntry& e) { if (e.t && e.t < from) return; send(String(first ? "" : ",\n") + toJson(e)); first = false; };
  if (s_fsOk) for (const char* f : {FILE_OLD, FILE_NEW}) {
    File fh = LittleFS.open(f, "r"); if (!fh) continue;
    while (fh.available()) { String l = fh.readStringUntil('\n'); EvEntry e; if (fromLine(l, e)) one(e); }
    fh.close();
  }
  for (const EvEntry& e : pend) one(e);
  send("]");
}

void evClear() {
  lock(); s_pending.clear(); s_recent.clear(); s_fold.clear(); unlock();
  if (s_fsOk) { LittleFS.remove(FILE_NEW); LittleFS.remove(FILE_OLD); }
}

// ---- watching the devices --------------------------------------------------------------------------
static std::map<String, uint32_t> s_cmdIp;           // Pro: device IP -> millis() of the last command sent
void evNoteIp(const String& ip) { if (!s_mtx) s_mtx = xSemaphoreCreateMutex(); lock(); s_cmdIp[ip] = millis(); unlock(); }
static uint8_t bySrc(const String& ip) {
#ifdef REEF_PRO
  lock(); auto it = s_cmdIp.find(ip); bool mine = it != s_cmdIp.end() && millis() - it->second < 180000; unlock();
  return mine ? 1 : 0;
#else
  (void)ip; return 0;
#endif
}
static String srcNote(const String& ip) {
#ifdef REEF_PRO
  return bySrc(ip) ? String("") : String(" (not from Reef Watch)");
#else
  (void)ip; return "";
#endif
}

struct Seen { bool known = false, online = false; String mode; };
static std::map<String, Seen> s_seen;
static std::map<String, Alert> s_alerts;               // key -> alert as first seen
static bool s_started = false;

static String modeWord(const String& m) {
  if (m == "auto") return "auto"; if (m == "off") return "off"; if (m.isEmpty()) return "--";
  return m;
}
// one device: online/offline and its mode
static void watchDev(const String& name, const DeviceMeta& d, const String& mode, const String& ip) {
  if (!d.configured) return;
  if (!d.online && d.lastOkMs == 0 && d.error.isEmpty()) return;      // not asked yet since the restart
  Seen& w = s_seen[name];
  if (!w.known) { w.known = true; w.online = d.online; w.mode = d.online ? mode : String(""); return; }
  if (d.online != w.online) {
    evLog(EV_DEVICE, name, d.online ? "back online" : "offline");
    w.online = d.online;
  }
  if (!d.online || mode.isEmpty() || mode == w.mode) return;
  if (w.mode.isEmpty()) { w.mode = mode; return; }                  // first reading after coming online
  uint8_t by = bySrc(ip);
  if (mode == "off")         evLog(EV_MODE, name, "switched off" + srcNote(ip), by, true);
  else if (w.mode == "off")  evLog(EV_MODE, name, "switched back on (" + modeWord(mode) + ")" + srcNote(ip), by, true);
  else                       evLog(EV_MODE, name, "mode " + modeWord(w.mode) + " -> " + modeWord(mode) + srcNote(ip), by);
  w.mode = mode;
}
static void watchFlag(const String& name, bool known, bool value, const char* onText, const char* offText, const String& ip, bool urgent) {
  if (!known) return;
  Seen& w = s_seen[name];
  String v = value ? "1" : "0";
  if (!w.known) { w.known = true; w.mode = v; return; }
  if (w.mode == v) return;
  w.mode = v;
  evLog(EV_MODE, name, String(value ? onText : offText) + srcNote(ip), bySrc(ip), urgent);
}
static String alertKey(const String& t) {          // "Temp 26.9°C" and "Temp 27.1°C" are the same alert
  String k; for (unsigned i = 0; i < t.length(); i++) { char c = t[i]; if (c >= '0' && c <= '9') break; k += c; }
  k.trim(); return k.length() ? k : t;
}

void evWatch(const ReefState& s, const std::vector<Alert>& alerts) {
  if (!s_started) {
    s_started = true;
    evLog(EV_SYSTEM, String("Reef Watch ") + EDITION, String("started, firmware ") + FW_VERSION, 0, true);
  }
  { static uint16_t prevOff = 0; static bool seen = false;   // ReefBeat cloud, per device (unknown is not logged)
    if (s.internet && !seen) { seen = true; prevOff = s.cloudOff; }
    else if (seen && s.cloudOff != prevOff) {
      auto names = [](uint16_t m) { String n; for (int i = 0; i < CLOUD_N; i++) if (m & (1u << i)) { if (n.length()) n += ", "; n += CLOUD_NAMES[i]; } return n; };
      uint16_t gone = s.cloudOff & ~prevOff, back = prevOff & ~s.cloudOff;
      if (s.internet == 2 && gone) evLog(EV_ALERT, "ReefBeat", "cloud offline - the ReefBeat app can't reach your devices", 0, true);
      else if (gone) evLog(EV_ALERT, "ReefBeat", "not connected to the cloud: " + names(gone), 0, true);
      if (back) evLog(EV_CLEAR, "ReefBeat", s.cloudOff ? "back on the cloud: " + names(back) : String("cloud back online - all devices connected"), 0, true);
      prevOff = s.cloudOff;
    } }
  DeviceIps ip = settingsGetIps();
  watchDev("ReefControl", s.control, "", ip.control);
  watchDev("ReefATO+", s.ato, s.ato.mode, ip.ato);
  watchDev("ReefDose", s.dose, s.dose.mode, ip.dose);
  watchDev("ReefDose 2", s.dose2, s.dose2.mode, ip.dose2);
  watchDev("ReefMat", s.mat, s.mat.mode, ip.mat);
  watchDev("ReefRun", s.run, s.run.mode, ip.run);
  watchDev("ReefPower", s.power, s.power.mode, ip.power);
  watchDev("ReefLED 1", s.led[0], s.led[0].mode, ip.led1);
  watchDev("ReefLED 2", s.led[1], s.led[1].mode, ip.led2);
  watchDev("ReefWave 1", s.wave[0], s.wave[0].mode, ip.wave1);
  watchDev("ReefWave 2", s.wave[1], s.wave[1].mode, ip.wave2);
  watchDev("Autofeeder+", s.feeder, "", "");
  // pumps paused / running
  for (const RunPump& p : s.run.pumps) {
    if (!p.present) continue;
    String nm = p.type == "return" ? "Return pump" : p.type == "skimmer" ? "Skimmer" : p.name;
    watchFlag(nm, s.run.online, !p.scheduleEnabled, "switched off", "switched back on", ip.run, true);
  }
  // Power sockets
  for (int i = 0; i < s.power.count && i < 8; i++) {
    const PowerSocket& so = s.power.sockets[i];
    if (!so.present || !s.power.online) continue;
    String nm = so.name.length() ? so.name : "Socket " + String(i + 1);
    Seen& w = s_seen["sock:" + nm];
    if (!w.known) { w.known = true; w.mode = so.mode; continue; }
    if (so.mode.isEmpty() || so.mode == w.mode) continue;
    uint8_t by = bySrc(ip.power);
    String txt = so.mode == "off" ? "switched off" : w.mode == "off" ? "switched back on (" + so.mode + ")" : "mode " + w.mode + " -> " + so.mode;
    evLog(EV_MODE, nm, txt + srcNote(ip.power), by, so.mode == "off" || w.mode == "off");
    w.mode = so.mode;
  }
  // probes disabled / enabled
  if (s.control.configured && s.control.online) {
    const struct { const ProbeReading* r; const char* n; } pr[] = {{&s.control.ph, "pH probe"}, {&s.control.sal, "Salinity probe"},
                                                                  {&s.control.orp, "ORP probe"}, {&s.control.temp, "Temperature probe"}};
    for (auto& x : pr) if (x.r->present) watchFlag(x.n, true, x.r->disabled, "disabled", "enabled", ip.control, false);
  }
  // alerts starting / clearing
  // ("switched off" and "offline" alerts are already logged above as the device events themselves)
  std::map<String, Alert> now;
  for (const Alert& a : alerts) if ((a.level == Level::Warn || a.level == Level::Alarm) && !a.text.endsWith("switched off") && !a.text.endsWith("offline"))
    now[alertKey(a.text)] = a;
  if (millis() < 90000) { s_alerts.swap(now); return; }              // settling after a restart: just note what's there
  for (auto& kv : now) if (!s_alerts.count(kv.first))
    evLog(EV_ALERT, "", (kv.second.level == Level::Alarm ? "ALARM: " : "Warning: ") + kv.second.text, 0, kv.second.level == Level::Alarm);
  for (auto& kv : s_alerts) if (!now.count(kv.first)) evLog(EV_CLEAR, "", "Cleared: " + kv.second.text);
  s_alerts.swap(now);
}
