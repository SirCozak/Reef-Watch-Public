#pragma once
// Sunrise / sunset for a place and day (NOAA approximation, good to a few minutes). Local time, minutes past
// midnight. Returns false in polar day/night (no sunrise or sunset).
#include <Arduino.h>
#include <time.h>
bool sunTimes(time_t day, float lat, float lon, int& riseMin, int& setMin);
