// Reef Watch trend history (see history.h).
#include "history.h"
#include "settings.h"
#include <LittleFS.h>
#include <time.h>
#include <Preferences.h>

static constexpr uint32_t MAGIC = 0x48495331;           // "HIS1"
static constexpr int FINE_N = 7 * 288;                   // 5-minute points, 7 days
static constexpr int HOUR_N = 30 * 24;                   // hourly points, 30 days
static constexpr int DAY_N = 30;                         // daily totals, 30 days
static constexpr int16_t NONE = INT16_MIN;
static const char* PATH = "/hist.bin";
static const uint32_t SAVE_MS = 30UL * 60UL * 1000UL;

struct HistData {
  uint32_t magic;
  uint32_t fineSlot;                    // unix/300 of the newest 5-minute point
  uint32_t hourSlot;                    // unix/3600 of the newest hourly point
  uint32_t daySlot;                     // local day number of the newest daily row
  int16_t  fine[FINE_N][HM_COUNT];
  int16_t  hour[HOUR_N][HM_COUNT];
  int16_t  day[DAY_N][HIST_DAY_COLS];
};
static HistData* d = nullptr;           // ~30 KB, allocated once
static bool s_fsOk = false, s_dirty = false;
static uint32_t s_savedMs = 0;
// running sums for the current 5-minute and hourly point
static double fSum[HM_COUNT], hSum[HM_COUNT]; static uint32_t fCnt[HM_COUNT], hCnt[HM_COUNT];

static const float SCALE[HM_COUNT] = {100.f, 1000.f, 100.f, 1.f, 1.f};    // temp, pH, salinity ppt, ORP, W
static int16_t enc(float v, float k) { if (isnan(v)) return NONE; float x = roundf(v * k); return x < -32767 ? -32767 : x > 32767 ? 32767 : (int16_t)x; }
static float dec(int16_t v, float k) { return v == NONE ? NAN : v / k; }

static uint32_t nowUnix() { time_t t = time(nullptr); return t > 1700000000 ? (uint32_t)t : 0; }
static uint32_t localDay(uint32_t t) {                   // local calendar day number
  time_t tt = t; struct tm lt; localtime_r(&tt, &lt);
  lt.tm_hour = 12; lt.tm_min = 0; lt.tm_sec = 0;          // midday avoids DST edge cases
  return (uint32_t)(mktime(&lt) / 86400);
}

static void wipe() {
  memset(d, 0, sizeof *d); d->magic = MAGIC;
  for (int i = 0; i < FINE_N; i++) for (int m = 0; m < HM_COUNT; m++) d->fine[i][m] = NONE;
  for (int i = 0; i < HOUR_N; i++) for (int m = 0; m < HM_COUNT; m++) d->hour[i][m] = NONE;
  for (int i = 0; i < DAY_N; i++) for (int c = 0; c < HIST_DAY_COLS; c++) d->day[i][c] = NONE;
}

void histBegin() {
  if (!d) d = (HistData*)ps_malloc(sizeof(HistData));
  if (!d) d = (HistData*)malloc(sizeof(HistData));
  if (!d) return;
  wipe();
  s_fsOk = LittleFS.begin(true);
  if (!s_fsOk) return;
  File f = LittleFS.open(PATH, "r");
  if (f) {
    if (f.size() == sizeof(HistData)) { f.read((uint8_t*)d, sizeof(HistData)); if (d->magic != MAGIC) wipe(); }
    f.close();
  }
  s_savedMs = millis();
}

static void save() {
  if (!d || !s_fsOk) return;
  String tmp = String(PATH) + ".tmp";
  File f = LittleFS.open(tmp, "w"); if (!f) return;
  bool ok = f.write((const uint8_t*)d, sizeof(HistData)) == sizeof(HistData);
  f.close();
  if (ok) { LittleFS.remove(PATH); LittleFS.rename(tmp, PATH); s_dirty = false; }
  s_savedMs = millis();
}
void histSaveIfDue() { if (s_dirty && millis() - s_savedMs > SAVE_MS) save(); }
void histClear() { if (!d) return; wipe(); save(); }

