#pragma once
// Automatic roll-back after a bad firmware update (both editions).
// The board keeps the previous firmware in its other app slot. A new firmware has to stay up for
// 90 seconds to be marked good; if it fails to do that on three starts in a row (e.g. it crashes
// while starting), the board switches back to the previous firmware by itself.
#include <Arduino.h>

void safebootBegin();      // first thing in setup()
void safebootLoop();       // from loop(): marks the firmware good after 90 s
bool safebootRolledBack(); // true on the first start after a roll-back
String safebootInfo();     // e.g. "app1 (confirmed)"
