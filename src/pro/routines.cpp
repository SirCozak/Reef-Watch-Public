// Reef Watch Pro – routines (see routines.h).
#include "psram.h"
#include "routines.h"
#include "eventlog.h"
#include "reef_actions.h"
#include "reef_client.h"
#include "settings.h"
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <algorithm>
#include <time.h>

static const char* FILE_PATH = "/routines.json";
static constexpr uint32_t TICK_MS = 5000, RETRY_S = 30;
static const char* DOT = " \xC2\xB7 ";

// ---- kinds -------------------------------------------------------------------
struct KindInfo { RKind k; const char* code; const char* name; uint8_t page; const char* ctlKey; };
static const KindInfo KINDS[] = {
  { RKind::Return,  "return", "Return pump", PG_RUN,   "" },
  { RKind::Skimmer, "skim",   "Skimmer",     PG_RUN,   "" },
  { RKind::Socket,  "sock",   "Socket",      PG_POWER, "" },
  { RKind::Ato,     "ato",    "ReefATO+",    PG_ATO,   "dev:ato" },
  { RKind::Dose,    "dose",   "ReefDose",    PG_DOSE,  "dev:dose" },
  { RKind::Dose2,   "dose2",  "ReefDose 2",  PG_DOSE2, "dev:dose2" },
  { RKind::Mat,     "mat",    "ReefMat",     PG_MAT,   "dev:mat" },
  { RKind::Led1,    "led1",   "ReefLED 1",   PG_LED,   "dev:led0" },
  { RKind::Led2,    "led2",   "ReefLED 2",   PG_LED,   "dev:led1" },
  { RKind::Wave1,   "wave1",  "ReefWave 1",  PG_WAVE,  "dev:wave0" },
  { RKind::Wave2,   "wave2",  "ReefWave 2",  PG_WAVE,  "dev:wave1" },
};
static const KindInfo* kinfo(RKind k) { for (auto& i : KINDS) if (i.k == k) return &i; return &KINDS[2]; }
static bool kindFromCode(const String& c, RKind& out) { for (auto& i : KINDS) if (c == i.code) { out = i.k; return true; } return false; }
static String devIp(RKind k) {
  const Settings& s = g_settings;
  switch (k) {
    case RKind::Ato: return s.ipAto;   case RKind::Dose: return s.ipDose;  case RKind::Dose2: return s.ipDose2;
    case RKind::Mat: return s.ipMat;   case RKind::Led1: return s.ipLed1;  case RKind::Led2: return s.ipLed2;
    case RKind::Wave1: return s.ipWave1; case RKind::Wave2: return s.ipWave2; default: return "";
  }
}
static String lower(String s) { s.toLowerCase(); return s; }
static String mins(long s) { return s <= 60 ? String("under 1 min") : String((s + 59) / 60) + " min"; }
static uint32_t nowUnix() { time_t t = time(nullptr); return t > 1700000000 ? (uint32_t)t : 0; }

// ---- state ---------------------------------------------------------------------
static std::vector<Routine> s_routines;
static bool s_needDefaults = false;
// Default routines built before the ReefPower's sockets were known (first start, or after a factory reset) have
// no heater/fans/UV/ozone items. Remember that (NVS) and rebuild them once the sockets are seen, unless the
// routines have been edited in the meantime.
static bool s_defaultsNoSockets = false;
static void setNoSockets(bool v) { s_defaultsNoSockets = v; Preferences p; p.begin("rtn", false); p.putBool("noSock", v); p.end(); }
static uint32_t s_bootMs = 0;

struct PItem {
  RKind kind; String name, socket, savedMode, key; int sockNum = -1, pump = 0, offMin = 0, backMin = 0;
  bool present = false, off = false, back = false; uint32_t lastTry = 0;
};
struct Plan {
  bool active = false, test = false; int index = -1; String name;
  uint32_t start = 0, finishAt = 0, returnOkAt = 0; bool hasReturn = false;
  std::vector<PItem> items;
};
static Plan p;
static SemaphoreHandle_t mtx;
static volatile bool reqStart = false, reqTest = false, reqFinish = false, starting = false;
static volatile int reqIndex = -1;
static String s_problem;
static void setProblem(const String& m) { xSemaphoreTake(mtx, portMAX_DELAY); s_problem = m; xSemaphoreGive(mtx); }

