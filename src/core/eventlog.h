#pragma once
// Reef Watch event log (Lite and Pro).
// Records what happens to the tank's devices: on/off and mode changes, offline/online, alerts starting
// and clearing, and on the Pro every command it sends, routine steps and manual doses.
// Kept in flash (LittleFS) in two files of at most 128 KB each: when the newer one is full the older one
// is deleted, so the log can never use more than 256 KB. Entries older than 30 days are not shown.
// Writes are batched (about once a minute, straight away for commands and alarms).
#include <Arduino.h>
#include <vector>
#include "reef_data.h"

enum EvType : uint8_t { EV_SYSTEM = 0, EV_DEVICE, EV_MODE, EV_ALERT, EV_CLEAR, EV_COMMAND, EV_ROUTINE, EV_DOSE };

struct EvEntry {
  uint32_t t = 0;        // unix time (0 = clock not set yet)
  uint8_t  type = EV_SYSTEM;
  uint8_t  src = 0;      // 1 = done by Reef Watch (Pro)
  uint16_t count = 1;    // repeats folded into this entry
  String   dev, text;
  uint32_t ms = 0;       // millis() when logged (to fill in the time once the clock is set)
};

void evBegin();                                     // after LittleFS is usable
void evLoop();                                      // main loop: writes pending entries
void evLog(EvType type, const String& dev, const String& text, uint8_t src = 0, bool urgent = false);
void evWatch(const ReefState& s, const std::vector<Alert>& alerts);   // main loop, once a second
void evNoteIp(const String& ip);                    // Pro: a command was just sent to this device
std::vector<EvEntry> evRecent(int n);               // newest first, for the screen
String evTimeText(uint32_t t);                      // "11 Nov 14:02"
const char* evTypeName(uint8_t type);
// web: stream every entry of the last 30 days as JSON lines (oldest first)
void evStream(void (*send)(const String&));
void evClear();                                     // factory reset
