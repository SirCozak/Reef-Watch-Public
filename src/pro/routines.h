#pragma once
// Reef Watch Pro – routines (Pro only). Replaces the fixed Coral feeding with editable routines
// such as Coral feeding and Water change.
//
// A routine switches a list of items off. Each item is off for a number of minutes, or until the
// owner presses Finished. Coming back on follows one fixed rule: the return pump always comes back
// first, and every other item waits its own number of minutes after the return pump has been
// confirmed running (0 = straight away with it). The running plan is saved to flash and carried on
// after a restart. Routines are edited on the settings page (/routines) and stored in LittleFS.
#include <Arduino.h>
#include <vector>
#include "reef_data.h"

static constexpr int ROUTINE_MAX = 6, ROUTINE_ITEMS = 20;

// What an item is
enum class RKind : uint8_t { Return, Skimmer, Socket, Ato, Dose, Dose2, Mat, Led1, Led2, Wave1, Wave2 };

struct RItem {
  RKind  kind = RKind::Socket;
  String socket;            // ReefControl Power socket label (kind Socket)
  int    offMin = 0;        // minutes off; 0 = until Finished
  int    backMin = 0;       // minutes after the return pump is confirmed running (ignored for the return pump)
};
struct Routine { String name; std::vector<RItem> items; };

// One countdown for the System dial: items that come back at the same moment are grouped
struct RoutineTimer {
  String names;             // "Skimmer, UV Steriliser, Ozone"
  long   secs = 0;          // seconds until back on (kind 0/2)
  uint8_t kind = 0;         // 0 timed, 1 until Finished / Resume, 2 estimate (waits for the return pump)
};
struct RoutineStatus {
  bool   active = false, starting = false, test = false, untilFinished = false;
  bool   hasReturn = false;  // the routine switched the return pump off (button says Finished, else Resume)
  int    index = -1;
  String name;
  long   runningS = 0;      // seconds since start
  bool   fault = false;
  String problem;           // e.g. "Return pump not running - other items held off"
  String items;             // one line per item
  String summary;           // short line for the button
  std::vector<RoutineTimer> timers;   // items still off, soonest first
};

void   routinesStart();                         // boot: load routines, resume a saved plan, start the task
int    routinesCount();
int    routineFind(const String& name);         // index of the routine with that name (any case), or -1
String routineName(int i);
String routineSummary(int i);                  // e.g. "Return 30 min · 3 more items"
bool   routineBegin(int i, bool test);          // start one; false if busy / devices missing
void   routineFinish();                         // Finished / End now: everything due now (rule still applies)
RoutineStatus routineStatus();
bool   routineLocks(const String& controlKey); // is this on/off control part of the running routine?
void   routinesFilterAlerts(std::vector<Alert>& alerts);   // hide the alerts the routine causes on purpose

// settings page
String routinesJson();                          // {"routines":[...], "items":[catalogue of what can be switched]}
bool   routinesSaveJson(const String& json, String& err);
