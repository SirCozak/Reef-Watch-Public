// EHEIM autofeeder+ over its local WebSocket (ws://<ip>/ws), the protocol its own web page uses.
// Every packet is JSON {"title":..., "to":<feeder MAC>, "from":"USER"}; on connecting the feeder sends USRDTA
// (with its MAC in "from") and its other data. Verified on an autofeeder+ (revision 1032):
//   GET_FEEDER_DATA -> FEEDER_DATA {weight, level[pct, state], configuration[8][[mins..],[turns..]], overfeeding,
//                      sync, partnerName, sollRegulation, feedingBreak, breakDay}
//   SET_FEEDER_TARA (zero, with the drum empty), SET_FEEDER_FULL, SET_MANUAL_FEED (one feed now),
//   SET_FEEDER_DATA (the whole settings packet).
// Nothing here goes to the internet.
#include "feeder.h"
#include "reef_data.h"
#include "settings.h"
#include <WiFi.h>
#include <ArduinoJson.h>
#include <esp_random.h>
#include <memory>

static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static String s_pending;                          // command waiting for the poller task
// After a command the feeder needs a few seconds to settle (a zero or refill changes its weight and level a
// little later), so it is read again 5 s, 20 s and 60 s after it: alerts clear without waiting for the 5-min poll.
static uint8_t s_follow = 0; static uint32_t s_followAt = 0;
static int s_schN = 0; static int16_t s_schMin[4]; static uint8_t s_schTurns[4]; static uint8_t s_schDays = 0x7F;
static String s_err;
const String& feederLastError() { return s_err; }

// ---- minimal WebSocket client (text frames, client-masked) --------------------------------------------
static bool readN(WiFiClient& c, uint8_t* b, size_t n, uint32_t until) {
  size_t got = 0;
  while (got < n) {
    int a = c.available();
    if (a > 0) { int r = c.read(b + got, n - got); if (r > 0) got += r; }
    else { if (!c.connected() || (int32_t)(millis() - until) >= 0) return false; delay(5); }
  }
  return true;
}
static bool wsOpen(WiFiClient& c, const String& ip) {
  if (!c.connect(ip.c_str(), 80, 3000)) return false;
  c.setTimeout(3);
  c.print("GET /ws HTTP/1.1\r\nHost: " + ip + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
          "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n");
  String line = c.readStringUntil('\n');
  if (line.indexOf(" 101") < 0) return false;
  for (int i = 0; i < 40 && c.connected(); i++) { String h = c.readStringUntil('\n'); if (h.length() <= 1) break; }
  return true;
}
static bool wsSend(WiFiClient& c, const String& s) {
  size_t n = s.length(); uint8_t hdr[8]; int k = 0;
  hdr[k++] = 0x81;                                // final frame, text
  if (n < 126) hdr[k++] = 0x80 | n; else { hdr[k++] = 0x80 | 126; hdr[k++] = n >> 8; hdr[k++] = n & 0xFF; }
  uint32_t m = esp_random(); uint8_t mk[4] = {(uint8_t)m, (uint8_t)(m >> 8), (uint8_t)(m >> 16), (uint8_t)(m >> 24)};
  memcpy(hdr + k, mk, 4); k += 4;
  std::unique_ptr<uint8_t[]> b(new uint8_t[n]);
  for (size_t i = 0; i < n; i++) b[i] = (uint8_t)s[i] ^ mk[i & 3];
  return c.write(hdr, k) == (size_t)k && c.write(b.get(), n) == n;
}
// Say goodbye properly (close frame, code 1000) so the feeder frees the connection at once instead of
// holding it until it times out - it is a small device with few connection slots.
static void wsClose(WiFiClient& c) {
  if (!c.connected()) return;
  uint32_t m = esp_random(); uint8_t mk[4] = {(uint8_t)m, (uint8_t)(m >> 8), (uint8_t)(m >> 16), (uint8_t)(m >> 24)};
  uint8_t f[8] = {0x88, 0x82, mk[0], mk[1], mk[2], mk[3], (uint8_t)(0x03 ^ mk[0]), (uint8_t)(0xE8 ^ mk[1])};
  c.write(f, sizeof f);
  uint32_t until = millis() + 300;                // give it a moment to answer and close its side
  while (c.connected() && (int32_t)(millis() - until) < 0) { while (c.available()) c.read(); delay(10); }
}
static bool wsRecv(WiFiClient& c, String& out, uint32_t until) {   // one whole text message
  out = "";
  for (;;) {
    uint8_t h[2]; if (!readN(c, h, 2, until)) return false;
    bool fin = h[0] & 0x80; int op = h[0] & 0x0F; uint32_t len = h[1] & 0x7F;
    if (len == 126) { uint8_t e[2]; if (!readN(c, e, 2, until)) return false; len = (e[0] << 8) | e[1]; }
    else if (len == 127) { uint8_t e[8]; if (!readN(c, e, 8, until)) return false; len = 0; for (int i = 4; i < 8; i++) len = (len << 8) | e[i]; }
    if (h[1] & 0x80) { uint8_t mk[4]; if (!readN(c, mk, 4, until)) return false; }
    if (len > 16384) return false;
    std::unique_ptr<char[]> p(new char[len + 1]);
    if (len && !readN(c, (uint8_t*)p.get(), len, until)) return false;
    p[len] = 0;
    if (op == 8) return false;                    // closed
    if (op == 9) {                                // ping: answer with a pong carrying the same data
      uint32_t m = esp_random(); uint8_t mk[4] = {(uint8_t)m, (uint8_t)(m >> 8), (uint8_t)(m >> 16), (uint8_t)(m >> 24)};
      size_t n = len < 126 ? len : 0; uint8_t f[6 + 125]; f[0] = 0x8A; f[1] = 0x80 | n; memcpy(f + 2, mk, 4);
      for (size_t i = 0; i < n; i++) f[6 + i] = (uint8_t)p[i] ^ mk[i & 3];
      c.write(f, 6 + n); continue;
    }
    if (op == 10) continue;                       // pong
    out += p.get();
    if (fin) return true;
  }
}

