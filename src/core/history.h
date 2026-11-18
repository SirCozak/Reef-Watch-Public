#pragma once
// Reef Watch trend history (Lite and Pro).
// Readings are averaged into 5-minute points kept for 7 days, hourly points kept for 30 days, and daily
// totals (ATO top-up, dosing per head) kept for 30 days. Everything lives in one fixed-size file
// (about 30 KB) that is overwritten in place, so it can never grow. Saved every 30 minutes.
#include <Arduino.h>
#include <vector>
#include "reef_data.h"

enum HistMetric : uint8_t { HM_TEMP = 0, HM_PH, HM_SAL, HM_ORP, HM_POWER, HM_COUNT };
static constexpr int HIST_DAY_COLS = 9;      // 0 = ATO ml, 1..8 = dose heads (ReefDose 1-4, ReefDose 2 1-4) ml

void histBegin();                            // after LittleFS is usable: loads the file
void histTick(const ReefState& s);           // main loop, once a second
void histSaveIfDue();
void histClear();                            // factory reset

// Points for a range, oldest first; NAN = no reading. rangeH = 24, 168 (7 days) or 720 (30 days).
// maxPoints > 0 averages neighbouring points down to at most that many (for the screen).
struct HistSeries { std::vector<float> v; uint32_t endUnix = 0; uint32_t stepS = 300; };
HistSeries histSeries(HistMetric m, int rangeH, int maxPoints = 0);
// Daily totals for the last `days` days (oldest first, today last = so far today)
HistSeries histDaily(int col, int days);
// Average daily ATO top-up (ml) over up to `days` complete days before today; NAN if none recorded.
float histAtoDailyAvgMl(int days = 14);
// ATO top-up per day (ml) for the days-left estimate: Reef Watch's own daily totals (up to 14 days), else the
// ATO's last known daily average (saved by Reef Watch, so a reservoir reset on the ATO doesn't lose it), else
// today's top-up so far (as it stands). NAN if none of these is known yet.
float histAtoRateMl(const AtoState& a);
const char* histName(HistMetric m);          // "Temperature"
const char* histUnit(HistMetric m);          // "°C" (salinity: "SG" or "ppt" as set)
int histDecimals(HistMetric m);
