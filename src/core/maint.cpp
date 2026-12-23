#ifdef REEF_PRO   // maintenance reminders are a Reef Watch Pro feature
#include "maint.h"
#include "eventlog.h"
#include <Preferences.h>
#include <ArduinoJson.h>
#include <time.h>

static std::vector<MaintItem> s_items;
static SemaphoreHandle_t s_mx;
static uint32_t s_logged = 0;              // bit per item: "due" already logged since it last became due

// days since 1970-01-01 for a civil date (Howard Hinnant's algorithm), so date maths needs no time zone
static long daysFrom(int y, int m, int d) {
  y -= m <= 2; long era = (y >= 0 ? y : y - 399) / 400; unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long)doe - 719468;
}
static bool parseDate(const String& s, int& y, int& m, int& d) {
  if (s.length() != 10 || s[4] != '-' || s[7] != '-') return false;
  y = s.substring(0, 4).toInt(); m = s.substring(5, 7).toInt(); d = s.substring(8, 10).toInt();
  return y >= 2000 && y < 2200 && m >= 1 && m <= 12 && d >= 1 && d <= 31;
}
static int monthDays(int y, int m) { static const int md[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  return m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : md[m - 1]; }
static bool today(int& y, int& m, int& d) {
  time_t t = time(nullptr); if (t < 1700000000) return false;
  struct tm tmv; localtime_r(&t, &tmv); y = tmv.tm_year + 1900; m = tmv.tm_mon + 1; d = tmv.tm_mday; return true;
}
bool maintClockOk() { int y, m, d; return today(y, m, d); }
static long dueIn(const MaintItem& it, long todayN) {
  int y, m, d;
  if (!parseDate(it.last, y, m, d)) return 0;          // never done: due now
  long dueN;
  if (it.unit == 'm') {                                  // calendar months, the day kept (31st -> end of month)
    int mm = m - 1 + it.every; int yy = y + mm / 12; mm = mm % 12 + 1;
    dueN = daysFrom(yy, mm, min(d, monthDays(yy, mm)));
  } else dueN = daysFrom(y, m, d) + (long)it.every * (it.unit == 'w' ? 7 : 1);
  return dueN - todayN;
}

static void load(const String& js) {
  s_items.clear();
  JsonDocument doc;
  if (deserializeJson(doc, js) || !doc.is<JsonArray>()) return;
  for (JsonObject o : doc.as<JsonArray>()) {
    if ((int)s_items.size() >= MAINT_MAX) break;
    MaintItem it;
    it.name = String((const char*)(o["n"] | "")); it.name.trim();
    if (!it.name.length()) continue;
    if (it.name.length() > 32) it.name = it.name.substring(0, 32);
    int k = o["k"] | 1; it.every = constrain(k, 1, 999);
    String u = o["u"] | "m"; it.unit = (u == "d" || u == "w") ? u[0] : 'm';
    it.last = String((const char*)(o["d"] | ""));
    int y, m, d; if (!parseDate(it.last, y, m, d)) it.last = "";
    s_items.push_back(it);
  }
}
static String toJson() {
  JsonDocument doc; JsonArray a = doc.to<JsonArray>();
  for (const MaintItem& it : s_items) { JsonObject o = a.add<JsonObject>(); o["n"] = it.name; o["k"] = it.every;
    char u[2] = {it.unit, 0}; o["u"] = u; o["d"] = it.last; }
  String out; serializeJson(doc, out); return out;
}
static void save() { Preferences p; p.begin("maint", false); p.putString("list", toJson()); p.end(); }

void maintBegin() {
  s_mx = xSemaphoreCreateMutex();
  Preferences p; p.begin("maint", true); String js = p.getString("list", "[]"); p.end();
  load(js);
}
String maintJson() { xSemaphoreTake(s_mx, portMAX_DELAY); String s = toJson(); xSemaphoreGive(s_mx); return s; }
bool maintSetJson(const String& json) {
  JsonDocument doc; if (deserializeJson(doc, json) || !doc.is<JsonArray>()) return false;
  xSemaphoreTake(s_mx, portMAX_DELAY); load(json); save(); s_logged = 0; xSemaphoreGive(s_mx);
  return true;
}
bool maintDone(int i) {
  int y, m, d; if (!today(y, m, d)) return false;
  char b[12]; snprintf(b, sizeof b, "%04d-%02d-%02d", y, m, d);
  xSemaphoreTake(s_mx, portMAX_DELAY);
  bool ok = i >= 0 && i < (int)s_items.size();
  String nm;
  if (ok) { s_items[i].last = b; nm = s_items[i].name; save(); s_logged &= ~(1u << i); }
  xSemaphoreGive(s_mx);
  if (ok) evLog(EV_COMMAND, "Maintenance", nm + " done - countdown restarted", 1, true);
  return ok;
}
std::vector<MaintItem> maintSorted(std::vector<int>* idx) {
  int y, m, d; bool clk = today(y, m, d); long tn = clk ? daysFrom(y, m, d) : 0;
  xSemaphoreTake(s_mx, portMAX_DELAY);
  std::vector<MaintItem> v = s_items;
  xSemaphoreGive(s_mx);
  std::vector<int> ix(v.size());
  for (size_t i = 0; i < v.size(); i++) { ix[i] = i; v[i].dueIn = clk ? dueIn(v[i], tn) : 1; }
  std::stable_sort(ix.begin(), ix.end(), [&](int a, int b) { return v[a].dueIn < v[b].dueIn; });
  std::vector<MaintItem> out; for (int i : ix) out.push_back(v[i]);
  if (idx) *idx = ix;
  return out;
}
int maintDueCount() {
  if (!maintClockOk()) return 0;
  int n = 0; for (const MaintItem& it : maintSorted()) if (it.dueIn <= 0) n++; return n;
}
void maintTick() {
  static uint32_t last = 0;
  if (millis() - last < 60000 && last) return;
  last = millis();
  if (!maintClockOk()) return;
  std::vector<int> ix; std::vector<MaintItem> v = maintSorted(&ix);
  for (size_t k = 0; k < v.size(); k++) {
    uint32_t bit = 1u << ix[k];
    if (v[k].dueIn <= 0 && !(s_logged & bit)) { s_logged |= bit; evLog(EV_ALERT, "Maintenance", v[k].name + " due"); }
    else if (v[k].dueIn > 0) s_logged &= ~bit;
  }
}
String maintDueText(long n) {
  if (n < 0) return "Overdue " + String(-n) + (n == -1 ? " day" : " days");
  if (n == 0) return "Due today";
  return "In " + String(n) + (n == 1 ? " day" : " days");
}
String maintEveryText(const MaintItem& m) {
  const char* u = m.unit == 'd' ? "day" : m.unit == 'w' ? "week" : "month";
  return m.every == 1 ? String("every ") + u : "every " + String(m.every) + " " + u + "s";
}
#endif
