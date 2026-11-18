// Automatic roll-back after a bad firmware update (see safeboot.h).
#include "safeboot.h"
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

static constexpr uint8_t  MAX_TRIES = 3;
static constexpr uint32_t GOOD_AFTER_MS = 90000;
static bool s_confirmed = false, s_rolledBack = false;
static String s_running;

void safebootBegin() {
  const esp_partition_t* run = esp_ota_get_running_partition();
  s_running = run ? run->label : "?";
  Preferences p; p.begin("safeboot", false);
  String ok = p.getString("ok", "");
  s_rolledBack = p.getBool("rb", false);
  if (s_rolledBack) p.putBool("rb", false);
  if (ok == s_running) { s_confirmed = true; p.end(); return; }   // known-good firmware
  uint8_t tries = p.getUChar("tries", 0) + 1;
  p.putUChar("tries", tries);
  Serial.printf("[safeboot] new firmware in %s, start %u of %u before it is trusted\n", s_running.c_str(), tries, MAX_TRIES);
  if (tries >= MAX_TRIES) {
    const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
    esp_app_desc_t desc;
    if (other && esp_ota_get_partition_description(other, &desc) == ESP_OK && esp_ota_set_boot_partition(other) == ESP_OK) {
      Serial.printf("[safeboot] firmware in %s keeps failing - going back to %s (%s)\n", s_running.c_str(), other->label, desc.version);
      p.putUChar("tries", 0);
      p.putString("ok", other->label);          // the old one ran fine before
      p.putBool("rb", true);
      p.end();
      delay(200);
      esp_restart();
    }
    Serial.println("[safeboot] no previous firmware to go back to");
    p.putUChar("tries", 0);
  }
  p.end();
}

void safebootLoop() {
  if (s_confirmed || millis() < GOOD_AFTER_MS) return;
  s_confirmed = true;
  Preferences p; p.begin("safeboot", false);
  p.putString("ok", s_running); p.putUChar("tries", 0);
  p.end();
  Serial.printf("[safeboot] firmware in %s confirmed good\n", s_running.c_str());
}

bool safebootRolledBack() { return s_rolledBack; }
String safebootInfo() { return s_running + (s_confirmed ? " (confirmed)" : " (on trial)") + (s_rolledBack ? " - rolled back after a failed update" : ""); }
