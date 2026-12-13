#pragma once
// Reef Watch Pro – on/off controls shown in each dial's full-size view (Pro only).
#include <Arduino.h>
#include "reef_data.h"
#include <vector>

enum class Tone : uint8_t { Disabled, Off, On, Info, Warn, Danger };   // Off = "Turn off" button, On = "Turn on"

struct CtlRow {
  String   key;          // stable id, e.g. "sock4", "pump1", "dev:led0"
  String   name;         // button name (device / socket label)
  String   state;        // second line
  String   btn;          // button text ("Turn off", "Turn on", "Resume", "Start"...)
  Tone     tone = Tone::Disabled;
  bool     enabled = false;
  bool     caution = false;   // state line in amber
  bool     good = false;      // state line in green (e.g. a refill that has just gone through)
  uint16_t holdMs = 2000;
  uint8_t  kind = 0;          // 0 = plain row, 1 = with - value + (manual dose amount), 2 = with a tick box
  String   value;             // kind 1: the amount shown between - and +
  bool     checked = false;   // kind 2: tick box state
};

static constexpr int CTL_MAX = 6;

// Rows for a page (UiPage number); returns how many
int  controlsRows(int page, const ReefState& s, CtlRow out[CTL_MAX]);
// Run the control with this key (after the hold); false if it could not start
const String& controlsLastError();        // why the last controlsFire() was refused (for the screen)
bool controlsFire(const String& key);
// kind 1 rows: - / + pressed (dir -1 / +1). kind 2 rows: tick box tapped. Both change settings on the
// Pro only (nothing is sent to a device).
void controlsStart();                      // boot: carry on with manual doses that were waiting
void controlsStep(const String& key, int dir);
void controlsToggle(const String& key);
// Put back an item that switched itself off just after a network drop (call with every new state)
void controlsGuard(const ReefState& s);
void controlsAddNotes(std::vector<Alert>& v);   // amber notes for items put back in the last 10 minutes
bool controlsHasNotes();
// ReefDose dial: the Refill view (Red Sea 4-part kits) instead of the dose rows
bool controlsHasRefill(int page, const ReefState& s);   // this page offers Refill (a ReefDose on the 4-part program)
void controlsSetRefill(bool on);
bool controlsRefill();
// Things switched off from the Pro (for the banner): "UV Steriliser, Return pump"
String controlsOffList(const ReefState& s);
