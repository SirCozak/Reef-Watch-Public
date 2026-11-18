#include "psram.h"
#include "avg24.h"
#include <LittleFS.h>
#include <time.h>

static constexpr uint32_t MAGIC = 0xA7624A01;
Avg24 g_powerAvg("pwr", 8);
Avg24 g_probeAvg("prb", 5);

static uint32_t unixHour() {
  time_t t = time(nullptr);
  return t > 1700000000 ? (uint32_t)(t / 3600) : 0;
}

void Avg24::clear() { memset(&D(), 0, sizeof(Data)); D().magic = MAGIC; }

void Avg24::add(const float* v) {
  uint32_t h = unixHour();
  uint32_t now = millis();
  if (!h) { lastMs_ = now; return; }                 // clock not set yet
  int b = h % 24;
  if (D().stamp[b] != h) {                            // new hour: reuse the bucket from 24 h ago
    D().stamp[b] = h;
    for (int c = 0; c < CH; c++) { D().sum[b][c] = 0; D().wt[b][c] = 0; }
    D().secs[b] = 0;
  }
  if (lastMs_ && now - lastMs_ < 300000UL) {         // ignore gaps (offline / reboot)
    float dt = (now - lastMs_) / 1000.0f;
    for (int c = 0; c < n_; c++) if (!isnan(v[c])) { D().sum[b][c] += v[c] * dt; D().wt[b][c] += dt; }
    D().secs[b] += dt;
  }
  lastMs_ = now;
}

float Avg24::avg(int ch) const {
  uint32_t h = unixHour(); if (!h) return NAN;
  double s = 0, w = 0;
  for (int b = 0; b < 24; b++) if (valid(b, h)) { s += D().sum[b][ch]; w += D().wt[b][ch]; }
  return w > 0 ? (float)(s / w) : NAN;
}

float Avg24::hours() const {
  uint32_t h = unixHour(); if (!h) return 0;
  double s = 0;
  for (int b = 0; b < 24; b++) if (valid(b, h)) s += D().secs[b];
  return (float)(s / 3600.0);
}

// Stored as small files on the board's 3 MB LittleFS partition rather than in NVS:
// LittleFS spreads writes over the whole partition, so saving every minute is fine
// for flash wear (roughly 1-2 erases per block per day).
static bool fsReady() {
  static int state = -1;                              // -1 unknown, 0 failed, 1 ok
  if (state < 0) state = LittleFS.begin(true) ? 1 : 0; // formats on first use
  return state == 1;
}

void Avg24::load() {
  if (!fsReady()) return;
  String path = String("/avg_") + key_ + ".bin";
  File f = LittleFS.open(path, "r");
  if (!f) return;
  Data tmp;
  if (f.size() == sizeof tmp && f.read((uint8_t*)&tmp, sizeof tmp) == sizeof tmp && tmp.magic == MAGIC) D() = tmp;
  f.close();
  Serial.printf("[avg] %s loaded\n", key_);
}

void Avg24::save() {
  if (!fsReady()) return;
  String path = String("/avg_") + key_ + ".bin", tmpPath = path + ".tmp";
  File f = LittleFS.open(tmpPath, "w");
  if (!f) return;
  bool ok = f.write((const uint8_t*)&D(), sizeof(Data)) == sizeof(Data);
  f.close();
  if (ok) { LittleFS.remove(path); LittleFS.rename(tmpPath, path); }   // never leave a half-written file
  savedMs_ = millis();
}

void Avg24::saveIfDue() {
#ifdef REEF_PRO
  // Pro: flash writes briefly disturb the 7" panel's picture, so save every 15 minutes
  if (unixHour() && millis() - savedMs_ >= 15UL * 60000UL) save();
#else
  if (unixHour() && millis() - savedMs_ >= 60000UL) save();          // every minute
#endif
}

void Avg24::clearChannel(int ch) {
  if (ch < 0 || ch >= CH) return;
  bool any = false;
  for (int b = 0; b < 24; b++) { any |= D().wt[b][ch] > 0; D().sum[b][ch] = 0; D().wt[b][ch] = 0; }
  if (any) save();
}

Avg24::Data& Avg24::D() const {
  if (!dp_) { dp_ = (Data*)psAlloc(sizeof(Data)); memset(dp_, 0, sizeof(Data)); dp_->magic = MAGIC; }
  return *dp_;
}
