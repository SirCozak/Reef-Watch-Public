// Reef Watch Pro: Waveshare ESP32-S3-Touch-LCD-7
// 800x480 RGB565 panel (frame buffer in PSRAM) + GT911 touch via LovyanGFX, glued to LVGL 8.3.
// Backlight, LCD reset and touch reset sit on a CH422G I/O expander on the shared I2C bus.
#include "display.h"
#include "config.h"
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#include <lvgl.h>
#include <esp_heap_caps.h>

// ---------------------------------------------------------------- CH422G
// Two I2C "addresses" act as registers: 0x24 = mode (bit0 = outputs on), 0x38 = output levels EXIO0..7
static uint8_t s_exio = EXIO_TP_RST | EXIO_LCD_RST | EXIO_SD_CS;   // backlight off, USB selected

// Uses LovyanGFX's own I2C driver (port 0) so it can share the bus with the GT911 touch driver.
static void exioWrite() { lgfx::i2c::transactionWrite(0, 0x38, &s_exio, 1, 400000); }
static void exioInit() {
  lgfx::i2c::init(0, PIN_I2C_SDA, PIN_I2C_SCL);
  const uint8_t mode = 0x01;
  lgfx::i2c::transactionWrite(0, 0x24, &mode, 1, 400000);
  exioWrite();
}
static void exioSet(uint8_t bit, bool on) { if (on) s_exio |= bit; else s_exio &= ~bit; exioWrite(); }

// GT911 reset: hold INT low while releasing RST -> I2C address 0x5D
static void touchReset() {
  pinMode(PIN_TP_INT, OUTPUT); digitalWrite(PIN_TP_INT, LOW);
  exioSet(EXIO_TP_RST, false); delay(10);
  exioSet(EXIO_TP_RST, true);  delay(10);
  pinMode(PIN_TP_INT, INPUT);  delay(60);
}

// ---------------------------------------------------------------- LovyanGFX device
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_RGB   _panel;
  lgfx::Bus_RGB     _bus;
  lgfx::Touch_GT911 _touch;

 public:
  LGFX() {
    { auto cfg = _panel.config();
      cfg.memory_width  = PRO_W; cfg.memory_height = PRO_H;
      cfg.panel_width   = PRO_W; cfg.panel_height  = PRO_H;
      cfg.offset_x = 0; cfg.offset_y = 0;
      _panel.config(cfg); }
    { auto cfg = _panel.config_detail();
      cfg.use_psram = 1;
      _panel.config_detail(cfg); }

    { auto cfg = _bus.config();
      cfg.panel = &_panel;
      const int8_t b[] = PIN_RGB_B, g[] = PIN_RGB_G, r[] = PIN_RGB_R;
      for (int i = 0; i < 5; i++) cfg.pin_data[i]      = b[i];   // d0..d4   blue
      for (int i = 0; i < 6; i++) cfg.pin_data[5 + i]  = g[i];   // d5..d10  green
      for (int i = 0; i < 5; i++) cfg.pin_data[11 + i] = r[i];   // d11..d15 red
      cfg.pin_henable = PIN_RGB_DE;
      cfg.pin_vsync   = PIN_RGB_VSYNC;
      cfg.pin_hsync   = PIN_RGB_HSYNC;
      cfg.pin_pclk    = PIN_RGB_PCLK;
      cfg.freq_write  = 12000000;            // 12 MHz: ~28 Hz refresh, more PSRAM headroom for Wi-Fi (stops twitching)
      cfg.hsync_polarity = 0; cfg.hsync_front_porch = 8; cfg.hsync_pulse_width = 4; cfg.hsync_back_porch = 8;
      cfg.vsync_polarity = 0; cfg.vsync_front_porch = 16; cfg.vsync_pulse_width = 4; cfg.vsync_back_porch = 16;
      cfg.pclk_active_neg = 1; cfg.de_idle_high = 0; cfg.pclk_idle_high = 0;
      _bus.config(cfg);
      _panel.setBus(&_bus); }

    { auto cfg = _touch.config();
      cfg.x_min = 0; cfg.x_max = PRO_W - 1; cfg.y_min = 0; cfg.y_max = PRO_H - 1;
      cfg.pin_int = PIN_TP_INT; cfg.pin_rst = -1;
      cfg.bus_shared = true; cfg.offset_rotation = 0;
      cfg.i2c_port = 0; cfg.i2c_addr = 0x5D;
      cfg.pin_sda = PIN_I2C_SDA; cfg.pin_scl = PIN_I2C_SCL; cfg.freq = 400000;
      _touch.config(cfg);
      _panel.setTouch(&_touch); }

    setPanel(&_panel);
  }
};

