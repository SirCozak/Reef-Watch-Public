#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// Starts the background poller (FreeRTOS task on core 0).
void reefClientStart();

// Ask the poller to refresh everything on its next loop (e.g. after settings change).
void reefClientPollNow();
void reefClientPollSoon(uint32_t ms);   // read every device once, ms from now

// Synchronous GET of http://<ip><path>; returns body (or "" on error, err filled).
String reefHttpGet(const String& ip, const String& path, int& httpCode, uint32_t timeoutMs = 5000);

// ---- LAN discovery --------------------------------------------------------
struct FoundDevice { String ip, model, name; };
void   reefScanStart();          // scans the local /24 for Red Sea devices
bool   reefScanRunning();
int    reefScanProgress();       // 0..254
String reefScanResultsJson();    // JSON array of found devices
