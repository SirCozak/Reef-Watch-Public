#include "psram.h"
#include "reef_data.h"
#include "settings.h"
#include "config.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <algorithm>

static ReefState& stateRef() { static ReefState* p = psNew<ReefState>(); return *p; }   // in PSRAM
#define s_state stateRef()
static SemaphoreHandle_t s_mutex = nullptr;

const char* const CLOUD_NAMES[CLOUD_N] = {"Control", "ATO", "Dose", "Dose 2", "Mat", "Run", "Power", "LED 1", "LED 2", "Wave 1", "Wave 2"};
String ReefState::cloudOffNames() const {
  String n; for (int i = 0; i < CLOUD_N; i++) if (cloudOff & (1u << i)) { if (n.length()) n += ", "; n += CLOUD_NAMES[i]; } return n;
}
int ReefState::cloudOffCount() const { int c = 0; for (int i = 0; i < CLOUD_N; i++) if (cloudOff & (1u << i)) c++; return c; }

void reefStateInit() { s_mutex = xSemaphoreCreateMutex(); }

void reefStateCopyInto(ReefState& out) {
  xSemaphoreTake(s_mutex, portMAX_DELAY);
  out = s_state;
  xSemaphoreGive(s_mutex);
}

void reefStateUpdate(void (*fn)(ReefState&, void*), void* ctx) {
  xSemaphoreTake(s_mutex, portMAX_DELAY);
  fn(s_state, ctx);
  xSemaphoreGive(s_mutex);
}

int waveCurrentIndex(const WaveState& w, int minutesNow, int* nextIdx) {
  int cur = -1, best = -1, nxt = -1, nxtSt = 100000;
  for (int i = 0; i < w.schedCount; i++) {
    int st = w.sched[i].st;
    if (st < 0) continue;
    if (st <= minutesNow && st > best) { best = st; cur = i; }
    if (st > minutesNow && st < nxtSt) { nxtSt = st; nxt = i; }
  }
  if (cur < 0) {                              // before first slot -> last slot from yesterday
    for (int i = 0; i < w.schedCount; i++) if (w.sched[i].st > best) { best = w.sched[i].st; cur = i; }
  }
  if (nxt < 0) {                              // after last slot -> first slot tomorrow
    nxtSt = 100000;
    for (int i = 0; i < w.schedCount; i++) if (w.sched[i].st >= 0 && w.sched[i].st < nxtSt) { nxtSt = w.sched[i].st; nxt = i; }
  }
  if (nextIdx) *nextIdx = nxt;
  return cur;
}

bool RunState::overskimActive() const {
  for (const RunPump& p : pumps)
    if (p.present && p.type == "skimmer" && p.state.indexOf("skim") >= 0) return true;
  return false;
}

Level levelFor(float v, const ProbeRange& r) {
  if (isnan(v) || !r.valid()) return Level::Unknown;
  if ((!isnan(r.amin) && v < r.amin) || (!isnan(r.amax) && v > r.amax)) return Level::Alarm;
  if (v < r.dmin || v > r.dmax) return Level::Warn;
  return Level::Ok;
}

float probeValue(const ControlState& c, ProbeKind k) {
  switch (k) {
    case PK_TEMP: return c.temp.value;
    case PK_PH:   return c.ph.value;
    case PK_ORP:  return c.orp.value;
    case PK_SAL:
      if (g_settings.salSG) return isnan(c.sg) ? pptToSg(c.sal.value) : c.sg;
      return c.sal.value;
  }
  return NAN;
}

