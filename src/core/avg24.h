#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------------
// Rolling 24-hour, time-weighted averages kept in 24 hourly buckets.
// Buckets are keyed by the real clock hour (NTP), so they stay valid across
// reboots; the whole thing is saved to flash every minute (LittleFS) and on reboot.
// ---------------------------------------------------------------------------
class Avg24 {
 public:
  static constexpr int CH = 8;            // channels (power: 8 sockets, probes: 5 values)

  Avg24(const char* nvsKey, int channels) : key_(nvsKey), n_(channels) {}   // data allocated (PSRAM) on first use

  // Add one sample set (NAN = no value for that channel). Needs the clock to be set.
  void add(const float* v);
  // Average of the last 24 h for a channel (NAN if no data) and hours of data covered
  float avg(int ch) const;
  float hours() const;

  void load();                            // from flash (call once at start)
  void save();                            // to flash
  void saveIfDue();                       // saves once a minute
  void reset() { clear(); save(); }       // wipe (factory reset)
  void clearChannel(int ch);              // forget one channel (e.g. a probe that was switched off)

 private:
  struct Data {
    uint32_t magic;
    uint32_t stamp[24];                   // unix hour of each bucket (0 = empty)
    float    sum[24][CH];                 // value x seconds
    float    wt[24][CH];                  // seconds with a value
    float    secs[24];                    // seconds sampled
  };
  mutable Data* dp_ = nullptr;
  Data& D() const;                         // the data, in PSRAM
  const char* key_;
  int      n_;
  uint32_t lastMs_ = 0;
  uint32_t savedMs_ = 0;
  void clear();
  bool valid(int b, uint32_t nowHour) const { return D().stamp[b] && nowHour - D().stamp[b] < 24; }
};

extern Avg24 g_powerAvg;    // ReefControl Power sockets (watts)
extern Avg24 g_probeAvg;    // 0 temp, 1 pH, 2 salinity ppt, 3 SG, 4 ORP
