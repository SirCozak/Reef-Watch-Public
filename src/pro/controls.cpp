// Reef Watch Pro – on/off controls (see controls.h).
// Rules: hold to confirm; manual off stays off until turned back on; turning back on restores what
// was there before (e.g. heater back to temperature control); while the return pump is off the
// sump items (skimmer, UV, ozone) can't be turned on; a running routine (Coral feeding, Water change...) locks the items it controls.
#include "psram.h"
#include "controls.h"
#include "reef_actions.h"
#include "routines.h"
#include "settings.h"
#include "reef_client.h"
#include "eventlog.h"
#include "fw_update.h"
#include "feeder.h"
#include <Preferences.h>
#include <WiFi.h>
#include <vector>
#include <time.h>

static const char* DOT = " \xC2\xB7 ";

// ---- what the Pro switched off (saved, so the label and the restore survive a restart) ----
#include <map>
static std::map<String, String> s_mem;          // RAM copy of the "manual" flash namespace
static SemaphoreHandle_t s_memMtx = xSemaphoreCreateMutex();
static String memGet(const String& k) {
  xSemaphoreTake(s_memMtx, portMAX_DELAY);
  auto it = s_mem.find(k);
  String v;
  if (it != s_mem.end()) v = it->second;
  else { Preferences p; p.begin("manual", true); v = p.getString(k.c_str(), ""); p.end(); s_mem[k] = v; }
  xSemaphoreGive(s_memMtx);
  return v;
}
static void memSet(const String& k, const String& v) {
  xSemaphoreTake(s_memMtx, portMAX_DELAY);
  s_mem[k] = v;
  Preferences p; p.begin("manual", false); if (v.length()) p.putString(k.c_str(), v); else p.remove(k.c_str()); p.end();
  xSemaphoreGive(s_memMtx);
}

static String lower(String s) { s.toLowerCase(); return s; }
static bool isSumpSocket(const String& name) { String n = lower(name); return n.indexOf("uv") >= 0 || n.indexOf("ozone") >= 0; }
static bool isHeater(const String& name) { return lower(name).indexOf("heat") >= 0; }
static String modeText(const String& m) {
  if (m == "on") return "On";
  if (m == "off") return "Off";
  if (m == "sensor") return "Auto (probe)";
  if (m == "schedule") return "Schedule";
  if (m == "disabled") return "Disabled";
  return m.length() ? m : String("--");
}
static String w(float v) { return isnan(v) ? String("") : String(DOT) + String((int)lroundf(v)) + " W"; }

// The last rows built, so a fire can find what the key refers to
struct Target { String key, ip, name, mode, prevMode; int kind = 0, num = 0; bool off = false; };
enum { K_SOCKET = 1, K_PUMP, K_DEV, K_ATO_RESUME, K_SKIM_RESUME, K_ROUTINE, K_PROBE, K_RETURN_ON, K_MAT_RESUME, K_MAT_ADVANCE, K_MAT_NEWROLL, K_ATO_REFILL, K_DOSE_HEAD, K_DOSE_ALL, K_DOSE_KIT, K_FW, K_FEEDER, K_DOSE_FILL };
// Every button seen on any control page, by key. It used to hold 16 and silently dropped any further
// buttons, so after visiting a few pages a button (e.g. Reservoir refilled) could not be found and the
// screen said "Could not send - check Wi-Fi". Now large enough for every page, and if it ever fills the
// oldest entry makes room (the button being pressed is always on the page just drawn, so always kept).
static constexpr int TGT_MAX = 96;
static Target* tgtArr() { static Target* a = psNewArray<Target>(TGT_MAX); return a; }   // in PSRAM
#define s_tgt tgtArr()
static int s_nt = 0;
static void addTgt(const Target& t) {
  for (int i = 0; i < s_nt; i++) if (s_tgt[i].key == t.key) { s_tgt[i] = t; return; }
  if (s_nt == TGT_MAX) { for (int i = 1; i < TGT_MAX; i++) s_tgt[i - 1] = s_tgt[i]; s_nt--; }
  s_tgt[s_nt++] = t;
}
static String s_fireErr;
const String& controlsLastError() { return s_fireErr; }

static bool returnPaused(const ReefState& s, int* retNo = nullptr) {
  for (int i = 0; i < 2; i++) { const RunPump& p = s.run.pumps[i];
    if (p.present && p.type == "return") { if (retNo) *retNo = i + 1; return !p.scheduleEnabled; } }
  return false;
}

// feedback for the row that was just used
static void applyResult(CtlRow& r) {
  const ActionStatus& a = actionStatus();
  if (a.key != r.key) return;
  if (a.state == ActionState::Sending) { r.state = "Sending..."; r.enabled = false; r.caution = false; }
  else if (a.state == ActionState::Failed && millis() - a.finishedMs < 15000) { r.state = "Didn't work (device replied " + String(a.httpCode) + ")"; r.caution = true; }
}

static void deviceRow(CtlRow* out, int& n, const String& key, const String& name, const DeviceMeta& d,
                      const String& mode, const String& ip) {
  if (!d.configured || n >= CTL_MAX) return;
  CtlRow& r = out[n++];
  bool off = mode == "off";
  bool mine = memGet(key).length() > 0;
  r.key = key; r.name = name;
  if (!d.online) { r.state = "Offline"; r.btn = "Turn off"; r.enabled = false; r.tone = Tone::Disabled; }
  else if (routineLocks(key)) { RoutineStatus rt = routineStatus(); r.state = rt.name + " running"; r.btn = off ? "Turn on" : "Turn off"; r.enabled = false; r.tone = Tone::Disabled; }
  else {
    r.state = off ? (mine ? String("Off") + DOT + "switched off from Reef Watch" : String("Off")) : (mode.length() ? "Running" + String(DOT) + mode : String("Running"));
    r.caution = off;
    r.btn = off ? "Turn on" : "Turn off"; r.tone = off ? Tone::On : Tone::Off; r.enabled = true;
  }
  Target t; t.key = key; t.kind = K_DEV; t.ip = ip; t.off = off; t.name = name; addTgt(t);
  applyResult(r);
}


// ---- manual doses (Dosing dial) ----------------------------------------------------------------------
// One amount per head, picked with - / +. "Keep in ratio" (on by default, for 4-part programs) keeps the
// amounts in the same ratio as the heads' daily doses: change one and the others follow, and Dose all
// sends them one after another with the ReefDose's own wait between heads (10 min by default).
// Safety: a manual dose is never more than that head's daily dose (10 ml if the daily dose is unknown).
struct ManualDose { float ml[4] = {0, 0, 0, 0}; bool ratio = true; bool loaded = false; };
static ManualDose s_md[2];
static float s_daily[2][4];                    // last daily doses seen, for ratio and cap
struct DoseQueue { volatile bool active = false, cancel = false; int which = 0; float ml[4]; int next = -1;
                   long nextAt = -1;           // seconds since local midnight the next head is due, -1 = sending now
                   String problem; uint32_t endedMs = 0; int lastHead = -1;
                   uint32_t lastUnix = 0;      // when the last manual dose went in (unix), for the 10 min gap
                   float done[4] = {0, 0, 0, 0};
                   float baseManual[4] = {0, 0, 0, 0};  // ReefDose's manual total per head when the queue started
                   bool  sentByUs[4] = {false, false, false, false};
                   int   firstHead = 0; };            // the part dosed first (Part 1 in ratio mode); never skipped
static DoseQueue s_q;
static const long GAP_S = 600;                 // at least 10 min between any two doses (manual or scheduled)
static float r1(float v) { return roundf(v * 10.f) / 10.f; }
static float capOf(int w, int h) { float d = s_daily[w][h]; return (d > 0) ? d : 10.f; }
static void mdLoad(int w) {
  if (s_md[w].loaded) return;
  Preferences p; p.begin("mdose", true);
  s_md[w].ratio = p.getBool(("r" + String(w)).c_str(), true);
  for (int h = 0; h < 4; h++) s_md[w].ml[h] = p.getFloat(("m" + String(w) + String(h)).c_str(), 0);
  p.end(); s_md[w].loaded = true;
}
static void mdSave(int w) {
  Preferences p; p.begin("mdose", false);
  p.putBool(("r" + String(w)).c_str(), s_md[w].ratio);
  for (int h = 0; h < 4; h++) p.putFloat(("m" + String(w) + String(h)).c_str(), s_md[w].ml[h]);
  p.end();
}
// set head h to v and, in ratio mode, every other head in proportion (all within their caps)
static void mdSet(int w, int h, float v) {
  ManualDose& m = s_md[w];
  v = constrain(v, 0.5f, capOf(w, h));
  if (!m.ratio || !(s_daily[w][h] > 0)) { m.ml[h] = r1(v); return; }
  float k = v / s_daily[w][h];
  for (int j = 0; j < 4; j++) if (s_daily[w][j] > 0) k = min(k, capOf(w, j) / s_daily[w][j]);
  for (int j = 0; j < 4; j++) m.ml[j] = s_daily[w][j] > 0 ? max(0.1f, r1(k * s_daily[w][j])) : m.ml[j];
}
static String mlTxt(float v) { return (fabsf(v - roundf(v)) < 0.05f) ? String((int)roundf(v)) + " ml" : String(v, 1) + " ml"; }

