#pragma once
// Maintenance reminders (Lite and Pro): the owner's own cleaning and replacement jobs ("Return pump", "UV bulb"),
// each with an interval (days, weeks or months) and the date it was last done. Nothing here talks to a
// device: a reminder only counts down from its last-done date. Kept in flash as one JSON string.
#include <Arduino.h>
#include <vector>

struct MaintItem {
  String name;
  uint16_t every = 1;      // interval count
  char unit = 'm';         // 'd' days, 'w' weeks, 'm' months
  String last;             // last done, "YYYY-MM-DD" ("" = never: due now)
  long dueIn = 0;          // days until due (negative = overdue); valid when the clock is set
};

static constexpr int MAINT_MAX = 12;

void maintBegin();                          // load from flash
String maintJson();                         // the list as stored: [{"n":..,"k":6,"u":"m","d":"2026-04-15"},..]
bool maintSetJson(const String& json);      // replace the whole list (settings page, backups); false if invalid
bool maintDone(int i);                      // mark item i (stored order) done today; logs it
bool maintClockOk();                        // dates can be worked out (clock set)
// The list sorted by due date (overdue first, then soonest); idx[] holds each row's stored index.
std::vector<MaintItem> maintSorted(std::vector<int>* idx = nullptr);
int maintDueCount();                        // items due today or overdue
void maintTick();                           // once a second: logs an item the moment it becomes due
String maintDueText(long dueIn);            // "Due today", "Overdue 68 days", "In 10 days"
String maintEveryText(const MaintItem& m);  // "every 6 months", "every month", "every 2 weeks"