// ---- routines file -------------------------------------------------------------------
static void toJson(const std::vector<Routine>& rs, JsonArray arr) {
  for (const Routine& r : rs) {
    JsonObject o = arr.add<JsonObject>();
    o["name"] = r.name;
    JsonArray it = o["items"].to<JsonArray>();
    for (const RItem& i : r.items) {
      JsonObject x = it.add<JsonObject>();
      x["k"] = kinfo(i.kind)->code;
      if (i.kind == RKind::Socket) x["s"] = i.socket;
      x["off"] = i.offMin; x["back"] = i.backMin;
    }
  }
}
static bool fromJson(JsonArrayConst arr, std::vector<Routine>& out, String& err) {
  out.clear();
  for (JsonObjectConst o : arr) {
    if ((int)out.size() >= ROUTINE_MAX) break;
    Routine r; r.name = o["name"] | "";
    r.name.trim();
    if (r.name.isEmpty()) { err = "every routine needs a name"; return false; }
    for (JsonObjectConst x : o["items"].as<JsonArrayConst>()) {
      if ((int)r.items.size() >= ROUTINE_ITEMS) break;
      RItem i; String code = x["k"] | "";
      if (!kindFromCode(code, i.kind)) continue;
      i.socket = x["s"] | "";
      i.offMin = constrain((int)(x["off"] | 0), 0, 24 * 60);
      i.backMin = constrain((int)(x["back"] | 0), 0, 24 * 60);
      if (i.kind == RKind::Socket && i.socket.isEmpty()) continue;
      r.items.push_back(i);
    }
    out.push_back(r);
  }
  return true;
}
static void saveFile() {
  if (!LittleFS.begin(true)) return;
  JsonDocument d; toJson(s_routines, d["routines"].to<JsonArray>());
  File f = LittleFS.open(FILE_PATH, "w");
  if (f) { serializeJson(d, f); f.close(); }
}
static void loadFile() {
  s_routines.clear();
  { Preferences p; p.begin("rtn", true); s_defaultsNoSockets = p.getBool("noSock", false); p.end(); }
  if (!LittleFS.begin(true) || !LittleFS.exists(FILE_PATH)) { s_needDefaults = true; return; }
  File f = LittleFS.open(FILE_PATH, "r");
  JsonDocument d; String err;
  if (!f || deserializeJson(d, f) || !fromJson(d["routines"].as<JsonArrayConst>(), s_routines, err)) s_needDefaults = true;
  if (f) f.close();
}
// First run: Coral feeding and Water change, with the owner's own socket labels
static void makeDefaults(const ReefState& s) {
  String uv, oz, heat;
  for (const PowerSocket& so : s.power.sockets) {
    if (!so.present) continue;
    String n = lower(so.name);
    if (uv.isEmpty() && n.indexOf("uv") >= 0) uv = so.name;
    if (oz.isEmpty() && n.indexOf("ozone") >= 0) oz = so.name;
    if (heat.isEmpty() && n.indexOf("heat") >= 0) heat = so.name;
  }
  auto it = [](RKind k, int off, int back, const String& sock = "") { RItem i; i.kind = k; i.offMin = off; i.backMin = back; i.socket = sock; return i; };
  Routine cf; cf.name = "Coral feeding";
  cf.items = { it(RKind::Return, 30, 0), it(RKind::Skimmer, 45, 15) };
  if (uv.length()) cf.items.push_back(it(RKind::Socket, 45, 15, uv));
  if (oz.length()) cf.items.push_back(it(RKind::Socket, 45, 15, oz));
  Routine wc; wc.name = "Water change";
  wc.items = { it(RKind::Return, 0, 0) };
  if (heat.length()) wc.items.push_back(it(RKind::Socket, 0, 0, heat));
  wc.items.push_back(it(RKind::Wave1, 0, 5)); wc.items.push_back(it(RKind::Wave2, 0, 5));
  wc.items.push_back(it(RKind::Skimmer, 0, 15));
  if (uv.length()) wc.items.push_back(it(RKind::Socket, 0, 15, uv));
  if (oz.length()) wc.items.push_back(it(RKind::Socket, 0, 15, oz));
  wc.items.push_back(it(RKind::Ato, 0, 15)); wc.items.push_back(it(RKind::Dose, 0, 15));
  Routine wm; wm.name = "ReefWave maintenance";
  wm.items = { it(RKind::Wave1, 0, 0), it(RKind::Wave2, 0, 0) };
  Routine sm; sm.name = "Skimmer maintenance";
  sm.items = { it(RKind::Skimmer, 0, 0) };
  // Sump maintenance: also what the Pumps dial's "Turn off" on the return pump runs
  Routine su; su.name = "Sump maintenance";
  su.items = { it(RKind::Return, 0, 0) };
  if (heat.length()) su.items.push_back(it(RKind::Socket, 0, 0, heat));
  su.items.push_back(it(RKind::Skimmer, 0, 15));
  if (uv.length()) su.items.push_back(it(RKind::Socket, 0, 15, uv));
  if (oz.length()) su.items.push_back(it(RKind::Socket, 0, 15, oz));
  su.items.push_back(it(RKind::Ato, 0, 15)); su.items.push_back(it(RKind::Dose, 0, 15)); su.items.push_back(it(RKind::Mat, 0, 15));
  // Emergency: everything off; comes back in the safe order
  Routine em; em.name = "Emergency";
  em.items = { it(RKind::Return, 0, 0) };
  // Only sockets that run equipment directly (heater, fans, UV, ozone). Sockets that power other ReefBeat
  // devices (e.g. a "Main Kit" feeding the pumps and lights) stay on - those devices are switched off
  // themselves, so they come back in the right order.
  for (const PowerSocket& so : s.power.sockets) {
    if (!so.present) continue;
    String n = lower(so.name);
    bool sump = n.indexOf("uv") >= 0 || n.indexOf("ozone") >= 0;
    bool kit = sump || n.indexOf("heat") >= 0 || n.indexOf("fan") >= 0 || n.indexOf("cool") >= 0 || n.indexOf("chill") >= 0;
    if (kit) em.items.push_back(it(RKind::Socket, 0, sump ? 15 : 0, so.name));
  }
  em.items.push_back(it(RKind::Skimmer, 0, 15)); em.items.push_back(it(RKind::Ato, 0, 15));
  em.items.push_back(it(RKind::Dose, 0, 15)); em.items.push_back(it(RKind::Dose2, 0, 15)); em.items.push_back(it(RKind::Mat, 0, 15));
  em.items.push_back(it(RKind::Led1, 0, 0)); em.items.push_back(it(RKind::Led2, 0, 0));
  em.items.push_back(it(RKind::Wave1, 0, 5)); em.items.push_back(it(RKind::Wave2, 0, 5));
  s_routines = { em, cf, wc, su, wm, sm };
  saveFile();
  s_needDefaults = false;
  bool anySocket = false; for (const PowerSocket& so : s.power.sockets) if (so.present) anySocket = true;
  setNoSockets(!anySocket);
  if (!anySocket) evLog(EV_ROUTINE, "Routines", "default routines made without the ReefPower sockets - they are added once the ReefPower is seen", 0);
  else evLog(EV_ROUTINE, "Routines", "default routines made", 0);
}