static long nowSec() { struct tm t; if (!getLocalTime(&t, 50)) return -1; return t.tm_hour * 3600L + t.tm_min * 60 + t.tm_sec; }
static String hhmm(long sec) { sec %= 86400; char b[8]; snprintf(b, sizeof b, "%02ld:%02ld", sec / 3600, (sec / 60) % 60); return b; }
// The ReefDose's own schedule for the rest of today (/dosing-queue: "time" = seconds since local midnight)
struct DoseSched { bool ok = false; std::vector<long> times; bool manual[4] = {false, false, false, false}; };
static DoseSched doseSchedule(const String& ip) {
  DoseSched r; int code = 0;
  String b = reefHttpGet(ip, "/dosing-queue", code, 6000);
  if (code != 200) return r;                           // couldn't read it: the caller waits, never assumes free
  JsonDocument doc;
  if (deserializeJson(doc, b.c_str()) || !doc.is<JsonArray>()) return r;
  for (JsonObject e : doc.as<JsonArray>()) {
    r.times.push_back(e["time"] | 0L);
    String type = e["dose_type"] | "", head = e["head"] | "";
    int h = head.length() >= 2 ? head.substring(1).toInt() - 1 : -1;   // "P1".."P4"
    if (type == "Manual" && h >= 0 && h < 4) r.manual[h] = true;
  }
  r.ok = true;
  return r;
}
// earliest time >= from that is at least GAP_S away from every scheduled dose
static long freeSlot(const std::vector<long>& sched, long from) {
  long t = from;
  for (bool moved = true; moved; ) { moved = false;
    for (long b : sched) if (labs(b - t) < GAP_S) { t = b + GAP_S; moved = true; } }
  return t;
}

// Manual doses go in one at a time, each in a gap of the ReefDose's own schedule at least 10 min from
// any scheduled dose and from the previous manual dose, so the scheduled doses are never moved or
// crowded and two parts never meet in the tank. The schedule is read again just before each dose.
// The queue is saved to flash before anything is sent and after every dose, so a restart (power cut,
// firmware update) carries on with the parts still to go instead of losing or repeating them.
static void qSave() {
  Preferences pr; pr.begin("mdose", false);
  pr.putBool("qa", s_q.active && !s_q.cancel); pr.putInt("qw", s_q.which); pr.putULong("ql", s_q.lastUnix);
  for (int h = 0; h < 4; h++) { pr.putFloat(("q" + String(h)).c_str(), s_q.ml[h]); pr.putFloat(("b" + String(h)).c_str(), s_q.baseManual[h]); }
  pr.putInt("qf", s_q.firstHead);
  pr.end();
}
#include <ArduinoJson.h>
static String doseIp(int w) { return w ? g_settings.ipDose2 : g_settings.ipDose; }
// read the ReefDose's state now (works whether or not the Dosing dial is open)
static bool doseReadyNow(int w) {
  static ReefState& st = *psNew<ReefState>();                                     // only the queue task uses this
  reefStateCopyInto(st);
  const DoseState& d = w ? st.dose2 : st.dose;
  return d.configured && d.online && d.mode == "auto" && !routineLocks(w ? "dev:dose2" : "dev:dose");
}
// has the ReefDose's manual total for this head gone up since the queue started (dosed by itself)?
static bool manualRoseNow(int w, int h) {
  static ReefState& st = *psNew<ReefState>(); reefStateCopyInto(st);
  const DoseState& d = w ? st.dose2 : st.dose;
  float m = d.heads[h].manualTodayMl;
  return !isnan(m) && m > s_q.baseManual[h] + 0.05f;
}
static uint32_t unixNow() { time_t t = time(nullptr); return t > 1700000000 ? (uint32_t)t : 0; }

static void doseQueueTask(void*) {
  DoseQueue& q = s_q;
  int w = q.which; String ip = doseIp(w);
  for (int h = 0; h < 4 && !q.cancel; h++) {
    if (!(q.ml[h] > 0)) continue;
    q.next = h; q.lastHead = h;
    bool skipped = false;
    for (;;) {                                             // wait for a free slot (re-checked before sending)
      long now = nowSec(); uint32_t un = unixNow();
      if (now < 0 || !un) { vTaskDelay(pdMS_TO_TICKS(5000)); continue; }    // clock not set yet: wait
      long last = q.lastUnix ? now - (long)(un - q.lastUnix) : -100000;   // last manual dose, same time scale
      DoseSched sch = doseSchedule(ip);
      if (!sch.ok) { vTaskDelay(pdMS_TO_TICKS(30000)); continue; }      // schedule unreadable: wait, try again
      if (h != q.firstHead && sch.manual[h]) { skipped = true; break; }   // the ReefDose queued this part itself
      long t = freeSlot(sch.times, max(now, last + GAP_S));
      q.nextAt = t;
      if (t <= now + 1) break;                             // free now
      uint32_t until = millis() + (uint32_t)min<long>(t - now, 120) * 1000;   // look again at least every 2 min
      while (!q.cancel && (int32_t)(millis() - until) < 0) vTaskDelay(pdMS_TO_TICKS(500));
      if (q.cancel) break;
    }
    if (q.cancel) break;
    if (!skipped && h != q.firstHead && manualRoseNow(w, h)) skipped = true;   // the ReefDose dosed it itself
    if (skipped) {
      evLog(EV_DOSE, w ? "ReefDose 2" : "ReefDose", "head " + String(h + 1) + " already dosed or queued by the ReefDose - not sent again", 1);
      q.ml[h] = 0; qSave(); continue;
    }
    if (!doseReadyNow(w)) { q.problem = "stopped: ReefDose not running"; break; }
    q.nextAt = -1;
    bool ok = false; int code = 0;
    for (int t = 0; t < 3 && !ok; t++) { ok = rwDoseManual(ip, h + 1, q.ml[h], code); if (!ok) vTaskDelay(pdMS_TO_TICKS(3000)); }
    Serial.printf("[dose] head %d %.1f ml -> %s (%d)\n", h + 1, q.ml[h], ok ? "ok" : "FAILED", code);
    evLog(EV_DOSE, w ? "ReefDose 2" : "ReefDose", "manual dose head " + String(h + 1) + " " + String(q.ml[h], 1) + " ml" + (ok ? String("") : " - FAILED (" + String(code) + ")"), 1);
    if (!ok) { q.problem = "head " + String(h + 1) + " didn't dose (" + String(code) + ")"; break; }
    q.lastUnix = unixNow(); q.done[h] = q.ml[h]; q.ml[h] = 0;   // done: never sent twice, even after a restart
    qSave();
    reefClientPollSoon(5000);
  }
  if (q.cancel && q.problem.isEmpty()) { q.problem = "cancelled"; evLog(EV_DOSE, w ? "ReefDose 2" : "ReefDose", "manual doses cancelled", 1); }
  else if (q.problem.isEmpty()) q.problem = "done";
  else evLog(EV_DOSE, w ? "ReefDose 2" : "ReefDose", "manual doses " + q.problem, 1, true);
  for (int h = 0; h < 4; h++) { if (q.done[h] > 0) q.ml[h] = q.done[h]; q.done[h] = 0; }   // rows show what was dosed
  q.next = -1; q.endedMs = millis(); q.active = false;
  qSave();
  vTaskDelete(nullptr);
}
static bool doseQueueGo() {
  s_q.active = true; qSave();
  if (xTaskCreatePinnedToCore(doseQueueTask, "dosequeue", 6144, nullptr, 1, nullptr, 0) != pdPASS) { s_q.active = false; qSave(); return false; }
  return true;
}
static bool doseQueueStart(int w, const float ml[4]) {
  if (s_q.active || !doseReadyNow(w)) return false;
  s_q.which = w; s_q.cancel = false; s_q.problem = ""; s_q.next = 0; s_q.nextAt = -1;
  bool any = false;
  for (int h = 0; h < 4; h++) { s_q.done[h] = 0; s_q.ml[h] = (ml[h] > 0 && ml[h] <= capOf(w, h) + 0.01f) ? ml[h] : 0; if (s_q.ml[h] > 0) any = true; }
  if (!any) return false;
  s_q.firstHead = 0; while (s_q.firstHead < 3 && !(s_q.ml[s_q.firstHead] > 0)) s_q.firstHead++;
  { static ReefState& st = *psNew<ReefState>(); reefStateCopyInto(st); const DoseState& d = w ? st.dose2 : st.dose;
    for (int h = 0; h < 4; h++) s_q.baseManual[h] = isnan(d.heads[h].manualTodayMl) ? 0 : d.heads[h].manualTodayMl; }
  evLog(EV_DOSE, w ? "ReefDose 2" : "ReefDose", "manual doses queued: " + String(s_q.ml[0], 1) + " / " + String(s_q.ml[1], 1) + " / " +
        String(s_q.ml[2], 1) + " / " + String(s_q.ml[3], 1) + " ml", 1);
  return doseQueueGo();
}
// boot: carry on with a queue that was waiting when the Pro restarted
static void doseResumeTask(void*) {
  vTaskDelay(pdMS_TO_TICKS(45000));                        // let the clock set and the devices be read first
  Preferences pr; pr.begin("mdose", true);
  bool a = pr.getBool("qa", false); int w = pr.getInt("qw", 0); uint32_t lu = pr.getULong("ql", 0);
  float ml[4]; bool any = false;
  float base[4];
  for (int h = 0; h < 4; h++) { ml[h] = pr.getFloat(("q" + String(h)).c_str(), 0); base[h] = pr.getFloat(("b" + String(h)).c_str(), 0); if (ml[h] > 0) any = true; }
  int first = pr.getInt("qf", -1);
  pr.end();
  if (!s_q.active) s_q.lastUnix = lu;                      // the 10 min gap also holds across a restart
  if (a && any && !s_q.active && w >= 0 && w <= 1) {
    s_q.which = w; s_q.cancel = false; s_q.problem = ""; s_q.next = 0; s_q.nextAt = -1; s_q.lastUnix = lu;
    for (int h = 0; h < 4; h++) { s_q.ml[h] = ml[h]; s_q.done[h] = 0; s_q.baseManual[h] = base[h]; }
    s_q.firstHead = first;                                  // already sent before the restart: -1 = none left to protect
    evLog(EV_DOSE, w ? "ReefDose 2" : "ReefDose", "manual doses carried on after a restart", 1);
    doseQueueGo();
  } else if (a) { Preferences p2; p2.begin("mdose", false); p2.putBool("qa", false); p2.end(); }
  vTaskDelete(nullptr);
}
// For the alerts: switched off by Reef Watch (a Pro button, remembered until turned back on, or a routine
// that is running) stays amber; switched off by anything else is a red alarm.
static bool offByUs(const String& key) { return routineLocks(key) || memGet(key).length() > 0; }
void controlsStart() { g_offByReefWatch = offByUs; xTaskCreatePinnedToCore(doseResumeTask, "doseresume", 4096, nullptr, 1, nullptr, 0); }