// ---- one exchange: connect, optional command, then the feeder's data --------------------------------
static String packet(const String& title, const String& mac, const String& extra = "") {
  return "{\"title\":\"" + title + "\",\"to\":\"" + mac + "\",\"from\":\"USER\"" + extra + "}";
}
// One connection kept open, as the EHEIM web page does, instead of a new one for every read: the feeder is a
// small device, and a fresh connection every few minutes (two Reef Watch units: ~580 a day) seems to wear its
// network side down until it stops taking in the router's replies and drops off the network (1.0.73 / 2.0.50).
// It is reopened only when the feeder closes it or doesn't answer.
static WiFiClient& wsc() { static WiFiClient* c = new WiFiClient(); return *c; }
static String s_wsIp;
static void wsDrop() { WiFiClient& c = wsc(); if (c.connected()) wsClose(c); c.stop(); s_wsIp = ""; }
// sent: the command went out (so a retry must not send it again); fresh: this exchange opened the connection
static bool exchangeOnce(const String& ip, String& mac, const String& cmdTitle, const String& cmdExtra, JsonDocument& fd,
                         String& err, bool& sent, bool& fresh) {
  WiFiClient& c = wsc();
  fresh = false;
  if (!c.connected() || s_wsIp != ip) {
    wsDrop();
    if (!wsOpen(c, ip)) { err = "no reply"; c.stop(); return false; }
    s_wsIp = ip; fresh = true;
  } else {                                        // reused: first take in anything the feeder sent meanwhile
    String m;
    for (int i = 0; i < 20 && c.available() > 0; i++) if (!wsRecv(c, m, millis() + 300)) { err = "no reply"; wsDrop(); return false; }
  }
  bool asked = false, got = false;
  uint32_t until = millis() + 6000;
  String msg;
  for (int guard = 0; guard < 30 && !got; guard++) {
    if (mac.length() && !asked) {
      if (cmdTitle.length()) { if (!wsSend(c, packet(cmdTitle, mac, cmdExtra))) { err = "send failed"; break; } sent = true; delay(300); }
      if (!wsSend(c, packet("GET_FEEDER_DATA", mac))) { err = "send failed"; break; }
      asked = true;
    }
    if (!mac.length() && !fresh) { err = "no MAC"; break; }   // the MAC comes with USRDTA when the connection opens
    if (!wsRecv(c, msg, until)) { err = asked ? "no feeder data" : "no reply"; break; }
    JsonDocument d;
    if (deserializeJson(d, msg)) continue;
    auto look = [&](JsonObjectConst o) {
      String t = o["title"] | "";
      if (t == "USRDTA" && !mac.length()) mac = o["from"] | "";
      if (t == "FEEDER_DATA" && asked && !got) { fd.set(o); got = true; }
    };
    if (d.is<JsonArray>()) { for (JsonObjectConst o : d.as<JsonArrayConst>()) look(o); }
    else look(d.as<JsonObjectConst>());
  }
  if (!got) wsDrop();
  return got;
}
static bool exchange(const String& ip, String& mac, const String& cmdTitle, const String& cmdExtra, JsonDocument& fd, String& err) {
  bool sent = false, fresh = false;
  if (exchangeOnce(ip, mac, cmdTitle, cmdExtra, fd, err, sent, fresh)) return true;
  if (fresh) return false;                        // a new connection failed: the feeder isn't answering
  // the kept connection had gone stale: once more on a new one (without the command if it already went out)
  bool sent2 = false;
  return exchangeOnce(ip, mac, sent ? String("") : cmdTitle, cmdExtra, fd, err, sent2, fresh);
}
// From the poller task between reads: take in what the feeder sends on its own (and answer its pings) so
// nothing piles up on either side; drop the connection when the feeder is removed from the settings.
void feederIdle() {
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  WiFiClient& c = wsc();
  if (!s_wsIp.length()) return;
  if (settingsGetIps().feeder != s_wsIp || !c.connected()) { wsDrop(); return; }
  String m;
  for (int i = 0; i < 8 && c.available() > 0; i++) if (!wsRecv(c, m, millis() + 300)) { wsDrop(); return; }
}