// ---- plan persistence ----------------------------------------------------------------
static void savePlan() {
  JsonDocument d;
  d["a"] = p.active; d["t"] = p.test; d["i"] = p.index; d["n"] = p.name;
  d["st"] = p.start; d["fa"] = p.finishAt; d["ro"] = p.returnOkAt; d["hr"] = p.hasReturn;
  JsonArray a = d["it"].to<JsonArray>();
  for (const PItem& i : p.items) {
    JsonObject x = a.add<JsonObject>();
    x["k"] = (int)i.kind; x["nm"] = i.name; x["s"] = i.socket; x["m"] = i.savedMode; x["key"] = i.key;
    x["sn"] = i.sockNum; x["p"] = i.pump; x["off"] = i.offMin; x["back"] = i.backMin;
    x["pr"] = i.present; x["o"] = i.off; x["b"] = i.back;
  }
  String out; serializeJson(d, out);
  Preferences pr; pr.begin("routine", false); pr.putString("plan", out); pr.end();
}
static void loadPlan() {
  Preferences pr; pr.begin("routine", true); String in = pr.getString("plan", ""); pr.end();
  JsonDocument d;
  if (in.isEmpty() || deserializeJson(d, in)) return;
  p.active = d["a"] | false; p.test = d["t"] | false; p.index = d["i"] | -1; p.name = d["n"] | "";
  p.start = d["st"] | 0; p.finishAt = d["fa"] | 0; p.returnOkAt = d["ro"] | 0; p.hasReturn = d["hr"] | false;
  for (JsonObjectConst x : d["it"].as<JsonArrayConst>()) {
    PItem i; i.kind = (RKind)(int)(x["k"] | 2); i.name = x["nm"] | ""; i.socket = x["s"] | ""; i.savedMode = x["m"] | "";
    i.key = x["key"] | ""; i.sockNum = x["sn"] | -1; i.pump = x["p"] | 0; i.offMin = x["off"] | 0; i.backMin = x["back"] | 0;
    i.present = x["pr"] | false; i.off = x["o"] | false; i.back = x["b"] | false;
    p.items.push_back(i);
  }
}