// ---- put things back after a network drop ---------------------------------------------------------------
// Some ReefBeat devices switch themselves off just after losing and regaining their connection (seen with the
// ReefDose and a ReefLED after router restarts, while they reconnected to the ReefBeat cloud). Within 10
// minutes of an item coming back online or its ReefBeat cloud connection changing, an off that neither Reef
// Watch nor a routine made is put back the way it was. At most twice per item an hour; after that it is left
// off with its red alarm. Settings page: autoRestore (on by default).
struct Guard { bool seen = false, online = false, cloudKnown = false, cloud = false, wasOff = false, pending = false, decided = false;
               String mode; uint32_t backAt = 0, t1 = 0, t2 = 0, noteUntil = 0, offAt = 0; uint8_t page = 0; String name; };
static std::map<String, Guard> s_guard;
static const uint32_t GUARD_WIN = 600000UL, NOTE_MS = 600000UL;
// Any item dropping off or coming back counts as a network drop for all of them: a device can switch itself off
// after a short Wi-Fi blip that happened between two polls, so it never looked offline itself (seen 1.0.67).
static uint32_t s_blipAt = 0;
static void guardStep(const String& key, const String& name, uint8_t page, bool online, int cloudBit, const ReefState& s,
                      bool off, const String& mode, std::function<bool(int&)> restore) {
  Guard& g = s_guard[key];
  uint32_t now = millis();
  bool known = cloudBit >= 0 && (((s.cloudOn | s.cloudOff) >> cloudBit) & 1);
  bool cloud = cloudBit >= 0 && ((s.cloudOn >> cloudBit) & 1);
  g.name = name; g.page = page;
  if (!g.seen) { g.seen = true; g.online = online; g.cloudKnown = known; g.cloud = cloud; g.wasOff = off; g.decided = true; if (!off) g.mode = mode; return; }
  if (online != g.online) { s_blipAt = now; if (online) g.backAt = now; }   // dropped off / back on the network
  if (known && g.cloudKnown && cloud != g.cloud) g.backAt = now;   // ReefBeat cloud connection changed
  g.online = online; if (known) { g.cloudKnown = true; g.cloud = cloud; }
  if (!online) return;
  if (!off) { if (mode.length()) g.mode = mode; g.wasOff = false; g.pending = false; g.decided = false; return; }
  if (!g.wasOff) { g.wasOff = true; g.offAt = now; g.decided = false; }   // it has just gone off
  if (!g.decided) {          // a drop up to 10 min before it went off, or one noticed up to 2 min after (same blip)
    bool recent = (g.backAt && now - g.backAt < GUARD_WIN) || (s_blipAt && now - s_blipAt < GUARD_WIN && s_blipAt + GUARD_WIN > g.offAt);
    if (recent || now - g.offAt > 120000UL) {
      g.decided = true;
      bool budget = !(g.t1 && g.t2 && now - g.t1 < 3600000UL && now - g.t2 < 3600000UL);
      g.pending = recent && g_settings.autoRestore && !offByUs(key) && budget;
      if (recent && !g.pending && !offByUs(key))
        evLog(EV_COMMAND, name, g_settings.autoRestore ? String("switched off again after a network drop - left off (already put back twice this hour)")
                                                       : String("switched off after a network drop - not put back (turned off on the settings page)"), 1, true);
    }
  }
  if (!g.pending) return;
  if (now - g.offAt > GUARD_WIN || offByUs(key)) { g.pending = false; return; }   // too late, or Reef Watch is now in charge of it
  if (actionStatus().state == ActionState::Sending) return;       // another command is going out: next time
  if (!actionRun("restore:" + key, name + " back on (it switched off after a network drop)", restore)) return;   // busy: try again
  g.pending = false; g.t2 = g.t1; g.t1 = now; g.noteUntil = now + NOTE_MS;
}
void controlsGuard(const ReefState& s) {
  // Reef Watch Pro's own Wi-Fi coming back counts as a network drop too: a router or Wi-Fi restart drops
  // everything at once, and while the Pro itself is off the network it can't see the devices drop (1.0.71)
  { static bool was = true; bool now = WiFi.isConnected(); if (now && !was) s_blipAt = millis(); was = now; }
  for (int i = 0; i < 2; i++) {
    const LedState& l = s.led[i];
    if (l.configured) { String ip = i ? g_settings.ipLed2 : g_settings.ipLed1;
      guardStep("dev:led" + String(i), "ReefLED " + String(i + 1), PG_LED, l.online, CLOUD_LED1 + i, s, l.mode == "off", l.mode,
                [ip](int& c) { return rwDeviceOff(ip, false, c); }); }
    const WaveState& w = s.wave[i];
    if (w.configured) { String ip = i ? g_settings.ipWave2 : g_settings.ipWave1;
      guardStep("dev:wave" + String(i), "ReefWave " + String(i + 1), PG_WAVE, w.online, CLOUD_WAVE1 + i, s, w.mode == "off", w.mode,
                [ip](int& c) { return rwDeviceOff(ip, false, c); }); }
    const DoseState& d = i ? s.dose2 : s.dose;
    if (d.configured) { String ip = doseIp(i);
      guardStep(i ? "dev:dose2" : "dev:dose", i ? "ReefDose 2" : "ReefDose", i ? PG_DOSE2 : PG_DOSE, d.online, i ? CLOUD_DOSE2 : CLOUD_DOSE, s,
                d.mode == "off", d.mode, [ip](int& c) { return rwDeviceOff(ip, false, c); }); }
    const RunPump& p = s.run.pumps[i];
    if (s.run.configured && p.present) { int n = i + 1;
      String nm = p.name.length() ? p.name : (p.type == "return" ? String("Return pump") : String("Skimmer"));
      guardStep("pump" + String(n), nm, PG_RUN, s.run.online, CLOUD_RUN, s, !p.scheduleEnabled, String("on"),
                [n](int& c) { return rwPumpRun(n, true, c); }); }
  }
  if (s.mat.configured) { String ip = g_settings.ipMat;
    guardStep("dev:mat", "ReefMat", PG_MAT, s.mat.online, CLOUD_MAT, s, s.mat.mode == "off", s.mat.mode, [ip](int& c) { return rwDeviceOff(ip, false, c); }); }
  if (s.ato.configured) { String ip = g_settings.ipAto;
    guardStep("dev:ato", "ReefATO+", PG_ATO, s.ato.online, CLOUD_ATO, s, s.ato.mode == "off", s.ato.mode, [ip](int& c) { return rwDeviceOff(ip, false, c); }); }
  if (s.power.configured) for (int i = 0; i < s.power.count && i < 8; i++) {
    const PowerSocket& so = s.power.sockets[i];
    if (!so.present || so.number < 0 || !so.name.length() || so.name.startsWith("Socket")) continue;
    String key = "sock" + String(so.number); int num = so.number; String nm = so.name;
    String back = s_guard[key].mode.length() && s_guard[key].mode != "off" ? s_guard[key].mode : (so.prevMode.length() && so.prevMode != "off" ? so.prevMode : String("on"));
    guardStep(key, nm, PG_POWER, s.power.online, CLOUD_POWER, s, so.mode == "off", so.mode,
              [num, back, nm](int& c) { return rwSocketMode(num, back, nm, c); });
  }
}
// an amber note for 10 minutes after something was put back, so it isn't missed
void controlsAddNotes(std::vector<Alert>& v) {
  uint32_t now = millis();
  for (auto& kv : s_guard) {
    const Guard& g = kv.second;
    if (!g.noteUntil || (int32_t)(g.noteUntil - now) <= 0 || g.wasOff) continue;
    Alert a; a.level = Level::Warn; a.text = g.name + " put back on";   // after a network drop (the event log says so) a.page = g.page; a.pause = false;
    v.push_back(a);
  }
}
bool controlsHasNotes() {
  uint32_t now = millis();
  for (auto& kv : s_guard) if (kv.second.noteUntil && (int32_t)(kv.second.noteUntil - now) > 0) return true;
  return false;
}

