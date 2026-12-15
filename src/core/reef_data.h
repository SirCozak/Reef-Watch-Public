#pragma once
#include <Arduino.h>
#include <vector>

// ---------------------------------------------------------------------------
// Snapshot of everything read from the Red Sea devices' local HTTP API.
// Written by the poller task (core 0), copied by the UI (core 1) under a mutex.
// ---------------------------------------------------------------------------

enum class Level : uint8_t { Unknown = 0, Ok, Warn, Alarm };

struct DeviceMeta {
  bool     configured = false;   // has an IP address
  bool     online     = false;   // last poll succeeded
  uint32_t lastOkMs   = 0;       // millis() of last good poll
  String   error;                // last error, for the System page
  String   model;                // from /device-info (hw_model) if available
};

struct ProbeReading {
  bool  present = false;
  float value   = NAN;
  String status;                 // raw "status" string from the device
  uint32_t calibrated = 0;       // last_adjustment_date = last OFFSET adjustment (not calibration!)
  String   uid;                  // probe id, e.g. "0x00AE4"
  String   type;                 // "ph", "ec", "orp", "temperature"
  bool     disabled = false;     // switched off in the ReefBeat app (status "disabled")
  bool     fault    = false;     // reporting a sensor error (level "sensor_data_error")
  bool     live() const { return present && !disabled && !fault; }
};

// Alarm ranges as set in the ReefBeat app (/probe/config "ranges"):
// [acceptable min, desired min, desired max, acceptable max]
struct ProbeRange {
  float amin = NAN, dmin = NAN, dmax = NAN, amax = NAN;
  bool valid() const { return !isnan(dmin) && !isnan(dmax); }
};

struct ControlState : DeviceMeta {
  ProbeReading temp, ph, orp, sal;   // sal = EC probe expressed as ppt
  float sg = NAN;                    // specific gravity, if reported
  bool  leakPresent = false;
  bool  leak        = false;
  // Temperature sources (the one shown is the first available in the owner's order, see settings tempOrder)
  float tempPh = NAN, tempEc = NAN;   // temperature from the pH/Temp and Salinity/Temp probes
  bool  tempPhOk = false, tempEcOk = false;
  bool  tempFromBackup = false;      // shown temperature is not from the first source in the order
  bool  tempNone = false;            // no source available
  String tempSource;                 // "ph", "ec", "ato" or "power"
  // ranges read from the ReefControl (as set in the ReefBeat app)
  ProbeRange devTemp, devPh, devSal, devOrp;
  bool       devSalIsSg = true;      // unit of devSal ("sg" or ppt)
  bool       devRangesLoaded = false;
  // rolling 24 h averages, worked out on the board from every reading (RAM only)
  float avgTemp = NAN, avgPh = NAN, avgSal = NAN, avgSg = NAN, avgOrp = NAN;
  float avgHours = 0;
};

struct AtoState : DeviceMeta {
  String waterLevel;                 // "desired", "low", ... as reported
  String mode;                       // "auto", or fault: empty/stalled/timeout/leak/...
  float  tempC        = NAN;         // ato_sensor.current_read (ATO probe temperature)
  bool   tempOk       = false;       // sensor connected, temperature enabled, no sensor error
  String leakStatus;                 // leak_sensor.status: "dry" when OK
  float  volumeLeftMl = NAN;
  float  todayMl      = NAN;
  float  dailyAvgMl   = NAN;
  float  daysLeft     = NAN;
  int    todayFills   = -1;
};

struct DoseHead {
  bool   present = false;
  String name;                       // supplement short name, if known
  float  remainingDays = NAN;
  float  remainingMl   = NAN;
  float  containerMl   = NAN;         // left in the container (ml), /head/N/settings "container_volume"
  float  dosedTodayMl  = NAN;         // auto + manual dosed so far today (ml)
  float  dailyMl       = NAN;
  float  manualTodayMl = NAN;         // "manual_dosed_today" (ml)
  String state;                       // "state": "on" / "off" (head switched off in ReefBeat)
  String stockLevel;                  // "stock_level": "high", ... as reported         // daily target (ml), "daily_dose"
};

struct DoseState : DeviceMeta {
  String   mode;                      // "auto", "off", ...
  DoseHead heads[4];
  int      headCount = 0;
  bool     namesLoaded = false;
  bool     bundled = false;           // "bundled_heads": Red Sea 4-part program (Reef Foundation / Reef Energy...) in use
};