// move a ring forward to `slot`, blanking any slots that were skipped (Reef Watch off, no clock...)
template <int N, int C> static void advance(int16_t (&ring)[N][C], uint32_t& cur, uint32_t slot) {
  if (cur == 0 || slot - cur >= (uint32_t)N) { for (int i = 0; i < N; i++) for (int c = 0; c < C; c++) ring[i][c] = NONE; }
  else for (uint32_t s = cur + 1; s <= slot; s++) for (int c = 0; c < C; c++) ring[s % N][c] = NONE;
  cur = slot;
}


static float s_atoAvgSaved = NAN;                       // last ATO daily average seen (ml), also kept in NVS
static bool  s_atoAvgLoaded = false;                    // NVS read once (each read briefly stalls the chip)
static void loadAtoAvg() { if (s_atoAvgLoaded) return; Preferences p; p.begin("rwhist", true); s_atoAvgSaved = p.getFloat("atoAvg", NAN); p.end(); s_atoAvgLoaded = true; }
static void rememberAtoAvg(float ml) {
  loadAtoAvg();
  if (!isnan(s_atoAvgSaved) && fabsf(ml - s_atoAvgSaved) < s_atoAvgSaved * 0.02f) return;   // only real changes (saves flash)
  s_atoAvgSaved = ml;
  Preferences p; p.begin("rwhist", false); p.putFloat("atoAvg", ml); p.end();
}
void histTick(const ReefState& s) {
  if (!d) return;
  uint32_t t = nowUnix(); if (!t) return;
  const ControlState& c = s.control;
  float v[HM_COUNT] = {
    c.configured && c.online && !isnan(c.temp.value) && !c.tempNone ? probeValue(c, PK_TEMP) : NAN,
    c.configured && c.online && c.ph.live() ? c.ph.value : NAN,
    c.configured && c.online && c.sal.live() ? c.sal.value : NAN,     // stored as ppt
    c.configured && c.online && c.orp.live() ? c.orp.value : NAN,
    s.power.configured && s.power.online ? s.power.totalW : NAN };
  // 5-minute points
  uint32_t fs = t / 300;
  if (fs != d->fineSlot) {
    if (d->fineSlot && fs > d->fineSlot) {
      int16_t* row = d->fine[d->fineSlot % FINE_N];
      for (int m = 0; m < HM_COUNT; m++) row[m] = fCnt[m] ? enc(fSum[m] / fCnt[m], SCALE[m]) : NONE;
    }
    if (fs > d->fineSlot) advance(d->fine, d->fineSlot, fs); else d->fineSlot = fs;
    for (int m = 0; m < HM_COUNT; m++) { fSum[m] = 0; fCnt[m] = 0; }
    s_dirty = true;
  }
  // hourly points
  uint32_t hs = t / 3600;
  if (hs != d->hourSlot) {
    if (d->hourSlot && hs > d->hourSlot) {
      int16_t* row = d->hour[d->hourSlot % HOUR_N];
      for (int m = 0; m < HM_COUNT; m++) row[m] = hCnt[m] ? enc(hSum[m] / hCnt[m], SCALE[m]) : NONE;
    }
    if (hs > d->hourSlot) advance(d->hour, d->hourSlot, hs); else d->hourSlot = hs;
    for (int m = 0; m < HM_COUNT; m++) { hSum[m] = 0; hCnt[m] = 0; }
  }
  for (int m = 0; m < HM_COUNT; m++) if (!isnan(v[m])) { fSum[m] += v[m]; fCnt[m]++; hSum[m] += v[m]; hCnt[m]++; }

  // remember the ATO's own daily average (it is wiped on the ATO when the reservoir is reset)
  if (s.ato.configured && s.ato.online && s.ato.dailyAvgMl > 50) rememberAtoAvg(s.ato.dailyAvgMl);
  // daily totals: today's running totals as reported by the devices (they reset at midnight)
  float day[HIST_DAY_COLS];
  day[0] = s.ato.configured && s.ato.online ? s.ato.todayMl : NAN;
  for (int k = 0; k < 2; k++) {
    const DoseState& ds = k ? s.dose2 : s.dose;
    for (int h = 0; h < 4; h++) day[1 + k * 4 + h] = ds.configured && ds.online && ds.heads[h].present ? ds.heads[h].dosedTodayMl : NAN;
  }
  uint32_t ld = localDay(t);
  if (ld != d->daySlot) {
    if (d->daySlot && ld > d->daySlot) advance(d->day, d->daySlot, ld); else d->daySlot = ld;
    s_dirty = true;
  }
  int16_t* row = d->day[d->daySlot % DAY_N];
  for (int k = 0; k < HIST_DAY_COLS; k++) if (!isnan(day[k])) {
    // the latest running total; a device still showing yesterday's total for a moment after midnight
    // is corrected as soon as it resets
    row[k] = enc(day[k], k == 0 ? 1.f : 10.f);
  }
}