// ---- Refill (ReefDose on the Red Sea 4-part program) ------------------------------------------------
// Sets each head's "container volume" (what the ReefDose counts down) to a full bottle. Pack sizes are
// Red Sea's Complete Reef Care 4-part packs. The Large pack's Part 2 is two 2 L bottles used one at a
// time, so the Large kit sets Part 2 to 2 L and "Part 2 bottle" is for when the second one goes on.
// Sticking: on a 4-part program the ReefDose keeps the parts in ratio, so changing Part 1 can rescale
// the others (Part 1 set to 2 L put Part 2 at 4 L). Part 1 is set first, then the others, then all four
// are read back and any part that moved is set again (up to 3 rounds). Parts a refill doesn't cover are
// put back to what they were before. Each head's settings are read, only container_volume is changed and
// the rest sent back as it was (the same way as the Home Assistant ReefBeat integration).
struct DoseKit { const char* name; const char* sub; int ml[4]; };
static const DoseKit KITS[4] = {
  {"Small kit",     "0.5 \xC2\xB7 1 \xC2\xB7 0.25 \xC2\xB7 0.25 L",            {500, 1000, 250, 250}},
  {"Medium kit",    "1 \xC2\xB7 2 \xC2\xB7 0.5 \xC2\xB7 0.5 L",                {1000, 2000, 500, 500}},
  {"Large kit",     "2 \xC2\xB7 2 \xC2\xB7 1 \xC2\xB7 1 L  (first Part 2 bottle)", {2000, 2000, 1000, 1000}},
  {"Part 2 bottle", "Second 2 L bottle \xC2\xB7 Part 2 only",                  {-1, 2000, -1, -1}},
};
static bool s_refill = false;
static String s_refillWhy;                        // why the last refill didn't go through (for the row)
void controlsSetRefill(bool on) { s_refill = on; }
bool controlsRefill() { return s_refill; }
static bool fourPart(const DoseState& d) {
  if (!d.configured || !d.bundled) return false;
  for (int h = 0; h < 4; h++) if (!d.heads[h].present) return false;
  return true;
}
// Refill: Red Sea 4-part kits for a 4-part program, otherwise one row per head with the new bottle's size
static bool anyHead(const DoseState& d) { if (!d.configured) return false; for (auto& h : d.heads) if (h.present) return true; return false; }
bool controlsHasRefill(int page, const ReefState& s) {
  return (page == PG_DOSE && anyHead(s.dose)) || (page == PG_DOSE2 && anyHead(s.dose2));
}
static const int FILL_ML[] = {250, 500, 1000, 2000, 5000};
static int s_fillMl[2][4] = {{0}};                // size picked for each head's next bottle (0 = its bottle size)
static int fillMl(int w, int h) {
  int v = s_fillMl[w][h] ? s_fillMl[w][h] : g_settings.doseBottleMl[w * 4 + h];
  return v > 0 ? v : 1000;
}
static String sizeTxt(int ml) { return ml >= 1000 && ml % 1000 == 0 ? String(ml / 1000) + " L" : ml >= 1000 ? String(ml / 1000.f, 1) + " L" : String(ml) + " ml"; }
static bool doseReadLevels(const String& ip, float out[4]) {
  bool all = true;
  for (int h = 0; h < 4; h++) {
    out[h] = NAN; int c = 0;
    String b = reefHttpGet(ip, "/head/" + String(h + 1) + "/settings", c, 6000);
    JsonDocument d;
    if (c != 200 || deserializeJson(d, b) || !d["container_volume"].is<float>()) { all = false; continue; }
    out[h] = d["container_volume"].as<float>();
  }
  return all;
}
static int dosePutLevel(const String& ip, int h, int ml, bool bundled) {
  int c = 0;
  String path = "/head/" + String(h + 1) + "/settings";
  String b = reefHttpGet(ip, path, c, 6000);
  if (c != 200) return c ? c : -1;
  JsonDocument d;
  if (deserializeJson(d, b) || !d.is<JsonObject>()) return -2;
  d["container_volume"] = ml;
  if (bundled) { d.remove("supplement"); d.remove("is_food_head"); d.remove("food_delay"); }   // as the app does
  String out; serializeJson(d, out);
  return rwPut(ip, path, out);
}
static bool doseRefillRun(int w, int kit, int& code) {
  const char* dev = w ? "ReefDose 2" : "ReefDose";
  String ip = doseIp(w);
  bool bundled;
  { static ReefState& st = *psNew<ReefState>(); reefStateCopyInto(st); bundled = (w ? st.dose2 : st.dose).bundled; }
  float before[4], now[4];
  if (!doseReadLevels(ip, before)) { code = -1; s_refillWhy = "Couldn't read the ReefDose - try again"; return false; }
  int want[4];
  for (int h = 0; h < 4; h++) want[h] = KITS[kit].ml[h] >= 0 ? KITS[kit].ml[h] : (int)lroundf(before[h]);
  bool todo[4]; for (int h = 0; h < 4; h++) todo[h] = KITS[kit].ml[h] >= 0;
  bool good = false;
  for (int round = 0; round < 4 && !good; round++) {
    for (int h = 0; h < 4; h++) {                          // Part 1 first, then 2, 3, 4
      if (!todo[h]) continue;
      code = dosePutLevel(ip, h, want[h], bundled);
      if (code < 200 || code >= 300) { s_refillWhy = "Part " + String(h + 1) + " not accepted (device replied " + String(code) + ")"; return false; }
      vTaskDelay(pdMS_TO_TICKS(600));
    }
    vTaskDelay(pdMS_TO_TICKS(2500));                       // let the ReefDose settle, then check every part
    if (!doseReadLevels(ip, now)) { code = -1; s_refillWhy = "Couldn't read the ReefDose back - check it"; return false; }
    good = true;
    for (int h = 0; h < 4; h++) { todo[h] = fabsf(now[h] - want[h]) > 1.0f; if (todo[h]) good = false; }
    if (!good) {
      String moved; for (int h = 0; h < 4; h++) if (todo[h]) moved += " P" + String(h + 1) + "=" + String((int)lroundf(now[h]));
      Serial.printf("[refill] round %d: still wrong:%s\n", round + 1, moved.c_str());
      if (round == 3) { int h = 0; while (h < 3 && !todo[h]) h++;
        s_refillWhy = "Didn't stick \xC2\xB7 Part " + String(h + 1) + " is " + String((int)lroundf(now[h])) + " ml - try again"; }
    }
  }
  if (!good) { code = -3; evLog(EV_DOSE, dev, String(KITS[kit].name) + " refill didn't stick - check the levels in ReefBeat", 1, true); return false; }
  code = 200;
  settingsLock();                                          // the dial ring starts full again
  for (int h = 0; h < 4; h++) if (KITS[kit].ml[h] > 0) g_settings.doseBottleMl[w * 4 + h] = KITS[kit].ml[h];
  settingsSave();
  settingsUnlock();
  struct L { int w; float v[4]; } l{w, {now[0], now[1], now[2], now[3]}};
  reefStateUpdate([](ReefState& s, void* p) { L* x = (L*)p; DoseState& d = x->w ? s.dose2 : s.dose;
    for (int h = 0; h < 4; h++) d.heads[h].containerMl = x->v[h]; }, &l);
  evLog(EV_DOSE, dev, String("refilled: ") + KITS[kit].name + " - " + String((int)now[0]) + " / " + String((int)now[1]) + " / " +
        String((int)now[2]) + " / " + String((int)now[3]) + " ml", 1);
  return true;
}
static bool headFillRun(int w, int h, int& code) {
  const char* dev = w ? "ReefDose 2" : "ReefDose";
  String ip = doseIp(w);
  int ml = fillMl(w, h);
  bool bundled; String nm;
  { static ReefState& st = *psNew<ReefState>(); reefStateCopyInto(st); const DoseState& d = w ? st.dose2 : st.dose;
    bundled = d.bundled; nm = d.heads[h].name.length() ? d.heads[h].name : "Head " + String(h + 1); }
  float now[4];
  for (int round = 0; round < 3; round++) {
    code = dosePutLevel(ip, h, ml, bundled);
    if (code < 200 || code >= 300) { s_refillWhy = "Not accepted (device replied " + String(code) + ")"; return false; }
    vTaskDelay(pdMS_TO_TICKS(2000));
    if (!doseReadLevels(ip, now) && isnan(now[h])) { code = -1; s_refillWhy = "Couldn't read the ReefDose back - check it"; return false; }
    if (fabsf(now[h] - ml) <= 1.0f) {
      code = 200;
      settingsLock(); g_settings.doseBottleMl[w * 4 + h] = ml; settingsSave(); settingsUnlock();   // the ring uses this size now
      s_fillMl[w][h] = 0;
      struct L { int w, h; float v; } l{w, h, now[h]};
      reefStateUpdate([](ReefState& s, void* p) { L* x = (L*)p; (x->w ? s.dose2 : s.dose).heads[x->h].containerMl = x->v; }, &l);
      evLog(EV_DOSE, dev, nm + " refilled - " + sizeTxt(ml) + " bottle", 1);
      return true;
    }
  }
  code = -3; s_refillWhy = "Didn't stick \xC2\xB7 reads " + String((int)lroundf(now[h])) + " ml - try again";
  evLog(EV_DOSE, dev, nm + " refill didn't stick - check the level in ReefBeat", 1, true);
  return false;
}
static void headRefillRows(CtlRow* out, int& n, int w, const DoseState& d) {
  String key = w ? "dev:dose2" : "dev:dose";
  auto hn = [&](int h) { const String& l = g_settings.doseLabel[w * 4 + h];
    return l.length() ? l : d.heads[h].name.length() ? d.heads[h].name : "Head " + String(h + 1); };
  if (n < CTL_MAX) {                                        // what's in the bottles now
    CtlRow& r = out[n++];
    r.key = "dleft" + String(w); r.name = "Left now";
    String v;
    for (int h = 0; h < 4; h++) if (d.heads[h].present)
      v += (v.length() ? String(DOT) : String("")) + hn(h) + " " + (isnan(d.heads[h].containerMl) ? String("--") : String((int)lroundf(d.heads[h].containerMl)));
    r.state = d.online ? v + " ml" : String("Offline");
  }
  bool locked = routineLocks(key), dosing = s_q.active && s_q.which == w;
  const ActionStatus& a = actionStatus();
  for (int h = 0; h < 4 && n < CTL_MAX; h++) {
    if (!d.heads[h].present) continue;
    CtlRow& r = out[n++];
    r.kind = 1; r.value = sizeTxt(fillMl(w, h));
    r.key = "dfill" + String(w) + String(h); r.name = hn(h); r.btn = "Hold 2 s"; r.holdMs = 2000;
    r.enabled = d.online && !locked && !dosing;
    r.tone = r.enabled ? Tone::Warn : Tone::Disabled;
    r.state = !d.online ? String("Offline") : locked ? String("Routine running") : dosing ? String("Manual dose in progress") : String("new bottle");
    if (a.key == r.key && millis() - a.finishedMs < 60000) {
      if (a.state == ActionState::Done) { r.state = String("Done") + DOT + "set to " + sizeTxt(fillMl(w, h)); r.good = true; }
      else if (a.state == ActionState::Failed && s_refillWhy.length()) { r.state = s_refillWhy; r.caution = true; }
    }
    Target t; t.key = r.key; t.kind = K_DOSE_FILL; t.num = w * 10 + h; addTgt(t);
    if (a.state == ActionState::Sending || (a.state == ActionState::Failed && s_refillWhy.isEmpty())) applyResult(r);
  }
}
static void doseRefillRows(CtlRow* out, int& n, int w, const DoseState& d) {
  String key = w ? "dev:dose2" : "dev:dose";
  if (n < CTL_MAX) {                                        // what's in the bottles now
    CtlRow& r = out[n++];
    r.key = "dleft" + String(w); r.name = "Left now";
    String v; for (int h = 0; h < 4; h++) v += (h ? String(DOT) : String("")) + (isnan(d.heads[h].containerMl) ? String("--") : String((int)lroundf(d.heads[h].containerMl)));
    r.state = d.online ? "Part 1-4:  " + v + " ml" : String("Offline");
  }
  bool locked = routineLocks(key), dosing = s_q.active && s_q.which == w;
  const ActionStatus& a = actionStatus();
  for (int k = 0; k < 4 && n < CTL_MAX; k++) {
    CtlRow& r = out[n++];
    r.key = "drefill" + String(w) + String(k); r.name = KITS[k].name; r.btn = "Hold 2 s"; r.holdMs = 2000;
    r.enabled = d.online && fourPart(d) && !locked && !dosing;
    r.tone = r.enabled ? Tone::Warn : Tone::Disabled;
    r.state = !d.online ? String("Offline") : locked ? String("Routine running") : dosing ? String("Manual dose in progress") : String(KITS[k].sub);
    if (a.key == r.key && millis() - a.finishedMs < 60000) {
      if (a.state == ActionState::Done) { r.state = k == 3 ? String("Done") + DOT + "Part 2 set to 2 L" : String("Done") + DOT + "all 4 parts set to full"; r.good = true; }
      else if (a.state == ActionState::Failed && s_refillWhy.length()) { r.state = s_refillWhy; r.caution = true; }
    }
    Target t; t.key = r.key; t.kind = K_DOSE_KIT; t.num = w * 10 + k; addTgt(t);
    if (a.state == ActionState::Sending || (a.state == ActionState::Failed && s_refillWhy.isEmpty())) applyResult(r);
  }
}

