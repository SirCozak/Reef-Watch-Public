// Reef Watch Pro – device commands (see reef_actions.h).
#include "reef_actions.h"
#include "settings.h"
#include "reef_client.h"
#include "eventlog.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

static ActionStatus s_status;
static volatile bool s_busy = false;
static String s_refusal;
String actionRefusal() { return s_refusal; }
void actionClearRefusal() { s_refusal = ""; }

struct Job { String key, label; std::function<bool(int&)> fn; };

static void jobTask(void* arg) {
  Job* j = (Job*)arg;
  int code = 0;
  bool ok = j->fn(code);
  Serial.printf("[action] %s -> %s (%d)\n", j->label.c_str(), ok ? "ok" : "FAILED", code);
  evLog(EV_COMMAND, "", j->label + (ok ? String(" - done") : " - FAILED (device replied " + String(code) + ")"), 1);
  s_status.httpCode = code;
  s_status.state = ok ? ActionState::Done : ActionState::Failed;
  s_status.finishedMs = millis();
  delete j;
  s_busy = false;
  reefClientPollSoon(5000);          // read the devices back 5 s later so the screen shows the result
  vTaskDelete(nullptr);
}

bool actionRun(const String& key, const String& label, std::function<bool(int&)> fn) {
  s_refusal = "";
  if (s_busy) { s_refusal = "Another command is still being sent"; return false; }
  if (WiFi.status() != WL_CONNECTED) { s_refusal = "No Wi-Fi connection right now"; return false; }
  s_busy = true;
  s_status.state = ActionState::Sending;
  s_status.key = key; s_status.label = label; s_status.httpCode = 0;
  Job* j = new Job{ key, label, fn };
  if (xTaskCreatePinnedToCore(jobTask, "action", 8192, j, 1, nullptr, 0) != pdPASS) {
    delete j; s_busy = false; s_status.state = ActionState::Failed; s_refusal = "Low on memory - try again"; return false;
  }
  return true;
}
const ActionStatus& actionStatus() { return s_status; }

// ---- HTTP ----------------------------------------------------------------------
static int send(const char* method, const String& ip, const String& path, const String& body) {
  if (ip.isEmpty()) return -1;
  evNoteIp(ip);                      // event log: changes on this device in the next few minutes came from us
  WiFiClient c; HTTPClient h; h.setTimeout(6000);
  if (!h.begin(c, "http://" + ip + path)) return -1;
  if (body.length()) h.addHeader("Content-Type", "application/json");
  int code = h.sendRequest(method, body);
  h.end();
  Serial.printf("[action] %s http://%s%s %s -> %d\n", method, ip.c_str(), path.c_str(), body.c_str(), code);
  return code;
}
static bool ok(int c) { return c >= 200 && c < 300; }
int rwPost(const String& ip, const String& path, const String& body) { return send("POST", ip, path, body); }
int rwDelete(const String& ip, const String& path)                   { return send("DELETE", ip, path, ""); }
int rwPut(const String& ip, const String& path, const String& body)  { return send("PUT", ip, path, body); }

bool rwPumpRun(int pump, bool run, int& code) {
  int gc = 0;
  String body = reefHttpGet(g_settings.ipRun, "/pump/settings", gc, 6000);
  JsonDocument doc;
  code = gc;
  if (gc != 200 || deserializeJson(doc, body)) return false;
  String key = "pump_" + String(pump);
  if (!doc[key].is<JsonObject>()) return false;
  JsonDocument out;
  out[key] = doc[key];
  out[key]["schedule_enabled"] = run;          // resend the whole pump entry, like the app
  String b; serializeJson(out, b);
  code = rwPut(g_settings.ipRun, "/pump/settings", b);
  return ok(code);
}
bool rwSocketMode(int number, const String& mode, const String& name, int& code) {
  JsonDocument out;
  JsonObject s = out["sockets"].add<JsonObject>();
  s["mode"] = mode; s["number"] = number; s["name"] = name;     // the firmware needs the name too
  String b; serializeJson(out, b);
  code = rwPut(g_settings.ipPower, "/sockets/config", b);
  return ok(code);
}
bool rwDeviceOff(const String& ip, bool off, int& code) {
  code = off ? rwPost(ip, "/off") : rwDelete(ip, "/off");
  return ok(code);
}
bool rwPumpResume(int pump, int& code) { code = rwPost(g_settings.ipRun, "/pump/" + String(pump) + "/reset-state"); return ok(code); }
bool rwAtoResume(int& code)            { code = rwPost(g_settings.ipAto, "/resume"); return ok(code); }
bool rwDoseManual(const String& ip, int head, float ml, int& code) {
  char b[64]; snprintf(b, sizeof b, "{\"manual_dose_scheduled\":true,\"volume\":%.1f}", ml);
  code = rwPost(ip, "/head/" + String(head) + "/manual", b);
  return ok(code);
}
bool rwAtoSetVolume(int ml, int& code) { code = rwPost(g_settings.ipAto, "/update-volume", "{\"volume\":" + String(ml) + "}"); return ok(code); }
bool rwMatResume(int& code)            { code = rwPost(g_settings.ipMat, "/resume"); return ok(code); }
bool rwMatAdvance(int& code)           { code = rwPost(g_settings.ipMat, "/advance"); return ok(code); }
bool rwMatNewRoll(const String& name, float diameter, float thickness, int& code) {
  // same shape as the device's own /dashboard "material" (and the Home Assistant ReefBeat integration)
  JsonDocument out;
  out["external_diameter"] = diameter; out["name"] = name; out["thickness"] = thickness; out["is_partial"] = false;
  String b; serializeJson(out, b);
  code = rwPost(g_settings.ipMat, "/new-roll", b);
  return ok(code);
}
bool rwProbeEnable(const String& type, const String& uid, bool on, int& code) {
  String path = "/probe/disable?type=" + type + "&uid=" + uid;      // POST = disable, DELETE = enable
  code = on ? rwDelete(g_settings.ipControl, path) : rwPost(g_settings.ipControl, path);
  return ok(code);
}

bool actionResumePump(int pumpNo, const char* label) {
  if (pumpNo < 1 || pumpNo > 2) return false;
  return actionRun("resume" + String(pumpNo), label, [pumpNo](int& c) { return rwPumpResume(pumpNo, c); });
}