struct MatState : DeviceMeta {
  String mode;
  String rollLevel;                  // roll_level: "full", ... (verified "full" on RSMAT)
  float  rollRemainingM = NAN;
  float  daysLeft       = NAN;
  float  todayCm        = NAN;
  float  dailyAvgCm     = NAN;
  bool   advancing      = false;     // is_advancing
  // roll fitted, from /dashboard "material" (sent back as-is by New roll on Reef Watch Pro)
  String matName;                    // e.g. "35 Meter"
  float  matDiameter = NAN, matThickness = NAN;
  // Roll end. The ReefMat's remaining_length is an estimate (rolls vary, some is used when fitting);
  // only the ReefMat's own status (roll_level / mode "end", "empty", "finish") means the roll has run out.
  float  totalUsedM    = NAN;        // used since this roll was fitted (total_usage, cm -> m)
  float  estRemainingM = NAN;        // left: from your last real roll length if known, else the ReefMat's figure
  float  estDaysLeft   = NAN;
  float  overrunM      = 0;          // used beyond the expected roll length (counter at 0 and still running)
  bool   finished      = false;      // the ReefMat itself reports the roll has run out
  bool   nearlyEmpty   = false;      // the estimate is at 0 but the ReefMat is still running
  bool   learned       = false;      // estimates use your measured roll length
  bool   jammed        = false;      // the ReefMat reports a jam / blockage / motor fault
  bool   nearEnd       = false;      // 90 % or more of the expected roll used: a jam now probably means the roll ran out
};

// ReefRun (return pump + skimmer controller)
struct RunPump {
  bool   present = false;
  String name, type, state;          // type: return/skimmer; state: operational, full-cup, ...
  int    intensity = -1;             // %
  float  tempC = NAN;
  bool   missing = false;
  bool   scheduleEnabled = true;     // false = paused (from /dashboard "schedule_enabled")
};
struct RunState : DeviceMeta {
  String  mode;
  RunPump pumps[2];
  // from /pump/settings (verified: overskimming.{enabled,threshold}, fullcup_enabled)
  bool    settingsLoaded  = false;
  bool    overskimEnabled = false;
  int     overskimThreshold = -1;
  bool    fullcupEnabled  = false;
  bool    overskimActive() const;      // skimmer state reports an overskim event
};

// ReefControl Power (RSPOWER6/8) smart sockets
struct PowerSocket {
  bool   present = false;
  int    number = -1;                // socket number on the device (0-based)
  String prevMode;                   // "prev_mode" reported by the device
  String name, mode, state;          // mode: on/off/sensor/schedule; state: on/standby/unknown
  float  watts = NAN;
  float  avgW  = NAN;                // rolling 24 h average, worked out on the board
  bool   isOn() const { return mode == "on" || state == "on"; }
};
struct PowerState : DeviceMeta {
  String      mode;
  PowerSocket sockets[8];
  int         count = 0;
  float       totalW = NAN;
  float       avgTotalW = NAN;       // rolling 24 h average of the total
  float       avgHours  = 0;         // how many hours the average covers so far (max 24)
  float       backupTempC = NAN;     // optional backup temperature sensor on the Power (dashboard "temperature"; null when none)
};

// ReefLED G2
struct LedState : DeviceMeta {
  String mode, program, moonName;
  int    intensity = -1, moonPct = -1;
  int    kelvin = -1;                // colour temperature (manual.kelvin), as shown in the ReefBeat app
  float  tempC = NAN, fanPct = NAN;
  float  white = NAN, blue = NAN, moon = NAN;   // channel levels % (manual.white/blue/moon)
  bool   moonlight() const { return !isnan(moon) && moon > 0 && (isnan(white) || white <= 0) && (isnan(blue) || blue <= 0); }
  bool   acclimation = false;
  // today's program from the light's own schedule (/auto/<day>, /clouds/<day>, /offset); minutes since local
  // midnight, before the staggered-sunrise offset (add offsetMin). -1 = unknown (firmware without these endpoints)
  int    day = -1;                   // dashboard current_program.active_preset: the weekday of the /auto/<day> in use
  int    riseMin = -1, setMin = -1;  // white/blue on .. off
  int    cloudFrom = -1, cloudTo = -1;
  int8_t cloudKind = -1;             // 0 no clouds today, 1 low, 2 medium, 3 high
  int    offsetMin = 0;              // staggered sunrise: this light's day starts (and ends) this many minutes late
  uint32_t schedMs = 0;              // when the schedule was last read
};

// ReefWave
struct WaveInterval { String name, type, direction; int fti = -1, rti = -1, st = -1; int frt = -1, rrt = -1; };   // frt/rrt: forward/reverse run time (minutes)
struct WaveState : DeviceMeta {
  String       mode;
  WaveInterval sched[16];
  int          schedCount = 0;
};

