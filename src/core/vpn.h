#pragma once
// Reef Watch (Lite and Pro) – WireGuard VPN back to the home router, for using a unit away from home (e.g. at work).
// The owner pastes the client config file their router gives them (WireGuard .conf) into the settings page.
// The tunnel is only used when the unit is NOT on its home Wi-Fi (the first Wi-Fi network in the settings).
#include <Arduino.h>

void   vpnTick();                 // main loop, once a second (after Wi-Fi is up and the clock is set)
bool   vpnUp();                   // tunnel connected
String vpnStatus();               // "off", "at home - not needed", "connecting", "connected", "error: ..."
bool   vpnConfigValid(const String& conf, String& err);   // check a pasted config before saving
