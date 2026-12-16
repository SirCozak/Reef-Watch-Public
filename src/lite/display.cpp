// GC9A01 240x240 round IPS + CST816S touch via LovyanGFX, glued to LVGL 8.3.
#include "display.h"
#include "config.h"
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <lvgl.h>
#include <esp_heap_caps.h>

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_GC9A01   _panel;
  lgfx::Bus_SPI        _bus;
  lgfx::Light_PWM      _light;
  lgfx::Touch_CST816S  _touch;

 public:
  LGFX() {
    { auto cfg = _bus.config();
      cfg.spi_host    = SPI2_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = 80000000;
      cfg.freq_read   = 20000000;
      cfg.spi_3wire   = false;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = PIN_LCD_SCLK;
      cfg.pin_mosi    = PIN_LCD_MOSI;
      cfg.pin_miso    = PIN_LCD_MISO;
      cfg.pin_dc      = PIN_LCD_DC;
      _bus.config(cfg);
      _panel.setBus(&_bus); }

    { auto cfg = _panel.config();
      cfg.pin_cs        = PIN_LCD_CS;
      cfg.pin_rst       = PIN_LCD_RST;
      cfg.pin_busy      = -1;
      cfg.panel_width   = 240;
      cfg.panel_height  = 240;
      cfg.memory_width  = 240;
      cfg.memory_height = 240;
      cfg.offset_x = 0; cfg.offset_y = 0; cfg.offset_rotation = 0;
      cfg.readable   = false;
      cfg.invert     = true;     // GC9A01 IPS needs inversion
      cfg.rgb_order  = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;
      _panel.config(cfg); }

    { auto cfg = _light.config();
      cfg.pin_bl = PIN_LCD_BL; cfg.invert = false; cfg.freq = 44100; cfg.pwm_channel = 7;
      _light.config(cfg);
      _panel.setLight(&_light); }

    { auto cfg = _touch.config();
      cfg.x_min = 0; cfg.x_max = 239; cfg.y_min = 0; cfg.y_max = 239;
      cfg.pin_int = PIN_TP_INT; cfg.pin_rst = PIN_TP_RST;
      cfg.bus_shared = false; cfg.offset_rotation = 0;
      cfg.i2c_port = 0; cfg.i2c_addr = 0x15;
      cfg.pin_sda = PIN_TP_SDA; cfg.pin_scl = PIN_TP_SCL; cfg.freq = 400000;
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
static constexpr int      BUF_LINES = 40;

static void flushCb(lv_disp_drv_t* drv, const lv_area_t* a, lv_color_t* px) {
  uint32_t w = a->x2 - a->x1 + 1, h = a->y2 - a->y1 + 1;
  tft.pushImage(a->x1, a->y1, w, h, (lgfx::rgb565_t*)&px->full);
  lv_disp_flush_ready(drv);
}

static volatile bool s_asleep = false, s_swallow = false;
void displaySetAsleep(bool a) { s_asleep = a; }
void displaySetShade(uint8_t) {}               // the Lite dims its backlight instead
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
  tft.init();
  tft.setRotation(0);          // change 0..3 if your mounting is rotated
  tft.fillScreen(TFT_BLACK);
  tft.setBrightness(180);

  lv_init();
  size_t bytes = 240 * BUF_LINES * sizeof(lv_color_t);
  auto* b1 = (lv_color_t*)heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  auto* b2 = (lv_color_t*)heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  lv_disp_draw_buf_init(&s_drawBuf, b1, b2, 240 * BUF_LINES);

  lv_disp_drv_init(&s_dispDrv);
  s_dispDrv.hor_res  = 240;
  s_dispDrv.ver_res  = 240;
  s_dispDrv.flush_cb = flushCb;
  s_dispDrv.draw_buf = &s_drawBuf;
  lv_disp_drv_register(&s_dispDrv);

  lv_indev_drv_init(&s_indevDrv);
  s_indevDrv.type    = LV_INDEV_TYPE_POINTER;
  s_indevDrv.read_cb = touchCb;
  lv_indev_drv_register(&s_indevDrv);
  s_lastTouch = millis();
}

void     displaySetBrightness(uint8_t level) { tft.setBrightness(level); }
uint32_t displayLastTouchMs() { return s_lastTouch; }
void displayPoke() { s_lastTouch = millis(); }   // counts as a touch (screenshots from the web page)
