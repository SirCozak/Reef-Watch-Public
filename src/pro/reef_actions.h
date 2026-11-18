#pragma once
// Reef Watch Pro – device commands. Pro only: this code is never built into Reef Watch Lite.
// Commands go to the devices' local HTTP API (the same ones the ReefBeat app sends, so they work
// without the internet or ReefBeat), run one at a time in a background task so the screen never
// freezes, and only after a hold-to-confirm on the screen.
#include <Arduino.h>
#include <functional>

enum class ActionState : uint8_t { Idle, Sending, Done, Failed };

struct ActionStatus {
  ActionState state = ActionState::Idle;
  String      key;          // which control sent it (e.g. "sock4")
  String      label;        // e.g. "Turn off UV Steriliser"
  int         httpCode = 0;
  uint32_t    finishedMs = 0;
};

// Run fn in the background; fn returns true on success and sets code to the HTTP status.
void actionClearRefusal();
String actionRefusal();     // why the last actionRun() refused ("" if it started)
bool actionRun(const String& key, const String& label, std::function<bool(int& code)> fn);
const ActionStatus& actionStatus();

// ---- building blocks (synchronous: call them from inside actionRun) -------------
int  rwPost(const String& ip, const String& path, const String& body = "");
int  rwDelete(const String& ip, const String& path);
int  rwPut(const String& ip, const String& path, const String& body);
bool rwPumpRun(int pump, bool run, int& code);                         // ReefRun: pause / un-pause a pump
bool rwSocketMode(int number, const String& mode, const String& name, int& code);   // ReefControl Power
bool rwDeviceOff(const String& ip, bool off, int& code);               // any device: POST/DELETE /off
bool rwPumpResume(int pump, int& code);                                // ReefRun: clear full cup / error
bool rwAtoResume(int& code);                                           // ReefATO+: resume after a stop
bool rwDoseManual(const String& ip, int head, float ml, int& code);     // ReefDose: manual dose now (POST /head/N/manual)
bool rwAtoSetVolume(int ml, int& code);                                // ReefATO+: reservoir refilled (POST /update-volume)
bool rwMatResume(int& code);                                           // ReefMat: resume after a jam / stop (POST /resume, to be confirmed)
bool rwMatAdvance(int& code);                                          // ReefMat: advance the fleece one step
bool rwMatNewRoll(const String& name, float diameter, float thickness, int& code);   // ReefMat: a fresh roll fitted
bool rwProbeEnable(const String& type, const String& uid, bool on, int& code);   // ReefControl: enable / disable a probe

// kept for the existing Resume skimmer button
bool actionResumePump(int pumpNo, const char* label);