// ---- device operations -----------------------------------------------------------------
static bool getJson(const String& ip, const String& path, JsonDocument& doc) {
  if (ip.isEmpty()) return false;
  int code = 0; String body = reefHttpGet(ip, path, code, 6000);
  return code == 200 && !deserializeJson(doc, body);
}
static bool switchItem(const PItem& i, bool on) {
  int c = 0;
  switch (i.kind) {
    case RKind::Return: case RKind::Skimmer: return rwPumpRun(i.pump, on, c);
    case RKind::Socket: return rwSocketMode(i.sockNum, on ? i.savedMode : String("off"), i.socket, c);
    default:            return rwDeviceOff(devIp(i.kind), !on, c);
  }
}
static bool returnRunning(int pump) {
  JsonDocument d;
  if (!getJson(g_settings.ipRun, "/dashboard", d)) return false;
  JsonObject pm = d["pump_" + String(pump)];
  return pm["state"] == "operational" && (int)(pm["intensity"] | 0) > 0;
}

// ---- start ---------------------------------------------------------------------------------
static void doStart(int idx, bool test) {
  starting = true;
  setProblem("");
  if (idx < 0 || idx >= (int)s_routines.size()) { starting = false; return; }
  Routine r = s_routines[idx];
  Plan np; np.index = idx; np.name = r.name; np.test = test;
  JsonDocument run, pw;
  bool haveRun = getJson(g_settings.ipRun, "/pump/settings", run);
  bool havePw  = getJson(g_settings.ipPower, "/sockets/config", pw);
  for (const RItem& ri : r.items) {
    PItem i; i.kind = ri.kind; i.socket = ri.socket;
    i.offMin = test && ri.offMin > 0 ? 1 : ri.offMin;
    i.backMin = test ? min(ri.backMin, 5) : ri.backMin;
    i.name = ri.kind == RKind::Socket ? ri.socket : String(kinfo(ri.kind)->name);
    if (ri.kind == RKind::Return || ri.kind == RKind::Skimmer) {
      const char* want = ri.kind == RKind::Return ? "return" : "skimmer";
      if (haveRun) for (int n = 1; n <= 2; n++) {
        JsonObject pm = run["pump_" + String(n)];
        if (!pm.isNull() && pm["type"] == want && (pm["schedule_enabled"] | true)) { i.pump = n; i.present = true; i.name = pm["name"] | i.name; }
      }
      i.key = "pump" + String(i.pump);
    } else if (ri.kind == RKind::Socket) {
      if (havePw) for (JsonObject so : pw["sockets"].as<JsonArray>()) {
        String nm = so["name"] | "";
        if (lower(nm) != lower(ri.socket)) continue;
        String mode = so["user_config_mode"] | (so["mode"] | "");
        if (mode == "off") break;                       // already off: leave it alone
        i.sockNum = so["number"] | -1; i.savedMode = mode; i.present = i.sockNum >= 0;
      }
      i.key = "sock" + String(i.sockNum);
    } else {
      JsonDocument m;
      String ip = devIp(ri.kind);
      if (getJson(ip, "/mode", m) && m["mode"] != "off") i.present = true;
      i.key = kinfo(ri.kind)->ctlKey;
    }
    if (!i.present) i.back = true;                      // not there / already off: nothing to bring back
    np.items.push_back(i);
  }
  uint32_t t = nowUnix();
  np.start = t; np.active = true;
  for (const PItem& i : np.items) if (i.kind == RKind::Return && i.present) np.hasReturn = true;
  xSemaphoreTake(mtx, portMAX_DELAY); p = np; xSemaphoreGive(mtx);
  savePlan();                                           // saved before anything is switched off
  evLog(EV_ROUTINE, np.name, test ? "test started" : "started", 1, true);
  // off: everything else first, the return pump last
  for (int pass = 0; pass < 2; pass++)
    for (PItem& i : p.items) {
      if (!i.present || ((i.kind == RKind::Return) != (pass == 1))) continue;
      if (switchItem(i, false)) { i.off = true; evLog(EV_ROUTINE, p.name, i.name + " switched off", 1); }
      else { i.back = true; setProblem(i.name + " did not switch off"); evLog(EV_ROUTINE, p.name, i.name + " did not switch off", 1, true); }
      savePlan();
    }
  for (PItem& i : p.items) if (i.kind == RKind::Return && i.present && !i.off) { p.returnOkAt = t; p.hasReturn = false; }
  savePlan();
  starting = false;
  reefClientPollSoon(5000);
}

