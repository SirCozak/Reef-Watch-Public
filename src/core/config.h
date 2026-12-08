#pragma once
// ---------------------------------------------------------------------------
// Reef Watch compile-time defaults. Everything here can be overridden at
// runtime from the on-board settings page (http://reefwatch.local/).
// ---------------------------------------------------------------------------

// Each edition has its own version number
#ifdef REEF_PRO
  #define FW_VERSION      "1.0.29"    // Reef Watch Pro
#else
  #define FW_VERSION      "2.0.29"    // Reef Watch Lite
#endif

// Edition: Reef Watch Lite (1.28" round display) or Reef Watch Pro (7" touch display, adds device control).
// Selected by the PlatformIO environment (-DREEF_PRO for Pro).
#ifdef REEF_PRO
  #define EDITION         "Pro"
#else
  #define EDITION         "Lite"
#endif
#define PRODUCT_NAME      "Reef Watch " EDITION
#ifdef REEF_PRO
  #define HOSTNAME        "reefwatchpro"         // -> http://reefwatchpro.local/
#else
  #define HOSTNAME        "reefwatch"            // -> http://reefwatch.local/
#endif

// Setup access point (used on first boot, or if home Wi-Fi is unreachable)
#ifdef REEF_PRO
  #define AP_SSID         "ReefWatchPro-Setup"
#else
  #define AP_SSID         "ReefWatch-Setup"
#endif
#define AP_PASS           "reefsetup"            // min 8 chars

// Over-the-air updates (PlatformIO "ota" environment, or the Update page on the settings site)
#define OTA_PASSWORD      "reefota"              // default; the owner can change it on the settings page

// Optional defaults so you can skip the setup portal (leave "" to use portal)
#define DEFAULT_WIFI_SSID ""
#define DEFAULT_WIFI_PASS ""
#define DEFAULT_IP_CONTROL ""                     // ReefControl - found by the network scan
#define DEFAULT_IP_ATO     ""                     // ReefATO+ - found by the network scan
#define DEFAULT_IP_DOSE    ""                     // ReefDose - found by the network scan
#define DEFAULT_IP_MAT     ""                     // ReefMat - found by the network scan
#define DEFAULT_IP_POWER   ""                     // ReefControl Power - found by the network scan
#define DEFAULT_IP_RUN     ""                     // ReefRun Dual Controller - found by the network scan
#define DEFAULT_IP_LED1    ""                     // ReefLED 1 - found by the network scan
#define DEFAULT_IP_LED2    ""                     // ReefLED 2 - found by the network scan
#define DEFAULT_IP_WAVE1   ""                     // ReefWave 1 - found by the network scan
#define DEFAULT_IP_WAVE2   ""                     // ReefWave 2 - found by the network scan

// Poll intervals (ms). Mirrors what the Home Assistant integration uses.
// every device is read every 30 s; 5 s after a Pro button or routine switches something
#define POLL_CONTROL_MS   30000
#define POLL_ATO_MS       30000
#define POLL_DOSE_MS      30000
#define POLL_MAT_MS       30000
#define POLL_RUN_MS       30000
#define POLL_POWER_MS     30000
#define POLL_LED_MS       30000
#define POLL_WAVE_MS      30000
#define POLL_CLOUD_STEP_MS 15000   // ReefBeat cloud link: one device every 15 s
#define HTTP_TIMEOUT_MS   5000
#define STALE_AFTER_MS    (10UL * 60UL * 1000UL)   // data older than this = offline

// UI behaviour
#define UI_RETURN_HOME_MS 60000      // after a touch, auto-rotate / alert focus resumes after 60 s
#define UI_WAKE_MS        30000      // full brightness for 30 s after a touch
#define SCREEN_WAKE_MS    (15UL * 60UL * 1000UL)   // screen-off period: a touch turns it on for 15 min

// Time (only used for the clock and night dimming; optional)
#define TZ_INFO           "GMT0BST,M3.5.0/1,M10.5.0"   // Europe/London
#define NTP_SERVER        "pool.ntp.org"

#ifdef REEF_PRO
// ---------------------------------------------------------------------------
// Waveshare ESP32-S3-Touch-LCD-7 pin map (docs.waveshare.com/ESP32-S3-Touch-LCD-7)
// 800x480 RGB565 panel, GT911 touch, CH422G I/O expander on the shared I2C bus
// ---------------------------------------------------------------------------
#define PRO_W          800
#define PRO_H          480
#define PIN_RGB_PCLK    7
#define PIN_RGB_DE      5
#define PIN_RGB_VSYNC   3
#define PIN_RGB_HSYNC  46
#define PIN_RGB_B { 14, 38, 18, 17, 10 }          // B3..B7
#define PIN_RGB_G { 39,  0, 45, 48, 47, 21 }      // G2..G7
#define PIN_RGB_R {  1,  2, 42, 41, 40 }          // R3..R7
#define PIN_I2C_SDA     8
#define PIN_I2C_SCL     9
#define PIN_TP_INT      4
// CH422G outputs (EXIO bits)
#define EXIO_TP_RST   (1 << 1)
#define EXIO_BL       (1 << 2)
#define EXIO_LCD_RST  (1 << 3)
#define EXIO_SD_CS    (1 << 4)
#define EXIO_USB_SEL  (1 << 5)                     // low = USB, high = CAN
#else
// ---------------------------------------------------------------------------
// Waveshare ESP32-S3-Touch-LCD-1.28 pin map (from the Waveshare wiki)
// ---------------------------------------------------------------------------
#define PIN_LCD_SCLK  10
#define PIN_LCD_MOSI  11
#define PIN_LCD_MISO  12
#define PIN_LCD_DC     8
#define PIN_LCD_CS     9
#define PIN_LCD_RST   14
#define PIN_LCD_BL     2
#define PIN_TP_SDA     6
#define PIN_TP_SCL     7
#define PIN_TP_INT     5
#define PIN_TP_RST    13
#define PIN_BAT_ADC    1
#endif

// Fast (internal) memory: Wi-Fi needs it to receive. Below this a warning goes in the event log and the
// System page shows it in amber. Releases are refused if the minimum since start is below it.
#define MEM_WARN_KB 40