static void doseRows(CtlRow* out, int& n, int w, const DoseState& d, const String& ip) {
  const char* key = w ? "dev:dose2" : "dev:dose";
  deviceRow(out, n, key, w ? "ReefDose 2" : "ReefDose", d, d.mode, ip);
  if (!d.configured || !d.online) return;
  mdLoad(w);
  bool locked = routineLocks(key);
  int heads = 0;
  for (int h = 0; h < 4; h++) { s_daily[w][h] = d.heads[h].present ? d.heads[h].dailyMl : NAN; if (d.heads[h].present) heads++; }
  ManualDose& m = s_md[w];
  bool four = d.bundled && heads > 1;                      // "Keep in ratio" only for a 4-part program
  if (!four) m.ratio = false;
  bool any = false; for (int h = 0; h < 4; h++) if (m.ml[h] > 0) any = true;
  if (!any) { int h0 = 0; while (h0 < 3 && !(s_daily[w][h0] > 0)) h0++; mdSet(w, h0, 1.0f); if (!m.ratio) for (int h = 0; h < 4; h++) if (!(m.ml[h] > 0)) m.ml[h] = 1.0f; }
  bool qMine = s_q.active && s_q.which == w;
  bool busy = qMine || (s_q.active && s_q.which != w);
  String why = locked ? String("Routine running") : d.mode != "auto" ? String("ReefDose is off") : String("");

  if (four && n < CTL_MAX) {                               // tick box: keep in ratio, and Dose all
    CtlRow& r = out[n++];
    r.kind = 2; r.checked = m.ratio;
    r.key = "dratio" + String(w); r.name = "Keep in ratio";
    float tot = 0; for (int h = 0; h < 4; h++) if (d.heads[h].present) tot += m.ml[h];
    if (qMine) {
      r.btn = "Cancel"; r.enabled = true; r.tone = Tone::Off; r.caution = true;
      String nm = s_q.next >= 0 && d.heads[s_q.next].name.length() ? d.heads[s_q.next].name : "head " + String(s_q.next + 1);
      r.state = s_q.nextAt >= 0 ? nm + " at " + hhmm(s_q.nextAt) : "Dosing " + nm + "...";
    } else {
      // ratio on: dosing Part 1 queues the others (no button here); ratio off: Dose all sends the own amounts
      r.btn = m.ratio ? String("") : String("Dose all"); r.enabled = !m.ratio && why.isEmpty() && !busy;
      r.tone = r.enabled ? Tone::On : Tone::Disabled;
      bool recent = s_q.problem.length() && s_q.which == w && millis() - s_q.endedMs < 60000;
      r.state = recent ? "Manual dose " + s_q.problem : why.length() ? why
              : (m.ratio ? "Dose Part 1 - the rest follow" : "Own amounts" + String(DOT) + "total " + mlTxt(tot));
      r.caution = recent;
    }
    Target t; t.key = r.key; t.kind = K_DOSE_ALL; t.num = w; t.off = qMine; addTgt(t);
    applyResult(r);
  }
  for (int h = 0; h < 4 && n < CTL_MAX; h++) {
    const DoseHead& hd = d.heads[h];
    if (!hd.present) continue;
    CtlRow& r = out[n++];
    r.kind = 1; r.value = mlTxt(m.ml[h]);
    r.key = "dhead" + String(w) + String(h);
    const String& lbl = g_settings.doseLabel[w * 4 + h];    // the short label from the settings page, if set
    r.name = lbl.length() ? lbl : hd.name.length() ? hd.name : "Head " + String(h + 1);
    int lead = 0; while (lead < 3 && !(s_daily[w][lead] > 0)) lead++;
    bool leadRow = four && m.ratio && h == lead;               // ratio on: this part's Dose queues every part
    r.btn = "Dose";
    r.enabled = (!m.ratio || leadRow) && why.isEmpty() && !busy;
    r.tone = r.enabled ? Tone::On : Tone::Disabled;
    bool cancelHere = !four && qMine && s_q.next == h;        // no ratio row: cancel from the head's own row
    if (cancelHere) { r.btn = "Cancel"; r.enabled = true; r.tone = Tone::Off; }
    bool queued = qMine && s_q.ml[h] > 0 && h >= s_q.next;
    r.state = queued ? (s_q.next == h ? (s_q.nextAt >= 0 ? "Due " + hhmm(s_q.nextAt) : String("Dosing...")) : String("Queued"))
            : (four && m.ratio && !leadRow) ? String("follows ") + d.heads[lead].name
            : !isnan(hd.dailyMl) ? "of " + mlTxt(hd.dailyMl) + "/day" : String("");
    r.caution = queued;
    if (qMine && s_q.done[h] > 0) { r.state = "Sent " + mlTxt(s_q.done[h]); r.caution = false; }
    if (four && m.ratio && !leadRow && !cancelHere) {        // ratio on: amount set by Part 1, no own controls
      r.kind = 0; r.btn = ""; r.enabled = false;
      r.state = mlTxt(queued ? s_q.ml[h] : m.ml[h]) + String(DOT) + (queued ? r.state : String("follows ") + d.heads[lead].name);
    }
    if (!four && !queued && s_q.which == w && s_q.lastHead == h && s_q.problem.length() && millis() - s_q.endedMs < 60000) {
      r.state = "Manual dose " + s_q.problem; r.caution = s_q.problem != "done"; }
    Target t; t.key = r.key; t.kind = leadRow && !cancelHere ? K_DOSE_ALL : K_DOSE_HEAD; t.num = leadRow && !cancelHere ? w : w * 10 + h;
    t.ip = ip; t.name = r.name; t.off = cancelHere; addTgt(t);
    applyResult(r);
  }
}