static LGFX tft;
static lv_disp_draw_buf_t s_drawBuf;
static lv_disp_drv_t      s_dispDrv;
static lv_indev_drv_t     s_indevDrv;
static volatile uint32_t  s_lastTouch = 0;
static constexpr int      BUF_LINES = 20;     // was 48: two 77 KB buffers in internal RAM starved Wi-Fi of memory

static void flushCb(lv_disp_drv_t* drv, const lv_area_t* a, lv_color_t* px) {
  uint32_t w = a->x2 - a->x1 + 1, h = a->y2 - a->y1 + 1;
  tft.pushImage(a->x1, a->y1, w, h, (lgfx::rgb565_t*)&px->full);
  lv_disp_flush_ready(drv);
}

static volatile bool s_asleep = false, s_swallow = false;
void displaySetAsleep(bool a) { s_asleep = a; }
// Night shade: the backlight is only on/off (it is switched by the I/O expander), so dim by laying a black,
// partly transparent layer over everything. It sits at the back of the top layer (under the setup/update
// panel) and lets touches through.
static lv_obj_t* s_shade = nullptr;
void displaySetShade(uint8_t pct) {
  static int last = -1;
  if (pct > 90) pct = 90;
  if (pct == last) return;
  last = pct;
  if (!s_shade) {
    s_shade = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_shade);
    lv_obj_set_size(s_shade, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_shade, lv_color_black(), 0);
    lv_obj_clear_flag(s_shade, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_move_background(s_shade);
  }
  if (!pct) { lv_obj_add_flag(s_shade, LV_OBJ_FLAG_HIDDEN); return; }
  lv_obj_set_style_bg_opa(s_shade, (lv_opa_t)(pct * 255 / 100), 0);
  lv_obj_clear_flag(s_shade, LV_OBJ_FLAG_HIDDEN);
}
static void touchCb(lv_indev_drv_t*, lv_indev_data_t* data) {
  uint16_t x, y;
  if (tft.getTouch(&x, &y)) {
    s_lastTouch = millis();
    if (s_asleep) s_swallow = true;              // screen was off: this touch only wakes it, it presses nothing
    if (s_swallow) { data->state = LV_INDEV_STATE_REL; return; }
    data->state = LV_INDEV_STATE_PR;
    data->point.x = x; data->point.y = y;
  } else {
    s_swallow = false;
    data->state = LV_INDEV_STATE_REL;
  }
}

void displayInit() {
  exioInit();
  exioSet(EXIO_LCD_RST, false); delay(10); exioSet(EXIO_LCD_RST, true); delay(20);
  touchReset();

  tft.init();
  tft.fillScreen(TFT_BLACK);
  exioSet(EXIO_BL, true);

  lv_init();
  size_t px = PRO_W * BUF_LINES;
  auto* b1 = (lv_color_t*)heap_caps_malloc(px * sizeof(lv_color_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  // one buffer: the flush below is synchronous, so a second buffer never let LVGL draw ahead
  lv_disp_draw_buf_init(&s_drawBuf, b1, nullptr, px);

  lv_disp_drv_init(&s_dispDrv);
  s_dispDrv.hor_res  = PRO_W;
  s_dispDrv.ver_res  = PRO_H;
  s_dispDrv.flush_cb = flushCb;
  s_dispDrv.draw_buf = &s_drawBuf;
  lv_disp_drv_register(&s_dispDrv);

  lv_indev_drv_init(&s_indevDrv);
  s_indevDrv.type    = LV_INDEV_TYPE_POINTER;
  s_indevDrv.read_cb = touchCb;
  lv_indev_drv_register(&s_indevDrv);
  s_lastTouch = millis();
}

// The 7" backlight is on/off only (CH422G output), so any non-zero level means on.
void displaySetBrightness(uint8_t level) { exioSet(EXIO_BL, level > 0); }
uint32_t displayLastTouchMs() { return s_lastTouch; }
void displayPoke() { s_lastTouch = millis(); }   // counts as a touch (screenshots from the web page)