// The feeder keeps 8 entries [[minutes..],[turns..]]: 1-7 are Monday to Sunday, 8 is the feeding plan its
// web page shows. A day that is ticked gets a copy of the plan; a day that isn't is empty ([[],[]]).
static bool emptyEntry(JsonArrayConst e) { return e[0].as<JsonArrayConst>().size() == 0; }
static JsonArrayConst planEntry(JsonArrayConst cfg) {
  if (cfg.size() >= 8 && !emptyEntry(cfg[7])) return cfg[7].as<JsonArrayConst>();
  for (JsonArrayConst e : cfg) if (!emptyEntry(e)) return e;     // no plan entry: the first day that feeds
  return cfg.size() >= 8 ? cfg[7].as<JsonArrayConst>() : JsonArrayConst();
}
static void store(JsonObjectConst o, const String& mac) {
  struct Ctx { JsonObjectConst o; String mac; } x{o, mac};
  reefStateUpdate([](ReefState& s, void* p) {
    Ctx& x = *(Ctx*)p; FeederState& f = s.feeder; JsonObjectConst o = x.o;
    f.online = true; f.lastOkMs = millis(); f.error = ""; f.mac = x.mac; f.model = "autofeeder+";
    f.weight = o["weight"] | NAN;
    f.levelPct = o["level"][0] | -1; f.levelState = o["level"][1] | -1;
    f.overfeeding = (o["overfeeding"] | 0) != 0; f.feedingBreak = (o["feedingBreak"] | 0) != 0; f.breakDay = (o["breakDay"] | 0) != 0;
    f.sollReg = o["sollRegulation"] | 0; f.sync = o["sync"] | ""; f.partner = o["partnerName"] | "";
    f.config = ""; serializeJson(o["configuration"], f.config);
    JsonArrayConst cfg = o["configuration"].as<JsonArrayConst>();
    JsonArrayConst pe = planEntry(cfg);
    JsonArrayConst t = pe[0].as<JsonArrayConst>(), n = pe[1].as<JsonArrayConst>();
    f.days = 0;
    for (size_t i = 0; i < 7 && i < cfg.size(); i++) if (!emptyEntry(cfg[i])) f.days |= 1 << i;
    f.nFeeds = 0;
    for (size_t i = 0; i < t.size() && f.nFeeds < 4; i++) {
      f.feedMin[f.nFeeds] = t[i] | 0; f.feedTurns[f.nFeeds] = i < n.size() ? (n[i] | 1) : 1; f.nFeeds++;
    }
  }, &x);
}