// ---- bring things back ----------------------------------------------------------------------
static uint32_t itemDue(const PItem& i) {
  uint32_t own = i.offMin > 0 ? p.start + i.offMin * 60 : (p.finishAt ? p.finishAt : 0);
  if (p.finishAt && (own == 0 || p.finishAt < own)) own = p.finishAt;
  return own;                                           // 0 = waiting for Finished
}
static void tick() {
  uint32_t t = nowUnix();
  if (!t || !p.active) return;
  bool changed = false;
  // 1. return pump first
  for (PItem& i : p.items) {
    if (i.kind != RKind::Return || i.back || !i.off) continue;
    uint32_t due = itemDue(i);
    if (!due || t < due || t - i.lastTry < RETRY_S) continue;
    i.lastTry = t;
    if (switchItem(i, true)) { i.back = true; changed = true; evLog(EV_ROUTINE, p.name, i.name + " back on", 1); }
    else { setProblem("Return pump still off - retrying"); evLog(EV_ROUTINE, p.name, "return pump still off - retrying", 1, true); }
  }
  // 2. confirm it is running before any other item's wait starts
  if (p.hasReturn && !p.returnOkAt) {
    for (PItem& i : p.items) if (i.kind == RKind::Return && i.back) {
      if (returnRunning(i.pump)) { p.returnOkAt = t; changed = true; setProblem(""); }
      else if (t - itemDue(i) > 120) setProblem("Return pump not running - other items held off");
    }
  }
  // 3. every other item: its own time, and its own wait after the return pump
  for (PItem& i : p.items) {
    if (i.kind == RKind::Return || i.back || !i.off) continue;
    uint32_t due = itemDue(i);
    if (!due || t < due) continue;
    if (p.hasReturn && (!p.returnOkAt || t < p.returnOkAt + (uint32_t)i.backMin * 60)) continue;
    if (t - i.lastTry < RETRY_S) continue;
    i.lastTry = t;
    if (switchItem(i, true)) { i.back = true; changed = true; evLog(EV_ROUTINE, p.name, i.name + " back on", 1); }
    else { setProblem(i.name + " still off - retrying"); evLog(EV_ROUTINE, p.name, i.name + " still off - retrying", 1, true); }
  }
  bool all = true; for (const PItem& i : p.items) if (!i.back) all = false;
  if (all) { p.active = false; changed = true; setProblem(""); Serial.printf("[routine] %s finished\n", p.name.c_str()); evLog(EV_ROUTINE, p.name, "finished - everything back on", 1, true); }
  if (changed) { savePlan(); reefClientPollSoon(5000); }
}