const char* histName(HistMetric m) {
  switch (m) { case HM_TEMP: return "Temperature"; case HM_PH: return "pH"; case HM_SAL: return "Salinity";
               case HM_ORP: return "ORP"; case HM_POWER: return "Power"; default: return ""; }
}
const char* histUnit(HistMetric m) {
  switch (m) { case HM_TEMP: return "\xC2\xB0" "C"; case HM_PH: return ""; case HM_SAL: return g_settings.salSG ? "SG" : "ppt";
               case HM_ORP: return "mV"; case HM_POWER: return "W"; default: return ""; }
}
int histDecimals(HistMetric m) {
  switch (m) { case HM_TEMP: return 1; case HM_PH: return 2; case HM_SAL: return g_settings.salSG ? 3 : 1; default: return 0; }
}
static float show(HistMetric m, float v) { return (m == HM_SAL && g_settings.salSG && !isnan(v)) ? pptToSg(v) : v; }

HistSeries histSeries(HistMetric m, int rangeH, int maxPoints) {
  HistSeries out;
  if (!d || m >= HM_COUNT) return out;
  bool fine = rangeH <= 168;
  int n = fine ? rangeH * 12 : min(rangeH, HOUR_N);
  out.stepS = fine ? 300 : 3600;
  uint32_t cur = fine ? d->fineSlot : d->hourSlot;
  out.endUnix = cur * out.stepS;
  out.v.reserve(n);
  for (int i = n - 1; i >= 0; i--) {
    uint32_t slot = cur - i;
    float x;
    if (i == 0) {                                         // the point still being collected: average so far
      double sum = fine ? fSum[m] : hSum[m]; uint32_t cnt = fine ? fCnt[m] : hCnt[m];
      x = cnt ? (float)(sum / cnt) : NAN;
    } else x = dec(fine ? d->fine[slot % FINE_N][m] : d->hour[slot % HOUR_N][m], SCALE[m]);
    out.v.push_back(show(m, x));
  }
  if (maxPoints > 0 && (int)out.v.size() > maxPoints) {   // average neighbours down for a small chart
    int k = (out.v.size() + maxPoints - 1) / maxPoints;
    std::vector<float> r;
    for (size_t i = 0; i < out.v.size(); i += k) {
      double s = 0; int c = 0;
      for (size_t j = i; j < i + k && j < out.v.size(); j++) if (!isnan(out.v[j])) { s += out.v[j]; c++; }
      r.push_back(c ? (float)(s / c) : NAN);
    }
    out.v.swap(r); out.stepS *= k;
  }
  return out;
}

HistSeries histDaily(int col, int days) {
  HistSeries out; out.stepS = 86400;
  if (!d || col < 0 || col >= HIST_DAY_COLS) return out;
  days = min(days, DAY_N);
  float sc = col == 0 ? 1.f : 10.f;
  for (int i = days - 1; i >= 0; i--) out.v.push_back(dec(d->day[(d->daySlot - i) % DAY_N][col], sc));
  out.endUnix = nowUnix();
  return out;
}

float histAtoDailyAvgMl(int days) {
  if (!d || !d->daySlot) return NAN;
  days = min(days, DAY_N - 1);
  double sum = 0; int n = 0;
  for (int i = 1; i <= days; i++) {                       // i = 0 is today, still running
    int16_t v = d->day[(d->daySlot - i) % DAY_N][0];
    if (v != NONE && v > 0) { sum += v; n++; }
  }
  return n ? (float)(sum / n) : NAN;
}

float histAtoRateMl(const AtoState& a) {
  float own = histAtoDailyAvgMl(14);
  if (!isnan(own) && own > 50) return own;
  loadAtoAvg();
  if (!isnan(s_atoAvgSaved) && s_atoAvgSaved > 50) return s_atoAvgSaved;
  // only today recorded so far: use today's top-up as it stands (one entry, not scaled up)
  if (!isnan(a.todayMl) && a.todayMl > 50) return a.todayMl;
  return NAN;
}