// SET_FEEDER_DATA carries every setting; build it from what the feeder last sent, with the changes
static String settingsExtra(const FeederState& f, int breakDay, const String& config, int overfeed = -1) {
  String cfg = config.length() ? config : String("[]");
  String sync, partner;
  { JsonDocument q; q.set(f.sync); serializeJson(q, sync); q.set(f.partner); serializeJson(q, partner); }
  return ",\"configuration\":" + cfg + ",\"overfeeding\":" + String(overfeed >= 0 ? overfeed : f.overfeeding ? 1 : 0) + ",\"sync\":" + sync +
         ",\"partnerName\":" + partner + ",\"sollRegulation\":" + String(f.sollReg) + ",\"feedingBreak\":" +
         String(f.feedingBreak ? 1 : 0) + ",\"breakDay\":" + String(breakDay);
}

// New feeding plan, written the way the feeder's own page does: the plan in entry 8, a copy in each ticked
// day (entries 1-7), and the days not ticked empty.
static String newConfig(int n, const int16_t* mins, const uint8_t* turns, uint8_t days) {
  int idx[4] = {0, 1, 2, 3};                       // feeds in time order
  for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (mins[idx[j]] < mins[idx[i]]) { int t = idx[i]; idx[i] = idx[j]; idx[j] = t; }
  String e = "[[";
  for (int i = 0; i < n; i++) e += (i ? "," : "") + String(mins[idx[i]]);
  e += "],[";
  for (int i = 0; i < n; i++) e += (i ? "," : "") + String(turns[idx[i]]);
  e += "]]";
  String out = "[";
  for (int d = 0; d < 7; d++) out += String(d ? "," : "") + ((days >> d) & 1 ? e : String("[[],[]]"));
  return out + "," + e + "]";
}

void feederPoll() {
  DeviceIps ips = settingsGetIps();
  if (ips.feeder.isEmpty()) {
    reefStateUpdate([](ReefState& s, void*) { if (s.feeder.configured) s.feeder = FeederState(); }, nullptr);
    return;
  }
  static FeederState& f = *new FeederState();
  reefStateUpdate([](ReefState& s, void* p) { *(FeederState*)p = s.feeder; }, &f);   // read a copy
  String cmd;
  portENTER_CRITICAL(&s_mux); cmd = s_pending; s_pending = ""; portEXIT_CRITICAL(&s_mux);
  String title, extra;
  if (cmd == "feed")        title = "SET_MANUAL_FEED";
  else if (cmd == "full")   title = "SET_FEEDER_FULL";
  else if (cmd == "tara")   title = "SET_FEEDER_TARA";
  // the settings packet always carries the whole schedule: never send it before the schedule has been read
  else if (cmd == "skip" || cmd == "unskip" || cmd == "ofon" || cmd == "ofoff") {
    if (!f.config.length()) s_err = "schedule not read yet";
    else if (cmd == "ofon" || cmd == "ofoff") { title = "SET_FEEDER_DATA"; extra = settingsExtra(f, f.breakDay, f.config, cmd == "ofon"); }
    else { title = "SET_FEEDER_DATA"; extra = settingsExtra(f, cmd == "skip", f.config); }
  }
  else if (cmd == "sched") {
    if (f.config.length()) { title = "SET_FEEDER_DATA"; extra = settingsExtra(f, f.breakDay, newConfig(s_schN, s_schMin, s_schTurns, s_schDays)); }
    else s_err = "schedule not read yet";
  }
  if (title.length() && !f.mac.length()) { s_err = "feeder not read yet"; title = ""; }
  JsonDocument fd; String err, mac = f.mac;
  bool ok = exchange(ips.feeder, mac, title, extra, fd, err);
  if (title.length() && !ok) s_err = err;
  if (ok) store(fd.as<JsonObjectConst>(), mac);
  else {
    struct E { String e; } x{err};
    reefStateUpdate([](ReefState& s, void* p) { s.feeder.configured = true; s.feeder.online = false; s.feeder.error = ((E*)p)->e; }, &x);
  }
  reefStateUpdate([](ReefState& s, void*) { s.feeder.configured = true; s.feeder.busy = false; }, nullptr);
  if (title.length()) { s_follow = 3; s_followAt = millis() + 5000; }
  else if (s_follow) { s_follow--; s_followAt = millis() + (s_follow == 2 ? 15000 : 40000); }
}
bool feederFollowDue() { return s_follow && (int32_t)(millis() - s_followAt) >= 0; }