static void task(void*) {
  static ReefState& st = *psNew<ReefState>();
  // The shared reef state (and its lock) is created by reefClientStart(), which runs after the
  // screen is set up - wait for it before touching it.
  vTaskDelay(pdMS_TO_TICKS(15000));
  for (;;) {
    if (s_defaultsNoSockets && !p.active && !starting) {   // defaults lacked the sockets: add them once they are known
      reefStateCopyInto(st);
      bool anySocket = false; for (const PowerSocket& so : st.power.sockets) if (so.present) anySocket = true;
      if (st.power.online && anySocket) { xSemaphoreTake(mtx, portMAX_DELAY); makeDefaults(st); xSemaphoreGive(mtx); }
    }
    if (s_needDefaults) {
      reefStateCopyInto(st);
      if (st.power.online || !st.power.configured || millis() - s_bootMs > 120000) {
        xSemaphoreTake(mtx, portMAX_DELAY); makeDefaults(st); xSemaphoreGive(mtx);
      }
    }
    if (reqStart) { reqStart = false; if (!p.active) doStart(reqIndex, reqTest); }
    if (reqFinish) {
      reqFinish = false; uint32_t t = nowUnix();
      if (p.active && t) { p.finishAt = t; savePlan(); }
    }
    tick();
    vTaskDelay(pdMS_TO_TICKS(TICK_MS));
  }
}

// ---- public ------------------------------------------------------------------------------------
void routinesStart() {
  mtx = xSemaphoreCreateMutex();
  s_bootMs = millis();
  loadFile();
  loadPlan();
  if (p.active) Serial.printf("[routine] resuming %s\n", p.name.c_str());
  xTaskCreatePinnedToCore(task, "routines", 10240, nullptr, 1, nullptr, 0);
}
int routinesCount() { return (int)s_routines.size(); }
int routineFind(const String& name) {
  for (int i = 0; i < (int)s_routines.size(); i++) if (lower(s_routines[i].name) == lower(name)) return i;
  return -1;
}
String routineName(int i) { return i >= 0 && i < (int)s_routines.size() ? s_routines[i].name : String(""); }
String routineSummary(int i) {
  if (i < 0 || i >= (int)s_routines.size()) return "";
  const Routine& r = s_routines[i];
  bool untilF = false; int n = 0, retOff = -1;
  for (const RItem& it : r.items) { n++; if (it.offMin == 0) untilF = true; if (it.kind == RKind::Return) retOff = it.offMin; }
  String s = untilF ? String("Until Finished") : (retOff > 0 ? "Return " + String(retOff) + " min" : String("Timed"));
  return s + DOT + String(n) + (n == 1 ? " item" : " items");
}
bool routineBegin(int i, bool test) {
  if (p.active || starting || !nowUnix() || i < 0 || i >= (int)s_routines.size()) return false;
  reqIndex = i; reqTest = test; reqStart = true;
  return true;
}
void routineFinish() { reqFinish = true; }