void controlsStep(const String& key, int dir) {
  if (key.startsWith("dfill") && key.length() >= 7) {       // refill: the new bottle's size
    int w = key[5] - '0', h = key[6] - '0'; if (w < 0 || w > 1 || h < 0 || h > 3) return;
    int cur = fillMl(w, h), n = sizeof FILL_ML / sizeof FILL_ML[0], i = 0;
    while (i < n - 1 && FILL_ML[i] < cur) i++;               // nearest listed size at or above the current one
    if (FILL_ML[i] != cur && dir > 0) i--;                     // an unlisted size: + goes to the size above it
    i = constrain(i + dir, 0, n - 1);
    s_fillMl[w][h] = FILL_ML[i];
    return;
  }
  if (!key.startsWith("dhead") || key.length() < 7) return;
  int w = key[5] - '0', h = key[6] - '0';
  if (w < 0 || w > 1 || h < 0 || h > 3 || (s_q.active && s_q.which == w)) return;
  float v = s_md[w].ml[h];
  float step = v < 2.0f || (v == 2.0f && dir < 0) ? 0.5f : 1.0f;
  mdSet(w, h, v + dir * step);
  mdSave(w);
}
void controlsToggle(const String& key) {
  if (!key.startsWith("dratio")) return;
  int w = key[6] - '0'; if (w < 0 || w > 1 || (s_q.active && s_q.which == w)) return;
  s_md[w].ratio = !s_md[w].ratio;
  if (s_md[w].ratio) { int h0 = 0; while (h0 < 3 && !(s_daily[w][h0] > 0)) h0++; mdSet(w, h0, s_md[w].ml[h0] > 0 ? s_md[w].ml[h0] : 1.0f); }
  mdSave(w);
}

