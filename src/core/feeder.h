#pragma once
// EHEIM autofeeder+ (optional, Reef Watch Pro): read and control over the feeder's local WebSocket.
#include <Arduino.h>
#include <time.h>
struct FeederState;

void feederPoll();                               // from the poller task: read FEEDER_DATA, send a waiting command
// Queue a command for the poller task (sent within a second or so). false if one is already waiting or
// there is no feeder. Commands: "feed" (one feed now), "full" (drum refilled), "tara" (drum empty: zero),
// "skip" / "unskip" (today a break day or not), "ofon" / "ofoff" (overfeed protection), "sched" (write feedMin/feedTurns below as the everyday schedule).
bool feederCommand(const String& what);
// queue a new feeding plan: n feeds (1-4) on the days in `days` (bit 0 Monday .. bit 6 Sunday)
bool feederSchedule(int n, const int16_t mins[4], const uint8_t turns[4], uint8_t days);
const String& feederLastError();
bool feederPending();
bool feederFollowDue();     // a read-back after a command is due
void feederIdle();          // between reads: keep the open connection to the feeder tidy
// Next feed from now (local time t): minutes since midnight, days ahead (0 = today), its turns; lastToday = the
// latest feed already past today (-1 none). false if the plan has no feed in the coming week.
bool feederNext(const FeederState& f, const struct tm& t, int& nextMin, int& inDays, int& turns, int& lastToday);
String feederDaysText(uint8_t days);            // "DAILY", "MON–FRI", "MON, WED, FRI", "NO DAYS"                            // a command is waiting to be sent