RoutineStatus routineStatus() {
  RoutineStatus r;
  xSemaphoreTake(mtx, portMAX_DELAY);
  uint32_t t = nowUnix();
  r.active = p.active; r.starting = starting; r.test = p.test; r.index = p.index; r.name = p.name; r.hasReturn = p.hasReturn;
  r.runningS = (t && p.start && t > p.start) ? t - p.start : 0;
  r.problem = s_problem; r.fault = s_problem.length() > 0;
  if (p.active) {
    for (const PItem& i : p.items) if (i.present && i.offMin == 0 && !p.finishAt) r.untilFinished = true;
    for (const PItem& i : p.items) {
      if (!i.present) continue;
      String st;
      if (i.back) st = i.kind == RKind::Dose ? String("back on (making up missed doses)") : String("back on");
      else if (i.kind == RKind::Return) {
        uint32_t due = itemDue(i);
        st = !due ? String("off until Finished") : (t < due ? "back in " + mins(due - t) : String("coming back..."));
      } else {
        uint32_t due = itemDue(i);
        String wait = i.backMin ? String(i.backMin) + " min after the return pump" : String("with the return pump");
        if (!due) st = p.hasReturn ? "off until Finished" + String(DOT) + "then " + wait : String("off until Resume");
        else if (p.hasReturn && !p.returnOkAt) st = "waits: " + wait;
        else {
          uint32_t at = max<uint32_t>(due, p.hasReturn ? p.returnOkAt + i.backMin * 60 : due);
          st = t < at ? "back in " + mins(at - t) : String("coming back...");
        }
      }
      r.items += i.name + DOT + st + "\n";
    }
    // countdowns for the System dial
    uint32_t retDue = 0; for (const PItem& i : p.items) if (i.present && i.kind == RKind::Return) retDue = itemDue(i);
    auto shortName = [](const PItem& i) -> String {
      switch (i.kind) {
        case RKind::Return: return "Return pump"; case RKind::Skimmer: return "Skimmer"; case RKind::Socket: {                               // short names for the dial: "UV Steriliser" -> "UV"
          String n = i.socket, l = i.socket; l.toLowerCase();
          if (l.indexOf("uv") >= 0) return "UV"; if (l.indexOf("ozone") >= 0) return "Ozone";
          if (l.indexOf("heat") >= 0) return "Heater"; if (l.indexOf("fan") >= 0 || l.indexOf("cool") >= 0) return "Fans";
          return n; }
        case RKind::Ato: return "ATO"; case RKind::Dose: return "ReefDose"; case RKind::Dose2: return "ReefDose 2";
        case RKind::Mat: return "ReefMat"; case RKind::Led1: return "LED 1"; case RKind::Led2: return "LED 2";
        case RKind::Wave1: return "Wave 1"; case RKind::Wave2: return "Wave 2"; default: return i.name; } };
    for (const PItem& i : p.items) {
      if (!i.present || i.back) continue;
      RoutineTimer tm; tm.names = shortName(i);
      uint32_t due = itemDue(i);
      if (i.kind == RKind::Return) { if (!due) tm.kind = 1; else tm.secs = t < due ? (long)(due - t) : 0; }
      else if (!due) tm.kind = 1;
      else if (p.hasReturn && !p.returnOkAt) {               // waits for the return pump: estimate from its due time
        if (!retDue) tm.kind = 1;
        else { uint32_t at = max<uint32_t>(due, retDue + i.backMin * 60); tm.secs = t < at ? (long)(at - t) : 0; tm.kind = 2; }
      } else {
        uint32_t at = max<uint32_t>(due, p.hasReturn ? p.returnOkAt + i.backMin * 60 : due);
        tm.secs = t < at ? (long)(at - t) : 0;
      }
      bool merged = false;                                  // group items that come back together
      for (RoutineTimer& o : r.timers) if (o.kind == tm.kind && labs(o.secs - tm.secs) < 30) { o.names += ", " + tm.names; merged = true; break; }
      if (!merged) r.timers.push_back(tm);
    }
    std::sort(r.timers.begin(), r.timers.end(), [](const RoutineTimer& a, const RoutineTimer& b) {
      if ((a.kind == 1) != (b.kind == 1)) return b.kind == 1; return a.secs < b.secs; });
    r.summary = r.untilFinished ? "Running " + mins(r.runningS) + DOT + (p.hasReturn ? "hold Finished when done" : "hold Resume when done")
                                : "Running" + String(DOT) + "hold to end early";
  }
  xSemaphoreGive(mtx);
  return r;
}

