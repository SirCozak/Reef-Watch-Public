// Firmware updates from the public Reef Watch releases (see fw_update.h).
#include "fw_update.h"
#include "fw_roots.h"
#include "config.h"
#include "settings.h"
#include "eventlog.h"
#include "ui.h"
#include "display.h"
#include <lvgl.h>
#include "avg24.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include "mbedtls/platform.h"

// TLS memory in PSRAM. The framework makes mbedTLS take all its memory from fast internal RAM: about 90 KB for
// a GitHub check (two 16 KB record buffers, the root certificates, the handshake), which took the Lite from
// ~146 KB down to ~56 KB once a day. While a check or an install runs, mbedTLS allocates from PSRAM instead
// (fast RAM only if PSRAM is full), then the framework's allocator is put back. Nothing else here uses TLS.
static void* tlsCalloc(size_t n, size_t size) {
  void* p = heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
static void tlsFree(void* p) { heap_caps_free(p); }
// what the framework's own allocator does (CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC): fast internal RAM only
static void* tlsCallocInternal(size_t n, size_t size) { return heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
struct TlsInPsram {
#ifdef REEF_PRO
  // Pro: plenty of fast memory (~210 KB free), and TLS working in PSRAM competed with the 7" panel for the
  // memory bus during a download, so the picture flickered: keep TLS in fast memory there.
  TlsInPsram() {} ~TlsInPsram() {}
#else
  TlsInPsram()  { mbedtls_platform_set_calloc_free(tlsCalloc, tlsFree); }
  ~TlsInPsram() { mbedtls_platform_set_calloc_free(tlsCallocInternal, tlsFree); }
#endif
};

#ifdef REEF_PRO
  #define FW_EDITION "pro"
#else
  #define FW_EDITION "lite"
#endif
// The browser installer's own files: the manifest says which version is current; the update image and its
// release notes sit next to it (published by the release scripts).
static const char* FW_BASE = "https://sircozak.github.io/Reef-Watch-Public/install/";
static const uint32_t NOTES_RETRY_MS = 10UL * 60 * 1000, FIRST_CHECK_MS = 3UL * 60 * 1000, CHECK_EVERY_MS = 24UL * 3600 * 1000, RETRY_MS = 60UL * 60 * 1000;

static FwInfo s_fw;
static volatile bool s_busy = false, s_installOk = false, s_installDone = false, s_force = false;
static uint32_t s_nextCheck = FIRST_CHECK_MS;
const FwInfo& fwInfo() { return s_fw; }

static void verParse(const String& v, int out[3]) {
  out[0] = out[1] = out[2] = 0; int i = 0, n = 0;
  for (char c : v) { if (c >= '0' && c <= '9') n = n * 10 + (c - '0'); else if (c == '.') { if (i < 3) out[i++] = n; n = 0; } else if (c != 'v') break; }
  if (i < 3) out[i] = n;
}
static int verCmp(const String& a, const String& b) {
  int x[3], y[3]; verParse(a, x); verParse(b, y);
  for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
  return 0;
}
bool fwUpdateAvailable() { return s_fw.latest.length() && verCmp(s_fw.latest, FW_VERSION) > 0; }
bool fwInstalling() { return s_fw.state == FwState::Preparing || s_fw.state == FwState::Downloading; }

// The notes file holds the last versions, newest first, each under a line "== 1.0.35 ==". Keep every
// version newer than this one, so a unit several versions behind shows everything it would get.
static String notesSince(const String& all) {
  String out; int i = 0;
  bool keep = false;
  while (i < (int)all.length()) {
    int e = all.indexOf('\n', i); if (e < 0) e = all.length();
    String line = all.substring(i, e); i = e + 1;
    if (line.startsWith("== ")) {
      String v = line.substring(3); v.replace("=", ""); v.trim();
      keep = verCmp(v, FW_VERSION) > 0;
      if (keep) out += (out.length() ? "\n" : "") + String("Version ") + v + "\n";
      continue;
    }
    if (keep && out.length() < 16000) out += line + "\n";
  }
  out.trim();
  return out;
}

static String httpsGet(const String& url, int& code, size_t maxLen) {
  WiFiClientSecure c; c.setCACert(FW_ROOT_CAS); c.setHandshakeTimeout(20);
  HTTPClient h; h.setTimeout(15000); h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  String body;
  if (!h.begin(c, url)) { code = -1; return body; }
  code = h.GET();
  if (code == 200) { body = h.getString(); if (body.length() > maxLen) body = body.substring(0, maxLen); }
  h.end();
  return body;
}

static void checkTask(void*) {
  { TlsInPsram tls;                                         // released before the task ends
  int code = 0;
  String m = httpsGet(String(FW_BASE) + FW_EDITION ".json", code, 4096);
  JsonDocument d;
  if (code != 200 || deserializeJson(d, m) || !d["version"].is<const char*>()) {
    s_fw.error = "couldn't reach GitHub (" + String(code) + ")";
    s_fw.state = FwState::Idle; s_nextCheck = millis() + RETRY_MS;
  } else {
    String v = d["version"].as<String>();
    bool newer = verCmp(v, FW_VERSION) > 0;
    // fetch what's new for a new version, or again if the notes didn't have it yet (GitHub Pages can serve
    // the new version number a few minutes before the new notes file)
    bool notesMissing = newer && s_fw.notes.indexOf("Version " + v) < 0;
    if (v != s_fw.latest || notesMissing) {
      String n = httpsGet(String(FW_BASE) + FW_EDITION "-notes.txt", code, 40000);
      s_fw.notes = code == 200 ? notesSince(n) : String("");
      if (newer && v != s_fw.latest) evLog(EV_SYSTEM, "Reef Watch", "update available: " + v, 0);
    }
    s_fw.latest = v; s_fw.error = ""; s_fw.checkedAt = millis();
    s_fw.state = FwState::Idle;
    s_nextCheck = millis() + (newer && s_fw.notes.indexOf("Version " + v) < 0 ? NOTES_RETRY_MS : CHECK_EVERY_MS);
  }
  }
  s_busy = false;
  vTaskDelete(nullptr);
}

#ifdef REEF_PRO
// Pro: the 7" panel's picture lives in PSRAM, which shares the chip's memory bus with flash, so the screen
// flickers while flash is written. Download the whole update into PSRAM first (screen steady, and a stalled
// download never touches flash), then write it to flash in one go (10-15 s).
#include <Update.h>
static volatile bool s_writing = false;
static volatile bool s_warnStart = false, s_goWrite = false;   // download done: screen warning, then write
static bool downloadThenFlash(const String& url, String& err) {
  WiFiClientSecure c; c.setCACert(FW_ROOT_CAS); c.setHandshakeTimeout(30); c.setTimeout(30);
  HTTPClient h; h.setTimeout(30000); h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!h.begin(c, url)) { err = "couldn't reach GitHub"; return false; }
  int code = h.GET();
  if (code != 200) { err = "download: HTTP " + String(code); h.end(); return false; }
  int len = h.getSize();
  if (len < 65536 || len > 6 * 1024 * 1024) { err = "download: unexpected size " + String(len); h.end(); return false; }
  uint8_t* buf = (uint8_t*)heap_caps_malloc(len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buf) { err = "not enough memory for the download"; h.end(); return false; }
  WiFiClient* st = h.getStreamPtr();
  int got = 0; uint32_t last = millis();
  while (got < len) {
    int a = st->available();
    if (a > 0) {
      int r = st->read(buf + got, min(a, len - got));
      if (r > 0) { got += r; last = millis(); s_fw.progress = (int)((int64_t)got * 100 / len); }
    } else {
      if (!st->connected()) break;
      if (millis() - last > 60000) break;                // nothing for a minute (the screen gives up at 90 s)
      delay(2);
    }
  }
  h.end(); c.stop();
  if (got != len) { heap_caps_free(buf); err = "download stopped at " + String((int)((int64_t)got * 100 / len)) + " %"; return false; }
  if (buf[0] != 0xE9) { heap_caps_free(buf); err = "the download is not a firmware file"; return false; }
  // Writing flash interrupts the 7" panel's picture, so the screen goes dark for it - after a 10 s warning
  // on screen (the loop task shows it and turns the backlight off, then lets us write)
  s_goWrite = false; s_warnStart = true;
  for (uint32_t t = millis(); !s_goWrite && millis() - t < 20000; ) delay(50);
  s_writing = true;
  bool ok = Update.begin(len, U_FLASH);
  for (int off = 0; ok && off < len; off += 4096) { int n = min(4096, len - off); ok = Update.write(buf + off, n) == (size_t)n; }
  ok = ok && Update.end(true);
  if (!ok) { err = String("writing the update failed: ") + Update.errorString(); Update.abort(); }
  heap_caps_free(buf);
  s_writing = false;
  return ok;
}
#endif

#ifdef REEF_PRO
// "Warning - install starting in 10 ... screen will go blank for 20 seconds", then the backlight off. Blocks (loop task).
void fwBlankWarning() {
  for (int left = 10; left > 0; left--) {
    uiShowSetup(true, "Warning", "install starting in " + String(left), "screen will go blank\nfor 20 seconds\ndo not unplug");
    uint32_t t = millis();
    while (millis() - t < 1000) { lv_timer_handler(); delay(20); }
  }
  displaySetBrightness(0);
}
#endif

static void installTask(void*) {
  {
  TlsInPsram tls;                                           // client and TLS memory released before the task ends
  String url = String(FW_BASE) + "reefwatch-" FW_EDITION "-" + s_fw.latest + ".bin";
#ifdef REEF_PRO
  String err; s_installOk = downloadThenFlash(url, err);
  if (!s_installOk) s_fw.error = "update failed: " + err;
#else
  WiFiClientSecure c; c.setCACert(FW_ROOT_CAS); c.setHandshakeTimeout(30); c.setTimeout(30);
  httpUpdate.rebootOnUpdate(false);
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  httpUpdate.onProgress([](int cur, int total) { if (total > 0) s_fw.progress = (int)((int64_t)cur * 100 / total); });
  t_httpUpdate_return r = httpUpdate.update(c, url);
  s_installOk = r == HTTP_UPDATE_OK;
  if (!s_installOk) s_fw.error = "update failed: " + httpUpdate.getLastErrorString();
  c.stop();
#endif
  }
  s_installDone = true;
  vTaskDelete(nullptr);
}

void fwCheckNow() {
  if (s_busy || WiFi.status() != WL_CONNECTED) return;
  s_busy = true; s_fw.state = FwState::Checking;
  if (xTaskCreatePinnedToCore(checkTask, "fwcheck", 12288, nullptr, 1, nullptr, 0) != pdPASS) { s_busy = false; s_fw.state = FwState::Idle; }
}

bool fwInstall(bool force) {
  if (s_busy || WiFi.status() != WL_CONNECTED || !s_fw.latest.length()) return false;
  if (!force && !fwUpdateAvailable()) return false;
  s_busy = true; s_force = force; s_fw.error = ""; s_fw.progress = 0;
  s_fw.state = FwState::Preparing;                           // the loop shows the screen message, then starts it
  return true;
}

void fwUpdateTick() {
  uint32_t now = millis();
  if (s_fw.state == FwState::Preparing) {                   // in the loop task: screen work is safe here
    evLog(EV_SYSTEM, "Reef Watch", "installing " + s_fw.latest + " from GitHub (was " FW_VERSION ")", 1);
    uiShowSetup(true, "Updating firmware", "downloading " + s_fw.latest, "do not unplug");
    s_installDone = false; s_fw.state = FwState::Downloading;
    if (xTaskCreatePinnedToCore(installTask, "fwinstall", 12288, nullptr, 1, nullptr, 0) != pdPASS) {
      s_fw.error = "low on memory"; s_fw.state = FwState::Failed; s_busy = false; uiShowSetup(false, "", "", "");
    }
    return;
  }
  if (s_fw.state == FwState::Downloading) {
    static int shown = -1, lastProg = -1;
    static uint32_t progAt = 0;
    if (s_fw.progress != lastProg) { lastProg = s_fw.progress; progAt = now; }
#ifdef REEF_PRO
    if (s_warnStart) {                                     // downloaded: 10 s warning, then dark while it writes
      s_warnStart = false;
      fwBlankWarning();
      s_goWrite = true;
    }
    if (s_writing || s_goWrite) progAt = now;              // writing to flash: the stall check doesn't apply
    if (s_goWrite) { if (!s_installDone) return; } else
#endif
    if (s_fw.progress / 5 != shown) { shown = s_fw.progress / 5; uiShowSetup(true, "Updating firmware", "downloading " + String(s_fw.progress) + " %", "do not unplug"); }
    // Stalled: no progress for 90 s (the connection to GitHub stopped). A half-written update is never
    // started, so restart on the version that is running now and say so.
    if (!s_installDone && progAt && now - progAt > 90000UL) {
      uiShowSetup(true, "Update stalled", "restarting on " FW_VERSION, "try again later");
      evLog(EV_SYSTEM, "Reef Watch", "update " + s_fw.latest + " stalled at " + String(s_fw.progress) + " % - restarting on " FW_VERSION, 1, true);
      g_powerAvg.save(); g_probeAvg.save();
      uint32_t t = millis(); while (millis() - t < 3000) { lv_timer_handler(); delay(20); }
      ESP.restart();
    }
    if (!s_installDone) return;
    if (s_installOk) {
      uiShowSetup(true, "Update installed", "restarting...", "");
      evLog(EV_SYSTEM, "Reef Watch", "update " + s_fw.latest + " installed - restarting", 1);
      g_powerAvg.save(); g_probeAvg.save();
      delay(1500); ESP.restart();
    }
    evLog(EV_SYSTEM, "Reef Watch", s_fw.error, 1, true);
#ifdef REEF_PRO
    if (s_goWrite) { displaySetBrightness(255); s_goWrite = false; }
#endif
    s_fw.state = FwState::Failed; s_busy = false;
    uiShowSetup(false, "", "", "");
    return;
  }
  if (!s_busy && g_settings.updateCheck && (int32_t)(now - s_nextCheck) >= 0 && WiFi.status() == WL_CONNECTED) fwCheckNow();
}