bool feederCommand(const String& what) {
  if (settingsGetIps().feeder.isEmpty()) return false;
  bool ok = false;
  portENTER_CRITICAL(&s_mux);
  if (!s_pending.length()) { s_pending = what; ok = true; }
  portEXIT_CRITICAL(&s_mux);
  if (ok) { s_err = ""; reefStateUpdate([](ReefState& s, void*) { s.feeder.busy = true; }, nullptr); }
  else s_err = "busy";
  return ok;
}
bool feederPending() { portENTER_CRITICAL(&s_mux); bool p = s_pending.length() > 0; portEXIT_CRITICAL(&s_mux); return p; }

bool feederSchedule(int n, const int16_t mins[4], const uint8_t turns[4], uint8_t days) {
  if (n < 1 || n > 4) { s_err = "1 to 4 feeds"; return false; }
  s_schDays = days & 0x7F;
  for (int i = 0; i < n; i++) { s_schMin[i] = constrain(mins[i], 0, 1439); s_schTurns[i] = constrain(turns[i], 1, 3); }
  s_schN = n;
  return feederCommand("sched");
}

bool feederNext(const FeederState& f, const struct tm& t, int& nextMin, int& inDays, int& turns, int& lastToday) {
  int now = t.tm_hour * 60 + t.tm_min, today = (t.tm_wday + 6) % 7;      // feeder days: 0 Monday .. 6 Sunday
  lastToday = -1;
  bool todayOn = ((f.days >> today) & 1) && !f.breakDay;
  if (todayOn) for (int i = 0; i < f.nFeeds; i++) if (f.feedMin[i] <= now && f.feedMin[i] > lastToday) lastToday = f.feedMin[i];
  for (int d = 0; d <= 7; d++) {
    int day = (today + d) % 7;
    if (!((f.days >> day) & 1) || (d == 0 && f.breakDay)) continue;
    int best = -1;
    for (int i = 0; i < f.nFeeds; i++) {
      int m = f.feedMin[i];
      if (d == 0 && m <= now) continue;
      if (best < 0 || m < f.feedMin[best]) best = i;
    }
    if (best >= 0) { nextMin = f.feedMin[best]; inDays = d; turns = f.feedTurns[best]; return true; }
  }
  return false;
}

String feederDaysText(uint8_t days) {
  static const char* N[7] = {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
  days &= 0x7F;
  if (days == 0x7F) return "DAILY";
  if (!days) return "NO DAYS";
  int first = -1, last = -1, runs = 0;
  for (int i = 0; i < 7; i++) if ((days >> i) & 1) { if (first < 0) first = i; if (i == 0 || !((days >> (i - 1)) & 1)) runs++; last = i; }
  if (runs == 1 && last - first >= 2) return String(N[first]) + "\xE2\x80\x93" + N[last];
  String s;
  for (int i = 0; i < 7; i++) if ((days >> i) & 1) s += (s.length() ? ", " : "") + String(N[i]);
  return s;
}
