#include "suntimes.h"
#include <math.h>

bool sunTimes(time_t day, float lat, float lon, int& riseMin, int& setMin) {
  struct tm lt; localtime_r(&day, &lt);
  struct tm ut; gmtime_r(&day, &ut);
  // local offset from UTC in minutes (handles BST/GMT): compare the two broken-down times
  int off = (lt.tm_hour - ut.tm_hour) * 60 + (lt.tm_min - ut.tm_min);
  if (lt.tm_yday != ut.tm_yday) off += (lt.tm_yday > ut.tm_yday || (lt.tm_yday == 0 && ut.tm_yday > 300)) ? 1440 : -1440;
  const double D = M_PI / 180.0;
  double g = 2 * M_PI / 365.0 * (lt.tm_yday + 0.5);                       // fractional year at local noon
  double eqt = 229.18 * (0.000075 + 0.001868 * cos(g) - 0.032077 * sin(g) - 0.014615 * cos(2 * g) - 0.040849 * sin(2 * g));
  double decl = 0.006918 - 0.399912 * cos(g) + 0.070257 * sin(g) - 0.006758 * cos(2 * g) + 0.000907 * sin(2 * g)
              - 0.002697 * cos(3 * g) + 0.00148 * sin(3 * g);
  double c = cos(90.833 * D) / (cos(lat * D) * cos(decl)) - tan(lat * D) * tan(decl);
  if (c < -1 || c > 1) return false;
  double ha = acos(c) / D;
  double rise = 720 - 4 * (lon + ha) - eqt, set = 720 - 4 * (lon - ha) - eqt;   // UTC minutes
  riseMin = ((int)lround(rise) + off + 1440) % 1440;
  setMin  = ((int)lround(set) + off + 1440) % 1440;
  return true;
}