// EHEIM autofeeder+ (optional, Pro). Read over its local WebSocket (ws://<ip>/ws, FEEDER_DATA).
struct FeederState : DeviceMeta {
  String  mac;                     // the feeder's address; every packet is sent "to" it
  float   weight = NAN;            // drum weight (g) from its scale, after the zero point
  int     levelPct = -1;           // food level % (level[0])
  int     levelState = -1;         // level[1]: 0 green, 1 yellow (low), 2 red (empty), 5 measuring
  int     nFeeds = 0;              // the feeding plan (up to 4 feeds; the feeder's 8th entry)
  uint8_t days = 0x7F;             // days it applies to: bit 0 Monday .. bit 6 Sunday (entries 1-7 not empty)
  int16_t feedMin[4] = {0};        // minutes since midnight
  uint8_t feedTurns[4] = {0};      // drum turns at each feed
  bool    overfeeding = false, feedingBreak = false, breakDay = false;
  int     sollReg = 0;             // filter speed change while feeding (kept as it is)
  String  sync, partner;           // the linked filter (kept as it is)
  String  config;                  // the whole "configuration" list as the feeder sent it (written back on save)
  bool    busy = false;            // a command is waiting to be sent
};

// device index for the ReefBeat cloud bits (same order as the System page's device list)
enum CloudDev : uint8_t { CLOUD_CONTROL, CLOUD_ATO, CLOUD_DOSE, CLOUD_DOSE2, CLOUD_MAT, CLOUD_RUN, CLOUD_POWER,
                          CLOUD_LED1, CLOUD_LED2, CLOUD_WAVE1, CLOUD_WAVE2, CLOUD_N };
extern const char* const CLOUD_NAMES[CLOUD_N];

struct ReefState {
  ControlState control;
  AtoState     ato;
  DoseState    dose;
  DoseState    dose2;        // optional second ReefDose
  FeederState  feeder;       // optional EHEIM autofeeder+ (Pro)
  MatState     mat;
  RunState     run;
  PowerState   power;
  LedState     led[2];
  WaveState    wave[2];
  uint8_t      internet = 0; // ReefBeat cloud: 0 unknown, 1 all connected, 2 none connected, 3 some not connected (each device's /cloud)
  uint16_t     cloudOn = 0, cloudOff = 0;   // per device (bit = CLOUD_* index): connected / not connected to the ReefBeat cloud
  String       cloudOffNames() const;       // "Control, Mat, Run, Wave 1" (from cloudOff)
  int          cloudOffCount() const;
};

// Current / next wave program from a schedule (minutes since midnight); -1 if unknown
int waveCurrentIndex(const WaveState& w, int minutesNow, int* nextIdx = nullptr);

// Display pages, in swipe order (ui.cpp uses the same order)
enum UiPage : uint8_t { PG_HOME = 0, PG_TEMP, PG_PH, PG_SAL, PG_ORP, PG_ATO, PG_DOSE, PG_DOSE2, PG_MAT,
                        PG_RUN, PG_POWER, PG_LED, PG_WAVE, PG_SYS, PG_FEED, PG_COUNT };   // PG_FEED: EHEIM autofeeder+ (optional)

struct Alert {
  Level   level;
  String  text;
  uint8_t page = PG_HOME;     // page that shows the problem (auto-rotate jumps here)
  bool    pause = false;      // needs you to do something -> stop the rotation on this page
};

// Thread-safe access
void        reefStateInit();
void        reefStateCopyInto(ReefState& out);   // avoid big stack copies (loop task has 8 KB)
void        reefStateUpdate(void (*fn)(ReefState&, void*), void* ctx);
// Reef Watch Pro: tells the alerts whether Reef Watch switched an item off (key as in controls.cpp:
// "dev:led0", "pump1", "sock4"...). Not set on the Lite.
extern bool (*g_offByReefWatch)(const String& key);

// Evaluate thresholds -> overall level + human-readable alerts (worst first)
Level evaluateAlerts(const ReefState& s, std::vector<Alert>& out);
Level levelForRange(float v, float lo, float hi);

enum ProbeKind : uint8_t { PK_TEMP, PK_PH, PK_SAL, PK_ORP };
// Value in display units (salinity: SG or ppt per settings)
float      probeValue(const ControlState& c, ProbeKind k);
// Range in display units: the ReefBeat app's ranges when available and enabled, else the board's settings
ProbeRange probeRange(const ControlState& c, ProbeKind k);
ProbeRange deviceProbeRange(const ControlState& c, ProbeKind k);   // the ReefControl's (ReefBeat app) ranges, display unit
ProbeRange ownProbeRange(ProbeKind k);                              // the settings page's own ranges, display unit
// Ok inside desired, Warn between desired and acceptable, Alarm outside acceptable
Level      levelFor(float v, const ProbeRange& r);

// Salinity conversion at 25 °C (matches the ReefControl: 34.0 ppt = 1.0256 SG)
inline float pptToSg(float ppt) { return 1.0f + ppt * 0.000753f; }
inline float sgToPpt(float sg)  { return (sg - 1.0f) / 0.000753f; }
// SG shown to 4 decimals, cut off rather than rounded (1.02567 -> "1.0256")
inline String sgText(float sg) { if (isnan(sg)) return String("--"); return String(floor((double)sg * 10000.0 + 0.001) / 10000.0, 4); }
