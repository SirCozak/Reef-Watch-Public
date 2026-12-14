#pragma once
// Firmware updates from the public Reef Watch releases (GitHub Pages, HTTPS with certificate checks).
// Once a day (if allowed on the settings page) the unit reads the installer manifest for its edition; when a
// newer version is there it says so (SYSTEM button / System page / settings page) and keeps its release
// notes. Nothing installs by itself: the owner starts it (System view on the Pro, or the settings page).
#include <Arduino.h>

enum class FwState : uint8_t { Idle, Checking, Ready, Preparing, Downloading, Failed };
struct FwInfo {
  FwState  state = FwState::Idle;
  String   latest;            // newest version published ("" = not known yet)
  String   notes;             // what's new in it (plain text)
  String   error;             // last check / install problem
  int      progress = 0;      // download %, while Downloading
  uint32_t checkedAt = 0;     // millis() of the last successful check (0 = never)
};

void          fwUpdateTick();                 // from loop(): daily check, and drives an install
void          fwCheckNow();                   // check straight away (settings page button)
bool          fwUpdateAvailable();            // a newer version than this one is published
bool          fwInstalling();
void          fwBlankWarning();                // Pro: 10 s countdown on screen, then backlight off (writing flash)                 // an update from GitHub is being prepared or downloaded
bool          fwInstall(bool force = false);  // start installing the latest (force: even if not newer)
const FwInfo& fwInfo();