ProbeRange deviceProbeRange(const ControlState& c, ProbeKind k) {
  const Settings& cfg = g_settings;
  ProbeRange r;
  if (c.devRangesLoaded) {
    switch (k) {
      case PK_TEMP: r = c.devTemp; break;
      case PK_PH:   r = c.devPh;   break;
      case PK_ORP:  r = c.devOrp;  break;
      case PK_SAL:
        r = c.devSal;
        if (r.valid() && c.devSalIsSg != cfg.salSG) {          // convert to the display unit
          float* f[4] = {&r.amin, &r.dmin, &r.dmax, &r.amax};
          for (float* p : f) if (!isnan(*p)) *p = cfg.salSG ? pptToSg(*p) : sgToPpt(*p);
        }
        break;
    }
  }
  return r;
}

ProbeRange probeRange(const ControlState& c, ProbeKind k) {
  if (g_settings.useDeviceRanges) { ProbeRange r = deviceProbeRange(c, k); if (r.valid()) return r; }
  return ownProbeRange(k);
}

ProbeRange ownProbeRange(ProbeKind k) {
  const Settings& cfg = g_settings;
  ProbeRange r;
  // Own settings: outside min/max = alarm (critical), outside the normal range = warning
  // (no normal range set: the outer 10 % of min..max)
  float lo, hi, nlo, nhi;
  switch (k) {
    case PK_TEMP: lo = cfg.tempMin; hi = cfg.tempMax; nlo = cfg.tempNLo; nhi = cfg.tempNHi; break;
    case PK_PH:   lo = cfg.phMin;   hi = cfg.phMax;   nlo = cfg.phNLo;   nhi = cfg.phNHi;   break;
    case PK_ORP:  lo = cfg.orpMin;  hi = cfg.orpMax;  nlo = cfg.orpNLo;  nhi = cfg.orpNHi;  break;
    default:      lo = cfg.salMin;  hi = cfg.salMax;  nlo = cfg.salNLo;  nhi = cfg.salNHi;  break;
  }
  if (isnan(nlo) || isnan(nhi) || nlo < lo || nhi > hi || nlo >= nhi) { float m = (hi - lo) * 0.10f; nlo = lo + m; nhi = hi - m; }
  if (k == PK_SAL && cfg.salSG) { lo = pptToSg(lo); hi = pptToSg(hi); nlo = pptToSg(nlo); nhi = pptToSg(nhi); }
  r.amin = lo; r.amax = hi; r.dmin = nlo; r.dmax = nhi;
  return r;
}

Level levelForRange(float v, float lo, float hi) {
  if (isnan(v)) return Level::Unknown;
  if (v < lo || v > hi) return Level::Alarm;
  float margin = (hi - lo) * 0.10f;
  if (v < lo + margin || v > hi - margin) return Level::Warn;
  return Level::Ok;
}

static uint8_t s_pg = PG_HOME;    // page for the alerts being added
// Set by Reef Watch Pro: true when Reef Watch itself switched this off (a Pro button, or a routine that is
// running). Anything else switched off – from the app, the cloud, or a device on its own – is red and holds
// the screen. The Lite can't tell who did it (it sends nothing), so there it stays amber.
bool (*g_offByReefWatch)(const String& key) = nullptr;
// pause: -1 = automatic (alarms pause, warnings don't), 0 = never, 1 = always (needs intervention)
static void add(std::vector<Alert>& out, Level l, const String& t, int pause = -1) {
  if (l != Level::Warn && l != Level::Alarm) return;
  Alert a; a.level = l; a.text = t; a.page = s_pg;   // (GCC 8 / C++11: no brace-init with default members)
  a.pause = pause < 0 ? (l == Level::Alarm) : pause == 1;
  out.push_back(a);
}
// "ReefLED 1 off by Reef Watch" (amber), "ReefLED 1 off unexpectedly" (red); on the Lite just "switched off" (amber)
static void addOff(std::vector<Alert>& out, const String& key, const String& dev) {
  if (!g_offByReefWatch)          add(out, Level::Warn, dev + " switched off");
  else if (g_offByReefWatch(key)) add(out, Level::Warn, dev + " off by Reef Watch");
  else                            add(out, Level::Alarm, dev + " off unexpectedly");
}