int controlsRows(int page, const ReefState& s, CtlRow out[CTL_MAX]) {
  int n = 0;
  for (int i = 0; i < CTL_MAX; i++) out[i] = CtlRow();   // start clean: a - / + or tick box must not carry over from another page
  RoutineStatus rt = routineStatus();
  String busy = (rt.name.length() ? rt.name : String("Routine")) + " running";
  int retNo = 0; bool retOff = returnPaused(s, &retNo);

  switch (page) {
    case PG_POWER: {
      const PowerState& p = s.power;
      for (int i = 0; i < 8 && n < CTL_MAX; i++) {
        const PowerSocket& so = p.sockets[i];
        if (!so.present || so.number < 0) continue;
        CtlRow& r = out[n++];
        String key = "sock" + String(so.number);
        bool off = so.mode == "off";
        bool sump = isSumpSocket(so.name);
        String saved = memGet(key);
        r.key = key; r.name = so.name.length() ? so.name : "Socket " + String(so.number + 1);
        // 2 s for sockets that run one piece of kit (fans, chiller, UV, ozone); 5 s for the heater and for any
        // other socket, which may power several devices at once (e.g. "Main Kit" feeding the pumps and lights)
        { String ln = lower(so.name);
          bool simple = ln.indexOf("fan") >= 0 || ln.indexOf("cool") >= 0 || ln.indexOf("chill") >= 0 || isSumpSocket(so.name);
          r.holdMs = (simple && !isHeater(so.name)) ? 2000 : 5000; }
        if (!p.online) { r.state = "Offline"; r.btn = "Turn off"; r.enabled = false; }
        else if (routineLocks(key)) { r.state = busy; r.btn = off ? "Turn on" : "Turn off"; r.enabled = false; }
        else {
          String st = modeText(so.mode);
          if (so.mode == "sensor") st += so.state == "on" ? String(DOT) + "on" : String(DOT) + "idle";
          if (off && saved.length()) st += String(DOT) + "switched off from Reef Watch";
          r.state = st + (off ? String("") : w(so.watts));
          r.caution = off;
          r.btn = off ? "Turn on" : "Turn off"; r.tone = off ? Tone::On : Tone::Off; r.enabled = true;
          if (off && sump && retOff) { r.enabled = false; r.tone = Tone::Disabled; r.state = "Off" + String(DOT) + "return pump must be on first"; }
          if (r.holdMs > 2000 && !off) r.btn = "Hold 5 s";
        }
        Target t; t.key = key; t.kind = K_SOCKET; t.num = so.number; t.name = so.name; t.mode = so.mode; t.prevMode = so.prevMode; t.off = off; addTgt(t);
        applyResult(r);
      }
      break;
    }
    case PG_RUN: {
      const RunState& rs = s.run;
      for (int pass = 0; pass < 2; pass++)            // return pump first, then skimmer
        for (int i = 0; i < 2 && n < CTL_MAX; i++) {
          const RunPump& pm = rs.pumps[i];
          if (!pm.present || (pass == 0) != (pm.type == "return")) continue;
          CtlRow& r = out[n++];
          String key = "pump" + String(i + 1);
          bool off = !pm.scheduleEnabled;
          bool mine = memGet(key).length() > 0;
          r.key = key; r.name = pm.name.length() ? pm.name : (pm.type == "return" ? String("Return pump") : String("Skimmer"));
          if (!rs.online) { r.state = "Offline"; r.btn = "Turn off"; r.enabled = false; }
          else if (routineLocks(key) && pm.type == "return" && rt.hasReturn && rt.active) {
            r.state = "Off" + String(DOT) + rt.name; r.btn = "Turn on"; r.tone = Tone::On; r.enabled = true; r.caution = true;
            Target t; t.key = key; t.kind = K_RETURN_ON; t.name = r.name; addTgt(t);
            applyResult(r);
            continue;
          }
          else if (routineLocks(key)) { r.state = busy; r.btn = off ? "Turn on" : "Turn off"; r.enabled = false; }
          else {
            r.state = off ? String("Off") + (mine ? String(DOT) + "switched off from Reef Watch" : String(""))
                          : (pm.state == "operational" ? "Running " + String(max(pm.intensity, 0)) + "%" : "Stopped" + String(DOT) + pm.state);
            r.caution = off || pm.state != "operational";
            r.btn = off ? "Turn on" : "Turn off"; r.tone = off ? Tone::On : Tone::Off; r.enabled = true;
            if (off && pm.type == "skimmer" && retOff) { r.enabled = false; r.tone = Tone::Disabled; r.state = "Off" + String(DOT) + "return pump must be on first"; }
            if (!off && pm.type == "return" && routineFind("Sump maintenance") >= 0) r.state += String(DOT) + "sump kit goes off too";
            else if (!off && pm.type == "return") r.state += String(DOT) + "skimmer, UV, ozone keep running";
          }
          Target t; t.key = key; t.kind = K_PUMP; t.num = i + 1; t.off = off; t.name = r.name; t.prevMode = pm.type; addTgt(t);
          applyResult(r);
        }
      // Resume skimmer (clears full cup / error)
      for (int i = 0; i < 2 && n < CTL_MAX; i++) {
        const RunPump& pm = rs.pumps[i];
        if (!pm.present || pm.type != "skimmer") continue;
        CtlRow& r = out[n++];
        r.key = "resume" + String(i + 1); r.name = "Resume skimmer"; r.btn = "Resume";
        bool stopped = rs.online && pm.scheduleEnabled && pm.state != "operational";
        r.enabled = stopped && !routineLocks("pump" + String(i + 1)) && !retOff; r.tone = r.enabled ? Tone::On : Tone::Disabled;
        r.state = !rs.online ? String("Offline") : stopped ? (retOff ? String("Return pump must be on first") : String("Empty the cup first, then hold to restart"))
                                                           : String("Skimmer is running normally");
        r.caution = stopped;
        Target t; t.key = r.key; t.kind = K_SKIM_RESUME; t.num = i + 1; addTgt(t);
        applyResult(r);
      }
      break;
    }
    case PG_TEMP: case PG_PH: case PG_SAL: case PG_ORP: {
      const ControlState& c = s.control;
      struct P { const ProbeReading* r; const char* name; const char* type; };
      P list[2]; int np = 0;
      if (page == PG_TEMP) { list[np++] = { &c.ph, "pH/Temp probe", "ph" }; list[np++] = { &c.sal, "Salinity/Temp probe", "ec" }; }
      else if (page == PG_PH)  list[np++] = { &c.ph,  "pH probe", "ph" };
      else if (page == PG_SAL) list[np++] = { &c.sal, "Salinity probe", "ec" };
      else                     list[np++] = { &c.orp, "ORP probe", "orp" };
      for (int i = 0; i < np && n < CTL_MAX; i++) {
        const ProbeReading& pr = *list[i].r;
        if (!pr.present || pr.uid.isEmpty()) continue;
        CtlRow& r = out[n++];
        r.key = String("probe:") + list[i].type; r.name = list[i].name;
        if (!c.online) { r.state = "Offline"; r.btn = "Disable"; r.enabled = false; }
        else {
          r.state = pr.disabled ? String("Disabled") + DOT + "no readings or alarms" : (pr.fault ? String("Reporting an error") : String("Enabled") + DOT + "reading normally");
          r.caution = pr.disabled || pr.fault;
          r.btn = pr.disabled ? "Enable" : "Disable"; r.tone = pr.disabled ? Tone::On : Tone::Off; r.enabled = true;
        }
        Target t; t.key = r.key; t.kind = K_PROBE; t.ip = pr.uid; t.mode = list[i].type; t.off = pr.disabled; t.name = list[i].name; addTgt(t);
        applyResult(r);
      }
      break;
    }
    case PG_ATO: {
      const AtoState& a = s.ato;
      deviceRow(out, n, "dev:ato", "ReefATO+", a, a.mode, g_settings.ipAto);
      { bool st = a.online && a.mode.length() && a.mode != "auto" && a.mode != "off";   // stopped (pump timeout, empty...)
        if (st && n > 0 && out[n - 1].key == "dev:ato" && out[n - 1].enabled) {
          String why = a.mode; why.replace("_", " "); out[n - 1].state = "Stopped" + String(DOT) + why; out[n - 1].caution = true; } }
      if (a.configured && n < CTL_MAX) {
        CtlRow& r = out[n++];
        bool stopped = a.online && a.mode.length() && a.mode != "auto" && a.mode != "off";
        r.key = "atoresume"; r.name = "Resume ATO"; r.btn = "Resume";
        r.enabled = stopped; r.tone = stopped ? Tone::On : Tone::Disabled;
        r.state = stopped ? String("Fix the cause, then hold") : String("ATO is running normally");   // why: on the row above
        r.caution = stopped;
        Target t; t.key = r.key; t.kind = K_ATO_RESUME; addTgt(t);
        applyResult(r);
      }
      if (a.configured && n < CTL_MAX) {                        // reservoir refilled: reset the volume left
        CtlRow& r = out[n++];
        int full = g_settings.atoReservoirMl;
        auto L = [](float ml) { return String(ml / 1000.f, 1) + " L"; };
        r.key = "atorefill"; r.name = "Reservoir refilled"; r.btn = "Hold 2 s"; r.holdMs = 2000;
        r.enabled = a.online && full > 0 && !routineLocks("dev:ato");
        r.tone = r.enabled ? Tone::Warn : Tone::Disabled;
        String left = isnan(a.volumeLeftMl) ? String("") : L(a.volumeLeftMl) + " left" + String(DOT);
        r.state = !a.online ? String("Offline") : full <= 0 ? String("Set reservoir size in settings")
                : left + "resets to " + L(full);
        Target t; t.key = r.key; t.kind = K_ATO_REFILL; t.num = full; addTgt(t);
        applyResult(r);
      }
      break;
    }
    case PG_DOSE:  if (s_refill && fourPart(s.dose))  doseRefillRows(out, n, 0, s.dose);  else if (s_refill && anyHead(s.dose))  headRefillRows(out, n, 0, s.dose);
                   else doseRows(out, n, 0, s.dose,  g_settings.ipDose);  break;
    case PG_DOSE2: if (s_refill && fourPart(s.dose2)) doseRefillRows(out, n, 1, s.dose2); else if (s_refill && anyHead(s.dose2)) headRefillRows(out, n, 1, s.dose2);
                   else doseRows(out, n, 1, s.dose2, g_settings.ipDose2); break;
    case PG_MAT: {
      const MatState& m = s.mat;
      deviceRow(out, n, "dev:mat", "ReefMat", m, m.mode, g_settings.ipMat);
      if (!m.configured) break;
      bool locked = routineLocks("dev:mat");
      bool stopped = m.online && m.mode.length() && m.mode != "auto" && m.mode != "off";   // jammed, roll finished...
      if (stopped && n > 0 && out[n - 1].key == "dev:mat" && out[n - 1].enabled) { out[n - 1].state = "Stopped" + String(DOT) + m.mode; out[n - 1].caution = true; }
      if (n < CTL_MAX) {                                        // Resume after a jam / roll change
        CtlRow& r = out[n++];
        r.key = "matresume"; r.name = "Resume ReefMat"; r.btn = "Resume";
        r.enabled = stopped && !locked; r.tone = r.enabled ? Tone::On : Tone::Disabled;
        r.state = stopped ? "Stopped" + String(DOT) + m.mode + String(DOT) + "clear it, then hold" : String("ReefMat is running normally");
        r.caution = stopped;
        Target t; t.key = r.key; t.kind = K_MAT_RESUME; addTgt(t);
        applyResult(r);
      }
      if (n < CTL_MAX) {                                        // Advance one step (check it feeds)
        CtlRow& r = out[n++];
        r.key = "matadvance"; r.name = "Advance fleece"; r.btn = "Advance";
        r.enabled = m.online && m.mode == "auto" && !m.advancing && !locked;
        r.tone = r.enabled ? Tone::Info : Tone::Disabled;
        r.state = !m.online ? String("Offline") : m.advancing ? String("Advancing...") : m.mode == "auto" ? String("Moves the fleece on one step") : String("Only while running");
        Target t; t.key = r.key; t.kind = K_MAT_ADVANCE; addTgt(t);
        applyResult(r);
      }
      if (n < CTL_MAX) {                                        // New roll fitted: resets the roll counter
        CtlRow& r = out[n++];
        r.key = "matnewroll"; r.name = "New roll fitted"; r.btn = "Hold 5 s"; r.holdMs = 5000;
        r.enabled = m.online && !locked; r.tone = r.enabled ? Tone::Warn : Tone::Disabled;
        String roll = m.matName.length() ? m.matName : String("full roll");
        r.state = m.online ? "Fresh " + roll + " roll" + String(DOT) + "resets the counter" : String("Offline");
        Target t; t.key = r.key; t.kind = K_MAT_NEWROLL; t.name = m.matName; t.mode = String(m.matDiameter, 2); t.prevMode = String(m.matThickness, 4); addTgt(t);
        applyResult(r);
      }
      break;
    }
    case PG_LED:
      deviceRow(out, n, "dev:led0", "ReefLED 1", s.led[0], s.led[0].mode, g_settings.ipLed1);
      deviceRow(out, n, "dev:led1", "ReefLED 2", s.led[1], s.led[1].mode, g_settings.ipLed2);
      break;
    case PG_WAVE:
      deviceRow(out, n, "dev:wave0", "ReefWave 1", s.wave[0], s.wave[0].mode, g_settings.ipWave1);
      deviceRow(out, n, "dev:wave1", "ReefWave 2", s.wave[1], s.wave[1].mode, g_settings.ipWave2);
      break;
    case PG_FEED: {                                 // EHEIM autofeeder+: feed now, skip today, refilled, zero
      const FeederState& f = s.feeder;
      bool live = f.configured && f.online && !f.busy && f.mac.length();
      auto row = [&](const char* key, const char* name, const String& state, const char* btn, uint16_t hold, Tone tone, bool caution = false) {
        if (n >= CTL_MAX) return;
        CtlRow& r = out[n++];
        r.key = key; r.name = name; r.state = state; r.btn = btn; r.holdMs = hold; r.enabled = live;
        r.tone = live ? tone : Tone::Disabled; r.caution = caution;
        Target t; t.key = key; t.kind = K_FEEDER; t.name = String(key).substring(3); addTgt(t);
      };
      String why = !f.configured ? String("Set the feeder's IP on the settings page") : !f.online ? String("Feeder offline")
                 : f.busy ? String("Sending...") : String("");
      row("fd:feed", "Feed now", why.length() ? why : String("One turn of the drum"), "Hold 2 s", 2000, Tone::On);
      // Skip today and overfeed protection go in the feeder's settings packet, which resets its food level to 100%
      const String warn = "Warning: resets food level to 100%";
      if (f.breakDay) row("fd:unskip", "Feed today after all", why.length() ? why : warn, "Hold 2 s", 2000, Tone::Info, true);
      else row("fd:skip", "Skip today", why.length() ? why : warn, "Hold 2 s", 2000, Tone::Info, true);
      row("fd:full", "Drum refilled", why.length() ? why : String("Sets the level to full"), "Hold 5 s", 5000, Tone::On);
      row("fd:tara", "Drum empty \xE2\x80\x93 zero", why.length() ? why : String("Drum off the feeder"), "Hold 5 s", 5000, Tone::Warn, true);
      if (f.overfeeding) row("fd:ofoff", "Overfeed protection on", why.length() ? why : warn, "Turn off", 2000, Tone::Info, true);
      else row("fd:ofon", "Overfeed protection off", why.length() ? why : warn, "Turn on", 2000, Tone::On, true);
      break;
    }
    case PG_SYS: {                                  // firmware update (when there is one), then one row per routine
      { const FwInfo& f = fwInfo();
        bool busy = f.state == FwState::Preparing || f.state == FwState::Downloading;
        if ((fwUpdateAvailable() || busy) && n < CTL_MAX) {
          CtlRow& r = out[n++];
          r.key = "fwinstall"; r.name = "Update firmware"; r.btn = "Hold 5 s"; r.holdMs = 5000;
          r.enabled = !busy && !rt.active && !rt.starting; r.tone = r.enabled ? Tone::On : Tone::Disabled;
          r.state = busy ? "Installing " + String(f.progress) + " %" : f.state == FwState::Failed ? f.error
                  : rt.active ? String("After the routine has finished") : "To " + f.latest + String(DOT) + "this unit has " FW_VERSION;
          r.caution = f.state == FwState::Failed; r.good = !busy && f.state != FwState::Failed;
          Target t; t.key = r.key; t.kind = K_FW; addTgt(t);
        } }
      for (int i = 0; i < routinesCount() && n < CTL_MAX; i++) {
        bool mine = (rt.active || rt.starting) && rt.index == i;
        if ((rt.active || rt.starting) && !mine) continue;          // only the running one, so its progress fits
        CtlRow& r = out[n++];
        r.key = "routine" + String(i);
        bool emergency = lower(routineName(i)).indexOf("emergency") >= 0;
        if (mine) {
          r.name = routineName(i);
          r.btn = rt.untilFinished ? (rt.hasReturn ? "Finished" : "Resume") : "End now";
          r.tone = rt.untilFinished ? Tone::On : Tone::Warn;
          r.enabled = rt.active && !rt.starting;
          r.state = rt.starting ? String("Starting...") : rt.summary;
          r.caution = true;
        } else {
          r.name = routineName(i); r.btn = "Start";
          r.enabled = !rt.active && !rt.starting && s.run.online;
          r.tone = r.enabled ? (emergency ? Tone::Danger : Tone::Info) : Tone::Disabled;
          r.state = emergency ? String("Everything off") + DOT + "until Finished" : routineSummary(i);
        }
        Target t; t.key = r.key; t.kind = K_ROUTINE; t.num = i; t.off = mine; addTgt(t);
      }
      if (!routinesCount() && n < CTL_MAX) { CtlRow& r = out[n++]; r.key = "none"; r.name = "No routines yet"; r.state = "Add them on the settings page"; r.btn = "-"; }
      break;
    }
    default: break;
  }
  return n;
}