bool routineLocks(const String& key) {
  if (!p.active && !starting) return false;
  bool lock = false;
  xSemaphoreTake(mtx, portMAX_DELAY);
  for (const PItem& i : p.items) if (i.present && !i.back && i.key == key) lock = true;
  xSemaphoreGive(mtx);
  return lock;
}

void routinesFilterAlerts(std::vector<Alert>& alerts) {
  RoutineStatus r = routineStatus();
  if (!r.active && !r.starting) return;
  uint32_t pages = 0;
  xSemaphoreTake(mtx, portMAX_DELAY);
  for (const PItem& i : p.items) if (i.present && !i.back) pages |= 1u << kinfo(i.kind)->page;
  xSemaphoreGive(mtx);
  if (r.starting) pages |= (1u << PG_RUN) | (1u << PG_POWER);
  // drop what the routine causes on purpose (pump stopped...), but keep "... switched off" so each dial still says so
  alerts.erase(std::remove_if(alerts.begin(), alerts.end(), [pages](const Alert& a) {
    return a.page < 32 && ((pages >> a.page) & 1) && !a.text.endsWith("switched off"); }), alerts.end());
  Alert a; a.page = PG_SYS;
  if (r.fault) { a.level = Level::Alarm; a.pause = true; a.text = r.problem; }
  else { a.level = Level::Warn; a.pause = false; a.text = r.starting ? r.name + " starting" : r.name + DOT + (r.untilFinished ? "running " + mins(r.runningS) : String("running")); }
  alerts.insert(alerts.begin(), a);
}

// ---- settings page -------------------------------------------------------------------------------
String routinesJson() {
  static ReefState& st = *psNew<ReefState>();
  reefStateCopyInto(st);
  JsonDocument d;
  xSemaphoreTake(mtx, portMAX_DELAY);
  toJson(s_routines, d["routines"].to<JsonArray>());
  xSemaphoreGive(mtx);
  JsonArray cat = d["items"].to<JsonArray>();
  auto add = [&](const char* k, const String& label, const String& sock = "") {
    JsonObject o = cat.add<JsonObject>(); o["k"] = k; o["label"] = label; if (sock.length()) o["s"] = sock; };
  for (const RunPump& pm : st.run.pumps) if (pm.present) {
    if (pm.type == "return")  add("return", "Return pump (" + pm.name + ")");
    if (pm.type == "skimmer") add("skim", "Skimmer (" + pm.name + ")");
  }
  for (const PowerSocket& so : st.power.sockets) if (so.present) add("sock", so.name, so.name);
  if (st.ato.configured)    add("ato", "ReefATO+");
  if (st.dose.configured)   add("dose", "ReefDose (makes up missed doses)");
  if (st.dose2.configured)  add("dose2", "ReefDose 2 (makes up missed doses)");
  if (st.mat.configured)    add("mat", "ReefMat");
  if (st.led[0].configured) add("led1", "ReefLED 1");
  if (st.led[1].configured) add("led2", "ReefLED 2");
  if (st.wave[0].configured) add("wave1", "ReefWave 1");
  if (st.wave[1].configured) add("wave2", "ReefWave 2");
  d["running"] = p.active;
  String out; serializeJson(d, out);
  return out;
}
bool routinesSaveJson(const String& json, String& err) {
  if (p.active || starting) { err = "a routine is running - save it once it has finished"; return false; }
  JsonDocument d;
  if (deserializeJson(d, json)) { err = "bad data"; return false; }
  std::vector<Routine> rs;
  if (!fromJson(d["routines"].as<JsonArrayConst>(), rs, err)) return false;
  xSemaphoreTake(mtx, portMAX_DELAY);
  s_routines = rs; s_needDefaults = false;
  if (s_defaultsNoSockets) setNoSockets(false);           // edited: never replace them automatically
  saveFile();
  xSemaphoreGive(mtx);
  return true;
}