static bool stale(const DeviceMeta& d) {
  return d.configured && (!d.online || millis() - d.lastOkMs > STALE_AFTER_MS);
}

Level evaluateAlerts(const ReefState& s, std::vector<Alert>& out) {
  const Settings& cfg = g_settings;
  out.clear();

  // --- ReefControl probes --------------------------------------------------
  const ControlState& c = s.control;
  if (c.configured) {
    s_pg = PG_TEMP; if (stale(c)) add(out, Level::Warn, "ReefControl offline");
    s_pg = PG_HOME; if (c.leakPresent && c.leak) add(out, Level::Alarm, "LEAK DETECTED");
    auto probeIssue = [&](const ProbeReading& r, uint8_t pg, const char* nm) {
      if (r.present && r.fault) { s_pg = pg; add(out, Level::Warn, String(nm) + " probe error"); }
    };   // a probe switched off in the app is not an alert; a probe reporting an error is a warning
    probeIssue(c.ph, PG_PH, "pH");
    if (c.tempFromBackup) { s_pg = PG_TEMP; add(out, Level::Warn, "Backup sensor"); }
    if (c.tempNone)       { s_pg = PG_TEMP; add(out, Level::Warn, "No temperature reading"); }
    probeIssue(c.sal, PG_SAL, "Salinity");      probeIssue(c.orp, PG_ORP, "ORP");
    s_pg = PG_TEMP; if (c.temp.live()) add(out, levelFor(probeValue(c, PK_TEMP), probeRange(c, PK_TEMP)),
                                            String("Temp ") + String(c.temp.value, 1) + "\xC2\xB0" "C");
    s_pg = PG_PH;   if (c.ph.live())    add(out, levelFor(probeValue(c, PK_PH), probeRange(c, PK_PH)), String("pH ") + String(c.ph.value, 2));
    s_pg = PG_SAL;  if (c.sal.live())   add(out, levelFor(probeValue(c, PK_SAL), probeRange(c, PK_SAL)),
                                            cfg.salSG ? String("Salinity ") + sgText(probeValue(c, PK_SAL)) + " SG"
                                                      : String("Salinity ") + String(c.sal.value, 1) + " ppt");
    s_pg = PG_ORP;  if (c.orp.live())   add(out, levelFor(probeValue(c, PK_ORP), probeRange(c, PK_ORP)), String("ORP ") + String((int)c.orp.value));
  }

  // --- ReefATO+ -----------------------------------------------------------
  const AtoState& a = s.ato;
  if (a.configured) {
    s_pg = PG_ATO;
    if (stale(a)) add(out, Level::Warn, "ReefATO offline");
    // The ReefATO+ "mode" is "auto" when filling normally, "off", or the reason it stopped. Every stop
    // needs you (fix the cause, then Resume ATO on the Pro or in ReefBeat), so it's an alarm and holds the
    // screen. Seen so far: empty, pump_timeout (the pump ran longer than its limit), stalled / blockage,
    // missing_pump, port_malfunction, leak. A mode not known yet is a warning that names it.
    String m = a.mode, ml = a.mode; ml.toLowerCase();
    auto has = [&](const char* w) { return ml.indexOf(w) >= 0; };
    if (!a.online || ml.isEmpty() || ml == "auto") {}
    else if (ml == "off")          addOff(out, "dev:ato", "ATO");
    else if (has("empty"))         add(out, Level::Alarm, "ATO reservoir empty");
    else if (has("leak"))          add(out, Level::Alarm, "ATO leak");
    else if (has("timeout"))       add(out, Level::Alarm, "ATO pump timeout");
    else if (has("stall") || has("block")) add(out, Level::Alarm, "ATO pump blocked");
    else if (has("missing"))       add(out, Level::Alarm, "ATO pump missing");
    else if (has("malfunction") || has("error") || has("fault")) { String t = m; t.replace("_", " "); add(out, Level::Alarm, "ATO fault: " + t); }
    else                           { String t = m; t.replace("_", " "); add(out, Level::Warn, "ATO mode: " + t); }
    if (a.leakStatus.length() && a.leakStatus != "dry") add(out, Level::Alarm, "ATO LEAK: " + a.leakStatus);
    if (!isnan(a.daysLeft) && a.daysLeft < cfg.atoWarnDays && !has("empty"))
      add(out, Level::Warn, "ATO " + String(a.daysLeft, 0) + " days left");
  }

  // --- ReefDose (and optional second ReefDose) -----------------------------
  for (int k = 0; k < 2; k++) {
    const DoseState& d = k ? s.dose2 : s.dose;
    if (!d.configured) continue;
    s_pg = k ? PG_DOSE2 : PG_DOSE;
    String dev = k ? "ReefDose 2" : "ReefDose";
    if (stale(d)) add(out, Level::Warn, dev + " offline");
    else if (d.mode == "off") addOff(out, k ? "dev:dose2" : "dev:dose", dev);
    for (int i = 0; i < 4; i++) {
      const DoseHead& h = d.heads[i];
      if (!h.present || (isnan(h.remainingDays) && h.stockLevel.isEmpty())) continue;
      if (h.stockLevel == "no_auto_dose") continue;
      if (h.state.length() && h.state != "on") continue;   // head switched off: its days left mean nothing  // no daily dose set up: 0 days left means nothing, not empty
      String nm = h.name.length() ? h.name : dev + " head " + String(i + 1);
      // Running low is NOT an alert (the Dose page shows it in amber); only an empty container
      // takes over the screen.
      bool empty = h.remainingDays < 1 || h.stockLevel.indexOf("empty") >= 0 || h.stockLevel == "out";
      if (empty) add(out, Level::Alarm, nm + " empty");
    }
  }

  // --- ReefMat ------------------------------------------------------------
  const MatState& mt = s.mat;
  if (mt.configured) {
    s_pg = PG_MAT;
    if (stale(mt)) add(out, Level::Warn, "ReefMat offline");
    // Running low is NOT an alert (the page shows it in amber); only a finished roll or a
    // jam/fault takes over the screen.
    // The roll counter reaching 0 is only an estimate: a warning. The alarm is the ReefMat's own end-of-roll report.
    String m = mt.mode;
    bool finished = mt.finished;
    bool jammed   = m.indexOf("jam") >= 0 || m.indexOf("stuck") >= 0 || m.indexOf("error") >= 0 || m.indexOf("fault") >= 0
                 || m.indexOf("block") >= 0 || m.indexOf("motor") >= 0;
    if (!stale(mt) && m == "off") addOff(out, "dev:mat", "ReefMat");
    if (finished)    add(out, Level::Alarm, "Fleece roll finished");
    else if (mt.nearlyEmpty && !stale(mt)) add(out, Level::Warn, "Fleece nearly finished");
    else if (jammed) add(out, Level::Alarm, mt.nearEnd ? String("ReefMat jammed - the roll may have run out") : "ReefMat jammed: " + m);
    (void)cfg.matWarnDays;
  }

  // --- ReefRun --------------------------------------------------------------
  const RunState& r = s.run;
  if (r.configured) {
    s_pg = PG_RUN;
    if (stale(r)) add(out, Level::Warn, "ReefRun offline");
    else {
      if (r.mode.length() && r.mode != "auto") add(out, Level::Warn, "ReefRun: " + r.mode + " mode");
      for (int pi = 0; pi < 2; pi++) {
        const RunPump& p = r.pumps[pi];
        if (!p.present) continue;
        String nm = p.type == "return" ? "Return pump" : p.type == "skimmer" ? "Skimmer" : p.name;
        if (p.missing)                    add(out, Level::Alarm, nm + " missing");
        else if (!p.scheduleEnabled)      addOff(out, "pump" + String(pi + 1), nm);   // paused (Reef Watch Pro / app)
        else if (p.state == "full-cup")   add(out, Level::Warn, "Skimmer cup full", 1);           // amber, but needs emptying
        else if (p.type == "skimmer" && p.state.indexOf("skim") >= 0) add(out, Level::Warn, "Overskim protection active");     // skimmer dials itself back: warning only
        else if (p.state.length() && p.state != "operational")
          add(out, p.type == "return" ? Level::Alarm : Level::Warn, nm + ": " + p.state, 1);   // pump stopped
      }
    }
  }

  // --- ReefPower / LEDs / Waves: offline + non-auto modes ---------------------
  s_pg = PG_POWER;
  if (s.power.configured && stale(s.power)) add(out, Level::Warn, "ReefPower offline");
  else if (s.power.configured) {
    if (s.power.mode.length() && s.power.mode != "auto") add(out, Level::Warn, "ReefPower: " + s.power.mode + " mode");
    // a named socket set to off (from Reef Watch Pro or the app); unnamed spare sockets are left alone
    for (int i = 0; i < s.power.count && i < 8; i++) {
      const PowerSocket& so = s.power.sockets[i];
      if (so.present && so.mode == "off" && so.name.length() && !so.name.startsWith("Socket"))
        addOff(out, "sock" + String(so.number), so.name);
    }
  }
  for (int i = 0; i < 2; i++) {
    s_pg = PG_LED;
    if (s.led[i].configured && stale(s.led[i])) add(out, Level::Warn, "ReefLED " + String(i + 1) + " offline");
    else if (s.led[i].configured && s.led[i].mode == "off") addOff(out, "dev:led" + String(i), "ReefLED " + String(i + 1));
    s_pg = PG_WAVE;
    if (s.wave[i].configured && stale(s.wave[i])) add(out, Level::Warn, "ReefWave " + String(i + 1) + " offline");
    else if (s.wave[i].configured && s.wave[i].mode == "off")
      addOff(out, "dev:wave" + String(i), "ReefWave " + String(i + 1));
    else if (s.wave[i].configured && s.wave[i].mode.length() && s.wave[i].mode != "auto")
      add(out, Level::Warn, "ReefWave " + String(i + 1) + ": " + s.wave[i].mode);
  }

#ifdef REEF_PRO
  // --- nothing answering at all: usually Reef Watch itself has lost Wi-Fi (red; SYSTEM shows DEVICE OFFLINE 0/n)
  {
    const DeviceMeta* dv[] = { &s.control, &s.ato, &s.dose, &s.dose2, &s.mat, &s.run, &s.power,
                               &s.led[0], &s.led[1], &s.wave[0], &s.wave[1], &s.feeder };
    int nc = 0, on = 0;
    for (auto* d : dv) if (d->configured) { nc++; if (d->online) on++; }
    if (nc && !on) { s_pg = PG_SYS; add(out, Level::Alarm, "No devices answering"); }
  }
#endif

  // --- EHEIM autofeeder+ (optional): offline, food low (amber), drum empty (red) --------------------
  if (s.feeder.configured) {
    s_pg = PG_FEED;                                // Pro: FEEDER button, and its dial on the Alarms screen; Lite: the Feeder page
    if (stale(s.feeder)) add(out, Level::Warn, "Autofeeder offline");
    else if (s.feeder.online && s.feeder.levelState == 2) add(out, Level::Alarm, "Feeder empty");
    else if (s.feeder.online && s.feeder.levelState == 1) add(out, Level::Warn, "Feeder food low");
  }

  std::stable_sort(out.begin(), out.end(),
                   [](const Alert& x, const Alert& y) { return (int)x.level > (int)y.level; });

  if (out.empty()) {
    bool any = c.configured || a.configured || s.dose.configured || s.dose2.configured || mt.configured || r.configured || s.power.configured;
    return any ? Level::Ok : Level::Unknown;
  }
  return out.front().level;
}