static bool fireTarget(const Target& t);
bool controlsFire(const String& key) {
  Target t; bool found = false;
  for (int i = 0; i < s_nt; i++) if (s_tgt[i].key == key) { t = s_tgt[i]; found = true; }
  s_fireErr = "";
  if (!found) { s_fireErr = "Button not recognised - try again"; evLog(EV_COMMAND, "", "Button '" + key + "' not recognised", 1); return false; }
  actionClearRefusal();
  bool ok = fireTarget(t);
  if (!ok && s_fireErr.isEmpty()) {
    s_fireErr = actionRefusal();
    if (s_fireErr.isEmpty()) s_fireErr = "Could not start - try again";
    evLog(EV_COMMAND, "", "Not sent: " + s_fireErr, 1);
  }
  return ok;
}
static bool fireTarget(const Target& t) {
  switch (t.kind) {
    case K_ROUTINE:
      if (t.off) { routineFinish(); return true; }
      return routineBegin(t.num, false);
    case K_SKIM_RESUME: return actionResumePump(t.num, "Resume skimmer");
    case K_RETURN_ON:   routineFinish(); return true;
    case K_PROBE:
      return actionRun(t.key, (t.off ? "Enable " : "Disable ") + t.name, [t](int& c) { return rwProbeEnable(t.mode, t.ip, t.off, c); });
    case K_ATO_RESUME:  return actionRun(t.key, "Resume ATO", [](int& c) { return rwAtoResume(c); });
    case K_DOSE_HEAD: {                                     // one head, through the same queue (same 10 min rule)
      if (t.off) { s_q.cancel = true; return true; }
      int w = t.num / 10, h = t.num % 10; float one[4] = {0, 0, 0, 0}; one[h] = s_md[w].ml[h];
      return doseQueueStart(w, one);
    }
    case K_DOSE_ALL: {
      if (t.off) { s_q.cancel = true; return true; }          // Cancel
      int w = t.num; float all[4];
      for (int h = 0; h < 4; h++) all[h] = s_daily[w][h] > 0 || !s_md[w].ratio ? s_md[w].ml[h] : 0;
      return doseQueueStart(w, all);
    }
    case K_DOSE_KIT: {
      int w = t.num / 10, k = t.num % 10; if (k < 0 || k > 3) return false;
      if (s_q.active && s_q.which == w) { s_fireErr = "Wait for the manual dose to finish"; return false; }
      s_refillWhy = "";
      return actionRun(t.key, String(w ? "ReefDose 2 " : "ReefDose ") + KITS[k].name + " refill", [w, k](int& c) { return doseRefillRun(w, k, c); });
    }
    case K_DOSE_FILL: {
      int w = t.num / 10, h = t.num % 10; if (h < 0 || h > 3) return false;
      if (s_q.active && s_q.which == w) { s_fireErr = "Wait for the manual dose to finish"; return false; }
      s_refillWhy = "";
      return actionRun(t.key, String(w ? "ReefDose 2 " : "ReefDose ") + "head " + String(h + 1) + " refill", [w, h](int& c) { return headFillRun(w, h, c); });
    }
    case K_FEEDER:
      if (!feederCommand(t.name)) { s_fireErr = feederLastError().length() ? "Feeder: " + feederLastError() : String("Feeder busy - try again"); return false; }
      evLog(EV_COMMAND, "Autofeeder", t.name == "feed" ? "Feed now" : t.name == "skip" ? "Skip today" : t.name == "unskip" ? "Feed today after all"
                                    : t.name == "full" ? "Drum refilled" : t.name == "ofon" ? "Overfeed protection on"
                                    : t.name == "ofoff" ? "Overfeed protection off" : "Drum zeroed", 1);
      return true;
    case K_FW:
      if (!fwInstall()) { s_fireErr = "No update to install, or one is running"; return false; }
      return true;
    case K_ATO_REFILL: {
      int ml = t.num; if (ml <= 0) return false;
      return actionRun(t.key, "Reservoir refilled", [ml](int& c) { return rwAtoSetVolume(ml, c); });
    }
    case K_MAT_RESUME:  return actionRun(t.key, "Resume ReefMat", [](int& c) { return rwMatResume(c); });
    case K_MAT_ADVANCE: return actionRun(t.key, "Advance fleece", [](int& c) { return rwMatAdvance(c); });
    case K_MAT_NEWROLL: {
      // re-send the roll type the device already has; fall back to a full RSMAT roll (ReefBeat HA values)
      String nm = t.name.length() ? t.name : String("New Roll");
      float dia = t.mode.toFloat(), th = t.prevMode.toFloat();
      if (!(dia > 4.0f)) dia = 11.1f;
      if (!(th > 0.0f)) th = 0.0237f;
      return actionRun(t.key, "New roll fitted", [nm, dia, th](int& c) { return rwMatNewRoll(nm, dia, th, c); });
    }
    case K_DEV:
      return actionRun(t.key, (t.off ? "Turn on " : "Turn off ") + t.name, [t](int& c) {
        bool ok = rwDeviceOff(t.ip, !t.off, c);
        if (ok) memSet(t.key, t.off ? "" : "1");
        return ok;
      });
    case K_PUMP:
      if (!t.off && t.prevMode == "return") {                                 // return pump off = Sump maintenance
        int si = routineFind("Sump maintenance");
        if (si >= 0) return routineBegin(si, false);
      }
      return actionRun(t.key, (t.off ? "Turn on " : "Turn off ") + t.name, [t](int& c) {
        bool ok = rwPumpRun(t.num, t.off, c);
        if (ok) memSet(t.key, t.off ? "" : "1");
        return ok;
      });
    case K_SOCKET:
      return actionRun(t.key, (t.off ? "Turn on " : "Turn off ") + t.name, [t](int& c) {
        if (!t.off) {                                    // turning off: remember the mode to go back to
          bool ok = rwSocketMode(t.num, "off", t.name, c);
          if (ok) memSet(t.key, t.mode);
          return ok;
        }
        String back = memGet(t.key);                     // turning on: what it was before
        if (back.isEmpty() || back == "off") back = (t.prevMode.length() && t.prevMode != "off") ? t.prevMode : String("on");
        bool ok = rwSocketMode(t.num, back, t.name, c);
        if (ok) memSet(t.key, "");
        return ok;
      });
  }
  return false;
}

String controlsOffList(const ReefState& s) {
  String out;
  auto add = [&](const String& n) { out += (out.length() ? ", " : "") + n; };
  for (int i = 0; i < 8; i++) { const PowerSocket& so = s.power.sockets[i];
    if (so.present && so.mode == "off" && memGet("sock" + String(so.number)).length()) add(so.name); }
  for (int i = 0; i < 2; i++) { const RunPump& p = s.run.pumps[i];
    if (p.present && !p.scheduleEnabled && memGet("pump" + String(i + 1)).length()) add(p.name.length() ? p.name : String("Pump ") + (i + 1)); }
  struct D { const char* k; const char* n; String m; } ds[] = {
    {"dev:ato", "ReefATO+", s.ato.mode}, {"dev:dose", "ReefDose", s.dose.mode}, {"dev:dose2", "ReefDose 2", s.dose2.mode},
    {"dev:mat", "ReefMat", s.mat.mode}, {"dev:led0", "ReefLED 1", s.led[0].mode}, {"dev:led1", "ReefLED 2", s.led[1].mode},
    {"dev:wave0", "ReefWave 1", s.wave[0].mode}, {"dev:wave1", "ReefWave 2", s.wave[1].mode} };
  for (auto& d : ds) if (d.m == "off" && memGet(d.k).length()) add(d.n);
  return out;
}
