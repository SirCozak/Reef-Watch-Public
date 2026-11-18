// Minimal LVGL 8.3 configuration for a 240x240 GC9A01 round panel.
// Anything not set here falls back to LVGL's defaults (lv_conf_internal.h).
#ifndef LV_CONF_H
#define LV_CONF_H
#include <stdint.h>

#define LV_COLOR_DEPTH            16
#define LV_COLOR_16_SWAP          0     // LovyanGFX swaps bytes itself
#define LV_MEM_CUSTOM             0
#ifdef REEF_PRO
  #define LV_MEM_SIZE             (1024U * 1024U)     // Pro: 1 MB LVGL heap in PSRAM
  #define LV_MEM_POOL_INCLUDE     <esp32-hal-psram.h>
  #define LV_MEM_POOL_ALLOC       ps_malloc
#else
  #define LV_MEM_SIZE             (72U * 1024U)
#endif
#define LV_TICK_CUSTOM            1
#define LV_TICK_CUSTOM_INCLUDE    "Arduino.h"
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (millis())
#define LV_DISP_DEF_REFR_PERIOD   20
#define LV_INDEV_DEF_READ_PERIOD  20
#define LV_DPI_DEF                200

#define LV_USE_LOG                0
#define LV_USE_PERF_MONITOR       0
#define LV_USE_MEM_MONITOR        0

#define LV_FONT_MONTSERRAT_12     1
#define LV_FONT_MONTSERRAT_14     1
#define LV_FONT_MONTSERRAT_16     1
#define LV_FONT_MONTSERRAT_20     1
#define LV_FONT_MONTSERRAT_28     1
#define LV_FONT_MONTSERRAT_40     1
#define LV_FONT_DEFAULT           &lv_font_montserrat_16

#define LV_USE_THEME_DEFAULT      1
#define LV_THEME_DEFAULT_DARK     1
#define LV_USE_TILEVIEW           1
#define LV_USE_ARC                1
#define LV_USE_BAR                1
#define LV_USE_LABEL              1
#define LV_USE_METER              1
#define LV_USE_LINE               1
#define LV_USE_SNAPSHOT           1     // /api/screenshot on the settings site

#endif
