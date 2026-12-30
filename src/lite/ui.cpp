// ---------------------------------------------------------------------------
// "Reef Watch" UI for the 240x240 round display (LVGL 8.3).
// Pages (swipe or auto-rotate):
//   Overview · Temp · pH · Salinity · ORP · ATO · Dose · Mat · Pumps · Power
//   · Lights · Flow · System
// Layout rule: all text stays inside the ring; only short labels sit in the
// open gap at the bottom of the 270° gauges.
// Fonts: Barlow Condensed (numbers/body) + Inter (small caps labels), converted
// with lv_font_conv into src/fonts/.
// ---------------------------------------------------------------------------
#ifdef REEF_PRO
#include "maint.h"
#endif
#include "feeder.h"
#include <climits>
#include "psram.h"
#include "ui.h"
#include "settings.h"
#include "config.h"
#include "display.h"
#include "eventlog.h"
#include "history.h"
#include "vpn.h"
#include "fw_update.h"
#include <lvgl.h>
#include "esp_heap_caps.h"
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <time.h>
#ifdef REEF_PRO
#include "../pro/pro_shell.h"
#include "../pro/routines.h"   // Pro: these pages become the dials of the 7" dashboard
#endif

LV_FONT_DECLARE(font_bc72);
LV_FONT_DECLARE(font_bc60);
LV_FONT_DECLARE(font_bc44);
LV_FONT_DECLARE(font_bc36);
LV_FONT_DECLARE(font_bc24);
LV_FONT_DECLARE(font_bc17);
LV_FONT_DECLARE(font_inter10);

// ---- palette ---------------------------------------------------------------
#define HEX(h) lv_color_hex(h)
static const lv_color_t C_BG_TOP = HEX(0x1D2026), C_BG_BOT = HEX(0x121418);
static const lv_color_t C_TEXT = HEX(0xF3F1EE), C_SUB = HEX(0xC9C5BE), C_LBL = HEX(0x9A9FA8);
static const lv_color_t C_TRACK = HEX(0x2A2D33), C_TICK = HEX(0x4A4E56), C_IDLE = HEX(0x6E737C);
static const lv_color_t C_OK = HEX(0x3DDC97), C_WARN = HEX(0xFFB020), C_ALARM = HEX(0xFF4D4F);
#ifdef REEF_PRO
static const lv_color_t C_MAINT = HEX(0xFFE04D);    // maintenance reminders (Pro): yellow, not a warning
#endif
// one colour per subject
static const lv_color_t C_TEMP = HEX(0xFF7A59), C_PH = HEX(0xA89BFF), C_SAL = HEX(0x38D6E8), C_ORP = HEX(0xB6E35A);
static const lv_color_t C_ATO = HEX(0x5B8CFF), C_MAT = HEX(0xE8C07A), C_RUN = HEX(0x2EC4B6), C_PWR = HEX(0xFFC145);
static const lv_color_t C_LED = HEX(0x9FD0FF), C_WAVE = HEX(0x4FD1A5), C_SETUP = HEX(0x2EC4B6);
// Red Sea Complete Reef Care 4-part bottle colours (Part 1..4)
static const lv_color_t C_PART[4] = {HEX(0x26C2FF), HEX(0x48FF38), HEX(0xE30BCA), HEX(0xFF344F)};

static lv_color_t levelColor(Level l, lv_color_t okColor) {
  switch (l) {
    case Level::Warn:  return C_WARN;
    case Level::Alarm: return C_ALARM;
    default:           return okColor;
  }
}
static lv_color_t tint(lv_color_t c) { return lv_color_mix(c, C_BG_BOT, 60); }   // ~23 % of the colour
static String fmt(float v, int dec) { return isnan(v) ? String("--") : String(v, dec); }
static String upper(String s) { s.toUpperCase(); return s; }
// "ReefDose off unexpectedly" -> "OFF UNEXPECTEDLY": the page already says which device, and it fits the title
static String offTitle(const String& t) {
  if (t.endsWith("switched off"))      return "SWITCHED OFF";
  if (t.endsWith("off by Reef Watch")) return "OFF BY REEF WATCH";
  if (t.endsWith("off unexpectedly"))  return "OFF UNEXPECTEDLY";
  return t;
}
// The ReefMat and ReefATO+ dials keep their name and show the alert on a line below it, so without the device's name
static String statusOf(const String& t) {
  if (t.endsWith(" offline"))          return "OFFLINE";
  if (t == "Fleece nearly finished")   return "NEARLY FINISHED";
  if (t == "Fleece roll finished")     return "ROLL FINISHED";
  if (t.startsWith("ReefMat jammed"))  return "ROLL JAMMED";         // the bottom line says what to check
  String o = offTitle(t);
  if (o.startsWith("ATO "))            o = o.substring(4);           // "ATO reservoir empty" -> "RESERVOIR EMPTY"
  o.toUpperCase();
  return o;
}
static String hexOf(lv_color_t c) {           // for "#RRGGBB text#" recolouring
  char b[8]; uint32_t v = lv_color_to32(c); snprintf(b, sizeof b, "%06X", (unsigned)(v & 0xFFFFFF)); return String(b);
}
static const char* DOT = " \xC2\xB7 ";        // " · "

// ---- pages -----------------------------------------------------------------
enum Page { P_HOME, P_TEMP, P_PH, P_SAL, P_ORP, P_ATO, P_DOSE, P_DOSE2, P_MAT, P_RUN, P_POWER, P_LED, P_WAVE, P_SYS, P_FEED, P_COUNT };
static_assert((int)P_COUNT == (int)PG_COUNT, "ui page list must match UiPage in reef_data.h");

static lv_obj_t* tv;
static lv_obj_t* tiles[P_COUNT];
static lv_obj_t* dots[P_COUNT];
static lv_obj_t* pauseRing;                    // ring round the whole screen while something needs you
static lv_obj_t* pageTitle[P_COUNT];           // small caps title per page (alert text replaces it)
static String    pageTitleText[P_COUNT];
static lv_color_t pageTitleColor[P_COUNT];
static lv_obj_t* setupPanel; static lv_obj_t *setupL1, *setupL2, *setupL3;
static lv_obj_t* setupBack = nullptr;       // Pro: black behind the setup / update pop-up, so nothing around it moves

// ---- helpers ------------------------------------------------------------------
// Label centred horizontally at screen y (0..240), x offset from the centre
static lv_obj_t* mkLbl(lv_obj_t* p, const lv_font_t* f, lv_color_t c, int y, const char* txt = "", int x = 0) {
  lv_obj_t* l = lv_label_create(p);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, c, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  if (f == &font_inter10) lv_obj_set_style_text_letter_space(l, 1, 0);
  lv_label_set_text(l, txt);
  lv_obj_align(l, LV_ALIGN_CENTER, x, y - 120);
  return l;
}
// Fixed-width label (for aligned columns / long text that may scroll)
static lv_obj_t* mkLblW(lv_obj_t* p, const lv_font_t* f, lv_color_t c, int y, int x, int w, lv_text_align_t al) {
  lv_obj_t* l = mkLbl(p, f, c, y, "", x);
  lv_obj_set_width(l, w);
  lv_obj_set_style_text_align(l, al, 0);
  lv_obj_align(l, LV_ALIGN_CENTER, x, y - 120);
  return l;
}
static void setTxt(lv_obj_t* l, const String& s) { lv_label_set_text(l, s.c_str()); }
static void setCol(lv_obj_t* l, lv_color_t c) { lv_obj_set_style_text_color(l, c, 0); }
static void show(lv_obj_t* o, bool on) { on ? lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN) : lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }

static lv_obj_t* mkTitle(int page, lv_color_t c, int y, const char* txt) {
  lv_obj_t* l = mkLbl(tiles[page], &font_inter10, c, y, txt);
  lv_obj_set_width(l, 120);
  lv_label_set_long_mode(l, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_align(l, LV_ALIGN_CENTER, 0, y - 120);
  pageTitle[page] = l; pageTitleText[page] = txt; pageTitleColor[page] = c;
  return l;
}

// Second title line (ReefMat, ReefATO+): the name moves up to make room and is never replaced
static lv_obj_t* pageStatus[P_COUNT];
static void mkStatus(int page) {
  lv_obj_t* l = mkLbl(tiles[page], &font_inter10, C_LBL, 66, "");
  lv_obj_set_width(l, 134);
  lv_label_set_long_mode(l, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_align(l, LV_ALIGN_CENTER, 0, 66 - 120);
  pageStatus[page] = l;
}
static void setStatus(int page, const String& t, lv_color_t c) {
  static bool up[P_COUNT];
  setTxt(pageStatus[page], t); setCol(pageStatus[page], c);
  if (up[page] != (t.length() > 0)) { up[page] = t.length() > 0; lv_obj_align(pageTitle[page], LV_ALIGN_CENTER, 0, (up[page] ? 50 : 64) - 120); }
}

// Meter used as a ring: arcs drawn at an outer radius of 112 + r_mod (ticks at 104..112)
struct Ring { lv_obj_t* m; lv_meter_scale_t* sc; };
static Ring mkRing(lv_obj_t* parent, uint16_t sweep, uint16_t rotation, uint16_t ticks) {
  Ring r;
  r.m = lv_meter_create(parent);
  lv_obj_remove_style_all(r.m);
  lv_obj_set_size(r.m, 240, 240);
  lv_obj_set_style_pad_all(r.m, 8, 0);
  lv_obj_center(r.m);
  lv_obj_clear_flag(r.m, LV_OBJ_FLAG_CLICKABLE);
  r.sc = lv_meter_add_scale(r.m);
  lv_meter_set_scale_range(r.m, r.sc, 0, 1000, sweep, rotation);
  lv_meter_set_scale_ticks(r.m, r.sc, ticks, 2, ticks ? 8 : 0, C_TICK);
  return r;
}
static lv_meter_indicator_t* addArc(Ring& r, int width, lv_color_t c, int r_mod, int from = 0, int to = 0) {
  lv_meter_indicator_t* i = lv_meter_add_arc(r.m, r.sc, width, c, r_mod);
  lv_meter_set_indicator_start_value(r.m, i, from);
  lv_meter_set_indicator_end_value(r.m, i, to);
  return i;
}
static void arcSet(Ring& r, lv_meter_indicator_t* i, int from, int to, lv_color_t c) {
  i->type_data.arc.color = c;
  lv_meter_set_indicator_start_value(r.m, i, constrain(from, 0, 1000));
  lv_meter_set_indicator_end_value(r.m, i, constrain(to, 0, 1000));
  lv_obj_invalidate(r.m);
}
static int frac1000(float v, float lo, float hi) {
  if (isnan(v) || hi <= lo) return 0;
  return (int)(constrain((v - lo) / (hi - lo), 0.f, 1.f) * 1000);
}

static lv_obj_t* mkTile(int col) {
#ifdef REEF_PRO
  lv_obj_t* t = lv_obj_create(tv);               // Pro: a round 240 px dial, scaled into the grid
  lv_obj_remove_style_all(t);
  lv_obj_set_size(t, 240, 240);
  lv_obj_set_style_radius(t, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_clip_corner(t, true, 0);
  (void)col;
#else
  lv_obj_t* t = lv_tileview_add_tile(tv, col, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
#endif
  lv_obj_set_style_bg_color(t, C_BG_TOP, 0);
  lv_obj_set_style_bg_grad_color(t, C_BG_BOT, 0);
  lv_obj_set_style_bg_grad_dir(t, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
  lv_obj_clear_flag(t, LV_OBJ_FLAG_SCROLLABLE);
  return t;
}

// ---- widgets per page ---------------------------------------------------------
// overview
static Ring homeTicks, homeDash;
static lv_obj_t *homeTempL;
static lv_obj_t *homeDate, *homeTemp, *homePh, *homePhL, *homeSg, *homeSgL, *homeFoot;
// 270° gauge (probes, ATO, Mat, Power, Lights, Flow)
struct Gauge {
  Ring r; lv_meter_indicator_t *track, *band, *val, *needle;
  lv_obj_t *value, *line1, *line2, *gap;
  lv_color_t color;
};
static Gauge gTemp, gPh, gSal, gOrp, gAto, gMat, gPwr, gLed, gWave, gFeed;
static lv_obj_t* atoAvg;                          // ATO page: average top-up per day (above the TODAY line)
static lv_obj_t *matPast, *matAvg;                // ReefMat page: metres past the counter's 0, average fleece per day
static lv_meter_indicator_t* waveRev;            // flow ring: reverse share (red)
static lv_obj_t* waveArrow[3];                   // direction arrows on the flow ring
static lv_obj_t *waveTiming, *waveRow;
static const lv_color_t C_FWD = HEX(0x3DDC97), C_REV = HEX(0xFF5A5F);
// ATO water-level icon, right of the days: an open tank with the target level marked on both sides.
// The water is under, at or over the marks (below / desired / above); no water at all when the reservoir is empty.
static lv_obj_t* atoTank;
static const int TK_W = 54, TK_H = 48;
static lv_color_t* tkBuf = nullptr;
static constexpr size_t TK_BUF_N = LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(TK_W, TK_H) / sizeof(lv_color_t) + 1;
enum TankLevel { TK_BELOW, TK_DESIRED, TK_ABOVE, TK_EMPTY };
static bool inBox(float x, float y, float x0, float x1, float y1, float r) {       // round bottom corners, open at the top
  if (x < x0 || x > x1 || y > y1) return false;
  if (y < y1 - r) return true;
  float dx = x < x0 + r ? x0 + r - x : x > x1 - r ? x - (x1 - r) : 0, dy = y - (y1 - r);
  return dx * dx + dy * dy <= r * r;
}
static void drawTank(TankLevel lv, lv_color_t water) {
  const float X0 = 9, X1 = 45, Y0 = 1, Y1 = 47, MARK = 18;
  const float top = lv == TK_BELOW ? Y1 - 12 : lv == TK_ABOVE ? Y0 + 6 : MARK;
  const lv_color_t glass = lv == TK_EMPTY ? C_ALARM : C_SUB;
  for (int py = 0; py < TK_H; py++) for (int px = 0; px < TK_W; px++) {
    int g = 0, w = 0, m = 0;
    for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++) {
      float x = px + (sx + .5f) / 4, y = py + (sy + .5f) / 4;
      if (y >= Y0 && inBox(x, y, X0, X1, Y1, 6) && !inBox(x, y, X0 + 2.5f, X1 - 2.5f, Y1 - 2.5f, 3.5f)) g++;
      else if (lv != TK_EMPTY && inBox(x, y, X0 + 4, X1 - 4, Y1 - 4, 3) && y >= top + 1.3f * sinf((x - X0 - 4) / (X1 - X0 - 8) * 3 * PI)) w++;
      else if (fabsf(y - MARK) <= 1.25f && ((x >= 2 && x <= 7) || (x >= 47 && x <= 52))) m++;
    }
    int n = g + w + m;
    lv_color_t c = g >= w && g >= m ? glass : w >= m ? water : C_OK;
    lv_canvas_set_px_color(atoTank, px, py, c);
    lv_canvas_set_px_opa(atoTank, px, py, (lv_opa_t)(255 * n / 16));
  }
  lv_obj_invalidate(atoTank);
}
static lv_obj_t *pwOn1, *pwOn2;
static lv_obj_t *ledL2, *moonGlow, *moonA, *stars[6];
static const int MOON_D = 26;
static lv_color_t* moonBuf = nullptr;   // canvas buffer, in PSRAM (allocated when the page is built)
static constexpr size_t MOON_BUF_N = LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(MOON_D, MOON_D) / sizeof(lv_color_t) + 1;
// Draw the moon at illumination f (0..1); waxing = lit on the right. Curved terminator, 4x4 anti-aliasing.
static void drawMoon(float f, bool waning) {
  const lv_color_t LIT = HEX(0xEDE8D8), DARK = HEX(0x2A2F45);
  const float r = MOON_D / 2.f, k = 1.f - 2.f * constrain(f, 0.f, 1.f);
  for (int py = 0; py < MOON_D; py++) for (int px = 0; px < MOON_D; px++) {
    int disc = 0, lit = 0;
    for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++) {
      float x = px + (sx + .5f) / 4 - r, y = py + (sy + .5f) / 4 - r;
      if (x * x + y * y > r * r) continue;
      disc++;
      float xt = k * sqrtf(max(0.f, r * r - y * y));   // terminator
      if ((waning ? -x : x) > xt) lit++;
    }
    lv_color_t c = disc ? lv_color_mix(LIT, DARK, (uint8_t)(255 * lit / disc)) : DARK;
    lv_canvas_set_px_color(moonA, px, py, c);
    lv_canvas_set_px_opa(moonA, px, py, (lv_opa_t)(255 * disc / 16));
  }
  lv_obj_invalidate(moonA);
}
static lv_obj_t *cloudIcon, *cloudLbl;          // daytime: weather icon + program cloud level in the gap
// Day icon at the top of the lights page (where the moon sits at night): sun, the program's clouds while they
// are running, or the staggered sunrise / sunset. Drawn into a canvas from discs and capsules, 4x4 anti-aliased.
static lv_obj_t *dayA, *dayGlow;
static const int DAY_W = 52, DAY_H = 40;
static lv_color_t* dayBuf = nullptr;
static constexpr size_t DAY_BUF_N = LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(DAY_W, DAY_H) / sizeof(lv_color_t) + 1;
static const uint32_t C_RISE_HEX = 0xF6B24A, C_SET_HEX = 0xF2804A;
struct DayShp { uint8_t t; float a, b, c, d, r; uint32_t col; };   // t: 0 disc, 1 capsule a,b-c,d, 2 upper half disc, 3 ring (c = half width)
static DayShp dayShp[40]; static int dayN = 0;
static void dsDisc(float x, float y, float r, uint32_t c) { if (dayN < 40) dayShp[dayN++] = {0, x, y, 0, 0, r, c}; }
static void dsSeg(float x1, float y1, float x2, float y2, float r, uint32_t c) { if (dayN < 40) dayShp[dayN++] = {1, x1, y1, x2, y2, r, c}; }
static void dsHalf(float x, float y, float r, uint32_t c) { if (dayN < 40) dayShp[dayN++] = {2, x, y, 0, 0, r, c}; }
static void dsSun(float x, float y, float r, uint32_t c) {
  for (int i = 0; i < 8; i++) { float a = i * 45 * DEG_TO_RAD, sx = sinf(a), cy = cosf(a);
    dsSeg(x + (r + 3.5f) * sx, y - (r + 3.5f) * cy, x + (r + 7) * sx, y - (r + 7) * cy, 1.1f, c); }
  dsDisc(x, y, r, c);
}
static void dsCloud(float x, float y, float sc, uint32_t c) {
  dsDisc(x - 6 * sc, y + 1 * sc, 6 * sc, c); dsDisc(x + 1 * sc, y - 3 * sc, 8 * sc, c); dsDisc(x + 8 * sc, y + 1.5f * sc, 5.5f * sc, c);
  dsSeg(x - 9 * sc, y + 4 * sc, x + 10.5f * sc, y + 4 * sc, 3 * sc, c);
}
static void dsHorizon(float x, float y, bool up, uint32_t c) {
  for (int a = -60; a <= 60; a += 30) { float r = a * DEG_TO_RAD, sx = sinf(r), cy = cosf(r);
    dsSeg(x + 11.5f * sx, y + 4 - 11.5f * cy, x + 15 * sx, y + 4 - 15 * cy, 1.1f, c); }
  dsHalf(x, y + 4, 8, c);
  dsSeg(x - 16, y + 5, x + 16, y + 5, 1.1f, c);
  float ay = y + 12;
  if (up) { dsSeg(x - 4, ay + 3, x, ay - 1, 1.0f, c); dsSeg(x, ay - 1, x + 4, ay + 3, 1.0f, c); }
  else    { dsSeg(x - 4, ay - 1, x, ay + 3, 1.0f, c); dsSeg(x, ay + 3, x + 4, ay - 1, 1.0f, c); }
}
static bool dsCover(const DayShp& h, float x, float y) {
  if (h.t == 0) return (x - h.a) * (x - h.a) + (y - h.b) * (y - h.b) <= h.r * h.r;
  if (h.t == 2) return y <= h.b && (x - h.a) * (x - h.a) + (y - h.b) * (y - h.b) <= h.r * h.r;
  if (h.t == 3) { float d = sqrtf((x - h.a) * (x - h.a) + (y - h.b) * (y - h.b)); return fabsf(d - h.r) <= h.c; }   // ring
  float dx = h.c - h.a, dy = h.d - h.b, L2 = dx * dx + dy * dy;
  float t = L2 > 0 ? constrain(((x - h.a) * dx + (y - h.b) * dy) / L2, 0.f, 1.f) : 0;
  float ex = h.a + t * dx - x, ey = h.b + t * dy - y;
  return ex * ex + ey * ey <= h.r * h.r;
}
static void dsRender(lv_obj_t* cv, int W, int H);
// kind: 0 sun, 1 light clouds, 2 medium, 3 heavy, 4 staggered sunrise, 5 staggered sunset
static void drawDayIcon(int kind) {
  const float x = DAY_W / 2.f, y = DAY_H / 2.f; const uint32_t SUN = 0xF6C453;
  dayN = 0;
  switch (kind) {
    case 0: dsSun(x, y, 8, SUN); break;
    case 1: dsSun(x - 5, y - 5, 7, SUN); dsCloud(x + 3, y + 4, .9f, 0xE6E9EE); break;
    case 2: dsSun(x - 8, y - 7, 6, SUN); dsCloud(x - 3, y + 2, .85f, 0xC7CDD6); dsCloud(x + 7, y + 6, .75f, 0xE6E9EE); break;
    case 3: dsCloud(x - 4, y, 1.f, 0x8E97A4); dsCloud(x + 6, y + 6, .85f, 0xB4BCC7); break;
    case 4: dsHorizon(x, y - 4, true, C_RISE_HEX); break;
    default: dsHorizon(x, y - 4, false, C_SET_HEX); break;
  }
  dsRender(dayA, DAY_W, DAY_H);
}
// draw the shapes in dayShp into a canvas (w x h), 4x4 anti-aliased
static void dsRender(lv_obj_t* cv, int W, int H) {
  for (int py = 0; py < H; py++) for (int px = 0; px < W; px++) {
    uint32_t r = 0, g = 0, b = 0, n = 0;
    for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++) {
      float fx = px + (sx + .5f) / 4, fy = py + (sy + .5f) / 4;
      for (int k = dayN - 1; k >= 0; k--) if (dsCover(dayShp[k], fx, fy)) {
        uint32_t c = dayShp[k].col; r += c >> 16; g += (c >> 8) & 0xFF; b += c & 0xFF; n++; break;
      }
    }
    lv_color_t c = n ? lv_color_make(r / n, g / n, b / n) : lv_color_black();
    lv_canvas_set_px_color(cv, px, py, c);
    lv_canvas_set_px_opa(cv, px, py, (lv_opa_t)(255 * n / 16));
  }
  lv_obj_invalidate(cv);
}
// Feeder icon (hopper over a drum, food falling) in one colour, for the Feeder page
static lv_obj_t *fdA, *fdGlow;
static const int FD_W = 40, FD_H = 40;
static lv_color_t* fdBuf = nullptr;
static constexpr size_t FD_BUF_N = LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(FD_W, FD_H) / sizeof(lv_color_t) + 1;
static void drawFeederIcon(uint32_t col) {
  const float x = FD_W / 2.f, y = FD_H / 2.f - 4;
  dayN = 0;
  dsSeg(x - 9, y - 9, x + 9, y - 9, 1.1f, col); dsSeg(x - 9, y + 3, x + 9, y + 3, 1.1f, col);   // hopper
  dsSeg(x - 9, y - 9, x - 9, y + 3, 1.1f, col); dsSeg(x + 9, y - 9, x + 9, y + 3, 1.1f, col);
  dsSeg(x - 5, y - 4, x + 5, y - 4, 1.1f, col);                                                  // food line
  if (dayN < 40) dayShp[dayN++] = {3, x, y + 8, 1.2f, 0, 4.f, col};                              // drum (ring)
  dsDisc(x - 3, y + 15, 1.2f, col); dsDisc(x, y + 17.5f, 1.2f, col); dsDisc(x + 3, y + 15, 1.2f, col);   // food
  dsRender(fdA, FD_W, FD_H);
}
static const lv_color_t C_MOONP = HEX(0xA98BFF); // moonlight accent (purple)

// Ring colour from LED colour temperature: warm white 10k -> ice blue -> sky -> royal blue 20k -> blue-violet 23k
static lv_color_t kelvinColor(int k) {
  static const int K[6] = {10000, 12500, 15000, 17500, 20000, 23000};
  static const uint8_t C[6][3] = {{0xF3,0xEF,0xE6},{0xD3,0xE4,0xFF},{0x9C,0xC2,0xFF},{0x6C,0x97,0xFF},{0x4A,0x62,0xFF},{0x5B,0x3C,0xF0}};
  if (k <= K[0]) return lv_color_make(C[0][0], C[0][1], C[0][2]);
  for (int i = 0; i < 5; i++) if (k <= K[i + 1]) {
    float t = (float)(k - K[i]) / (K[i + 1] - K[i]);
    auto m = [&](int j) { return (uint8_t)lroundf(C[i][j] + (C[i + 1][j] - C[i][j]) * t); };
    return lv_color_make(m(0), m(1), m(2));
  }
  return lv_color_make(C[5][0], C[5][1], C[5][2]);
}
int uiPreviewMat = 0; uint32_t uiPreviewMatUntil = 0;   // /api/preview-mat?s=1..4: ReefMat dial states, for a minute
int uiPreviewAto = 0; uint32_t uiPreviewAtoUntil = 0;   // /api/preview-ato?s=1..5: ReefATO+ dial states, for a minute
bool uiPreviewMoonlight = false;              // /api/preview-moonlight?on=1 shows the night look by day
// dose
// Dosing pages: [0] = ReefDose, [1] = optional second ReefDose
static Ring doseRing[2];
static lv_meter_indicator_t* doseArc[2][4];
static lv_meter_indicator_t* doseTrk[2][4];       // grey track under each quarter
// Which quarter of the ring each head uses (quarters clockwise from twelve o'clock: 0 top right, 1 bottom right,
// 2 bottom left, 3 top left): head 1 top left, head 2 top right, head 3 bottom left, head 4 bottom right.
static const int DOSE_QUARTER[4] = {3, 0, 2, 1};
static lv_obj_t *doseName[2][4], *doseBar[2][4], *doseMl[2][4], *doseDays[2][4], *doseFoot[2];
// Neutral colours for non-Red-Sea supplements when "Red Sea colours" is on (none look like a Part 1-4 bottle)
static const lv_color_t C_DOSE_NEUTRAL[4] = {HEX(0xFF9F43), HEX(0xFACC15), HEX(0xA78BFA), HEX(0x94A3B8)};
// pumps
static Ring runRing; static lv_meter_indicator_t *runArc[2];
static lv_obj_t *runVal[2], *runLbl[2], *runLine, *runFoot;
// system
static Ring sysRing; static lv_meter_indicator_t* sysSeg[12];
static lv_obj_t *sysCount, *sysL1, *sysL2, *sysL3, *sysL4, *sysVer;
static lv_obj_t* sysRt = nullptr;                 // Pro: routine countdowns (replace the device count while a routine runs)
static lv_obj_t *sysRtTitle, *sysRtName[3], *sysRtTime[3], *sysRtMore;

static void mkGauge(Gauge& g, int page, lv_color_t c, const char* title, bool ticks, bool band, int width,
                    const lv_font_t* valueFont = &font_bc72, int valueY = 112) {
  lv_obj_t* t = tiles[page];
  g.color = c;
  g.r = mkRing(t, 270, 135, ticks ? 9 : 0);
  int rmod = -12 + width / 2 + 2;              // keep ring centre ~r100
  g.track  = addArc(g.r, width, C_TRACK, rmod, 0, 1000);
  g.band   = band ? addArc(g.r, width, tint(c), rmod, 0, 0) : nullptr;
  g.val    = addArc(g.r, width, c, rmod, 0, 0);
  g.needle = ticks ? addArc(g.r, width + 10, C_TEXT, rmod + 5, 0, 0) : nullptr;
  mkTitle(page, c, 64, title);
  g.value = mkLbl(t, valueFont, C_TEXT, valueY, "--");
  g.line1 = mkLbl(t, &font_bc17, C_SUB, 155, "");
  g.line2 = mkLbl(t, &font_inter10, C_LBL, 175, "");
  g.gap   = mkLbl(t, &font_inter10, C_LBL, 213, "");
}
static void gaugeValue(Gauge& g, int f1000, lv_color_t c) {
  arcSet(g.r, g.val, 0, f1000, c);
  if (g.needle) arcSet(g.r, g.needle, f1000 - 4, f1000 + 4, C_TEXT);
}

// Small dark triangle sitting on the ring, rotated to point along it
static constexpr size_t ARROW_BUF_N = LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(12, 12) / sizeof(lv_color_t) + 1;
static lv_color_t* arrowBuf[3] = {nullptr, nullptr, nullptr};   // canvas buffers, in PSRAM
static lv_obj_t* mkArrow(lv_obj_t* parent, int i) {
  lv_obj_t* c = lv_canvas_create(parent);
  if (!arrowBuf[i]) arrowBuf[i] = (lv_color_t*)psAlloc(ARROW_BUF_N * sizeof(lv_color_t));
  lv_canvas_set_buffer(c, arrowBuf[i], 12, 12, LV_IMG_CF_TRUE_COLOR_ALPHA);
  lv_canvas_fill_bg(c, HEX(0x121418), LV_OPA_TRANSP);
  lv_draw_rect_dsc_t d; lv_draw_rect_dsc_init(&d);
  d.bg_color = HEX(0x121418); d.bg_opa = LV_OPA_COVER;
  lv_point_t pts[3] = {{2, 1}, {11, 6}, {2, 11}};
  lv_canvas_draw_polygon(c, pts, 3, &d);
  lv_img_set_pivot(c, 6, 6);
  lv_obj_add_flag(c, LV_OBJ_FLAG_HIDDEN);
  return c;
}
// angle a in degrees: 0 = top, clockwise; ring centre line r = 103 (measured)
static void placeArrow(lv_obj_t* c, float a, bool clockwise) {
  float ra = a * DEG_TO_RAD;
  lv_obj_align(c, LV_ALIGN_CENTER, (int)lroundf(103 * sinf(ra)), (int)lroundf(-103 * cosf(ra)));
  lv_img_set_angle(c, (int16_t)(((int)lroundf(clockwise ? a : a + 180) % 360 + 360) % 360 * 10));
  lv_obj_clear_flag(c, LV_OBJ_FLAG_HIDDEN);
}

// Hold a probe page for ~1 s to record "calibrated today" for that probe
static void onProbeLongPress(lv_event_t* e) {
  const char* type = (const char*)lv_event_get_user_data(e);
  time_t now = time(nullptr);
  if (now < 1700000000) return;
  settingsMarkCalibrated(type, (uint32_t)now);
  Serial.printf("[cal] %s marked calibrated by long-press\n", type);
}

// Pages the owner has ticked on the settings page (Home and System always shown)
static bool pageEnabled(int p) {
  if (p == P_FEED && !g_settings.ipFeeder.length()) return false;      // no feeder set up: no Feeder page
  return p == P_HOME || p == P_SYS || ((g_settings.pagesMask >> p) & 1);
}
static uint16_t s_pagesApplied = 0;
// Lay the enabled pages out side by side (so swiping skips the others) and re-space the dots
static void applyPages() {
  uint16_t m = (g_settings.pagesMask & 0x7FFF) | (g_settings.ipFeeder.length() ? 0x8000 : 0);   // + feeder set up or not
  if (m == s_pagesApplied) return;
  s_pagesApplied = m;
#ifdef REEF_PRO
  uint32_t en = 0;                               // Pro: every ticked page except Overview (the header does that job)
  for (int p = 1; p < P_COUNT; p++) if (pageEnabled(p)) en |= 1u << p;
  proLayout(tiles, P_COUNT, en);
  return;
#endif
  int cur = -1;
  { lv_obj_t* act = lv_tileview_get_tile_act(tv); for (int i = 0; i < P_COUNT; i++) if (tiles[i] == act) cur = i; }
  lv_obj_update_layout(tv);
  lv_coord_t w = lv_obj_get_content_width(tv);
  int n = 0; for (int p = 0; p < P_COUNT; p++) if (pageEnabled(p)) n++;
  int k = 0;
  for (int p = 0; p < P_COUNT; p++) {
    if (pageEnabled(p)) {
      lv_obj_clear_flag(tiles[p], LV_OBJ_FLAG_HIDDEN);
      lv_obj_set_pos(tiles[p], k * w, 0);
      lv_obj_clear_flag(dots[p], LV_OBJ_FLAG_HIDDEN);
      lv_obj_align(dots[p], LV_ALIGN_CENTER, (k * 2 - (n - 1)) * 7 / 2, 228 - 120);
      k++;
    } else {
      lv_obj_add_flag(tiles[p], LV_OBJ_FLAG_HIDDEN);
      lv_obj_set_pos(tiles[p], (P_COUNT + 2) * w, 0);   // parked out of reach
      lv_obj_add_flag(dots[p], LV_OBJ_FLAG_HIDDEN);
    }
  }
  lv_obj_set_tile(tv, tiles[cur >= 0 && pageEnabled(cur) ? cur : P_HOME], LV_ANIM_OFF);
}

static void onTileChanged(lv_event_t*) {
#ifdef REEF_PRO
  return;
#endif
  lv_obj_t* act = lv_tileview_get_tile_act(tv);
  for (int i = 0; i < P_COUNT; i++) lv_obj_set_style_bg_color(dots[i], tiles[i] == act ? C_TEXT : C_TICK, 0);
}

static lv_obj_t* mkCircle(lv_obj_t* p, int d, lv_color_t c, int x, int y) {
  lv_obj_t* o = lv_obj_create(p);
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, d, d);
  lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(o, c, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_align(o, LV_ALIGN_CENTER, x, y - 120);
  return o;
}

// ---- small weather icon (24x18 box, centre 11,9) ---------------------------------------
static void icDisc(lv_obj_t* p, float cx, float cy, float d, lv_color_t c) {
  lv_obj_t* o = lv_obj_create(p); lv_obj_remove_style_all(o);
  int di = max(1, (int)lroundf(d)); lv_obj_set_size(o, di, di);
  lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(o, c, 0); lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_pos(o, (int)lroundf(11 + cx - di / 2.f), (int)lroundf(9 + cy - di / 2.f));
}
static void icSun(lv_obj_t* p, float x, float y, float r) {
  const lv_color_t SUN = HEX(0xF6C453);
  icDisc(p, x, y, r * 2, SUN);
  for (int a = 0; a < 360; a += 45) {
    float rr = r + 3.2f, ra = a * DEG_TO_RAD;
    icDisc(p, x + rr * sinf(ra), y - rr * cosf(ra), 1.8f, SUN);
  }
}
static void icCloud(lv_obj_t* p, float x, float y, float sc, lv_color_t c) {
  icDisc(p, x - 5 * sc, y + 1 * sc, 10 * sc, c);
  icDisc(p, x + 1 * sc, y - 3 * sc, 14 * sc, c);
  icDisc(p, x + 7 * sc, y + 1 * sc, 10 * sc, c);
  lv_obj_t* o = lv_obj_create(p); lv_obj_remove_style_all(o);
  lv_obj_set_size(o, (int)lroundf(22 * sc), max(2, (int)lroundf(5 * sc)));
  lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(o, c, 0); lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_pos(o, (int)lroundf(11 + x - 10 * sc), (int)lroundf(9 + y + 1 * sc));
}
// kind: 0 none (sun), 1 light, 2 medium, 3 heavy
static void drawCloudIcon(lv_obj_t* box, int kind) {
  lv_obj_clean(box);
  switch (kind) {
    case 0: icSun(box, 0, 0, 5); break;
    case 1: icSun(box, -3, -3, 4.5f); icCloud(box, 3, 2, .75f, HEX(0xE6E9EE)); break;
    case 2: icSun(box, -6, -4, 4); icCloud(box, -2, 1, .8f, HEX(0xC7CDD6)); icCloud(box, 6, 3, .7f, HEX(0xE6E9EE)); break;
    default: icCloud(box, -3, 0, .85f, HEX(0x8E97A4)); icCloud(box, 5, 3, .75f, HEX(0xB4BCC7)); break;
  }
}

// Heating / cooling icons for the temperature dial: drawn into small canvases, 4x4 anti-aliased.
static constexpr int HC_W = 16, HC_H = 18;
static constexpr size_t HC_BUF_N = LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(HC_W, HC_H) / sizeof(lv_color_t) + 1;
static lv_color_t *flameBuf = nullptr, *snowBuf = nullptr;
static float segDist(float px, float py, float ax, float ay, float bx, float by) {
  float dx = bx - ax, dy = by - ay, t = ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy);
  t = t < 0 ? 0 : t > 1 ? 1 : t; float qx = ax + t * dx - px, qy = ay + t * dy - py; return sqrtf(qx * qx + qy * qy);
}
// flame: a teardrop (round base, pointed tip) with a lighter inner core
static bool inDrop(float x, float y, float cx, float cy, float r, float tipY) {
  if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r) return true;
  if (y < tipY || y > cy) return false;
  float f = (y - tipY) / (cy - tipY);                 // 0 at the tip, 1 at the circle's centre line
  float half = r * powf(f, 0.75f);
  return fabsf(x - (cx + (1 - f) * 1.2f)) <= half;     // tip leans slightly right
}
static void drawHeatIcon(lv_obj_t* cv, bool flame) {
  for (int py = 0; py < HC_H; py++) for (int px = 0; px < HC_W; px++) {
    int outer = 0, inner = 0;
    for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++) {
      float x = px + (sx + .5f) / 4, y = py + (sy + .5f) / 4;
      if (flame) {
        if (inDrop(x, y, 8, 12.2f, 5.6f, 0.6f)) outer++;
        if (inDrop(x, y, 8.3f, 14.0f, 2.9f, 7.5f)) inner++;
      } else {
        float cx = 8, cy = 9, R = 7.6f; bool on = false;
        for (int k = 0; k < 3 && !on; k++) {          // three arms through the centre, each with a small V at both ends
          float a = k * 1.0472f + 1.5708f, ux = cosf(a), uy = sinf(a);
          if (segDist(x, y, cx - ux * R, cy - uy * R, cx + ux * R, cy + uy * R) < 0.85f) on = true;
          for (int e = -1; e <= 1 && !on; e += 2) {
            float bx = cx + e * ux * R * 0.6f, by = cy + e * uy * R * 0.6f;
            for (int sgn = -1; sgn <= 1; sgn += 2) {
              float va = a + (e > 0 ? 0 : 3.1416f) + sgn * 0.75f;
              if (segDist(x, y, bx, by, bx + cosf(va) * 3.0f, by + sinf(va) * 3.0f) < 0.75f) on = true;
            }
          }
        }
        if (on) outer++;
      }
    }
    lv_color_t c = flame ? (inner > 8 ? HEX(0xFFD34D) : HEX(0xFF6A2B)) : HEX(0x7FD3FF);
    lv_canvas_set_px_color(cv, px, py, c);
    lv_canvas_set_px_opa(cv, px, py, (lv_opa_t)(255 * outer / 16));
  }
  lv_obj_invalidate(cv);
}
static lv_obj_t *heatIcon, *coolIcon, *heatLbl;      // temperature dial: heater / cooling running

// ---------------------------------------------------------------- build ----
// ---- Reset menu: hold the System page for 10 s -------------------------------------
// 1 menu, 2 confirm password reset, 3 confirm factory reset, 4 password done, 5 erasing
static lv_obj_t *rsPanel, *rsArc, *rsTitle, *rsBig, *rsSub, *rsSub2, *rsHold, *rsHint, *rsBtn[3];
static int rsMode = 0;
static uint32_t rsOpenedMs = 0, rsPressMs = 0, sysPressMs = 0;
static bool rsHolding = false;

static void rsClose() { rsMode = 0; rsHolding = false; lv_obj_add_flag(rsPanel, LV_OBJ_FLAG_HIDDEN); }
static void rsPlace(lv_obj_t* o, int y) { lv_obj_align(o, LV_ALIGN_CENTER, 0, y - 120); }
static void rsShow(int mode) {
  rsMode = mode; rsOpenedMs = millis(); rsHolding = false;
  lv_obj_clear_flag(rsPanel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(rsPanel);
  bool menu = mode == 1;
  for (lv_obj_t* b : rsBtn) show(b, menu);
  show(rsBig, !menu); show(rsSub, !menu); show(rsSub2, mode == 3);
  show(rsHold, mode == 2 || mode == 3); show(rsHint, mode >= 2 && mode <= 4);
  lv_color_t ac = mode == 3 || mode == 5 ? C_ALARM : mode == 4 ? C_SETUP : C_WARN;
  lv_arc_set_value(rsArc, mode == 4 ? 1000 : 0);
  lv_obj_set_style_arc_color(rsArc, ac, LV_PART_INDICATOR);
  switch (mode) {
    case 1: setTxt(rsTitle, "RESET"); setCol(rsTitle, C_SETUP); rsPlace(rsTitle, 52); break;
    case 2:
      setTxt(rsTitle, "RESET PASSWORD"); setCol(rsTitle, C_WARN); rsPlace(rsTitle, 62);
      setTxt(rsBig, "Back to " OTA_PASSWORD "?"); rsPlace(rsBig, 104);
      setTxt(rsSub, "Settings are kept"); rsPlace(rsSub, 136);
      setTxt(rsHold, "HOLD 3 S TO CONFIRM"); setCol(rsHold, C_WARN); rsPlace(rsHold, 170);
      setTxt(rsHint, "LET GO TO CANCEL"); rsPlace(rsHint, 200); break;
    case 3:
      setTxt(rsTitle, "FACTORY RESET"); setCol(rsTitle, C_ALARM); rsPlace(rsTitle, 62);
      setTxt(rsBig, "Erase everything?"); rsPlace(rsBig, 100);
      setTxt(rsSub, "Wi-Fi, devices, settings,"); rsPlace(rsSub, 130);
      setTxt(rsSub2, "calibration and averages"); rsPlace(rsSub2, 148);
      setTxt(rsHold, "HOLD 5 S TO CONFIRM"); setCol(rsHold, C_ALARM); rsPlace(rsHold, 178);
      setTxt(rsHint, "LET GO TO CANCEL"); rsPlace(rsHint, 200); break;
    case 4:
      setTxt(rsTitle, "DONE"); setCol(rsTitle, C_SETUP); rsPlace(rsTitle, 70);
      setTxt(rsBig, "Password reset"); rsPlace(rsBig, 110);
      setTxt(rsSub, "now: " OTA_PASSWORD); rsPlace(rsSub, 142);
      setTxt(rsHint, "BACK TO HOME IN 5 S"); rsPlace(rsHint, 184); break;
    case 5:
      setTxt(rsTitle, "FACTORY RESET"); setCol(rsTitle, C_ALARM); rsPlace(rsTitle, 70);
      setTxt(rsBig, "Erasing..."); rsPlace(rsBig, 110);
      setTxt(rsSub, "restarting into setup"); rsPlace(rsSub, 142); break;
  }
}
#ifndef REEF_PRO
static void evShow(); static void evTick(); static void grTickL();
#endif
static void rsTick(lv_timer_t*) {
#ifndef REEF_PRO
  evTick(); grTickL();
#endif
  if (!rsMode) return;
  uint32_t now = millis();
  if (rsMode == 2 || rsMode == 3) {
    if (rsHolding) {
      uint32_t need = rsMode == 2 ? 3000 : 5000, el = now - rsPressMs;
      lv_arc_set_value(rsArc, (int)min<uint32_t>(1000, el * 1000 / need));
      if (el >= need) {
        if (rsMode == 2) {
          settingsResetOtaPassword(); ArduinoOTA.setPassword(OTA_PASSWORD);
          Serial.println("[reset] update password reset to default");
          rsShow(4);
        } else {
          rsShow(5); lv_refr_now(nullptr);
          Serial.println("[reset] factory reset");
          settingsFactoryReset();                    // restarts
        }
      }
    } else if (now - rsOpenedMs > 15000) rsClose();
  } else if (rsMode == 1 && now - rsOpenedMs > 15000) rsClose();
  else if (rsMode == 4 && now - rsOpenedMs > 5000) { rsClose(); uiShowPage(P_HOME); }
}
static void rsPanelEvent(lv_event_t* e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (rsMode != 2 && rsMode != 3) return;
  if (c == LV_EVENT_PRESSED) { rsHolding = true; rsPressMs = millis(); }
  else if ((c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) && rsHolding) rsClose();   // let go = cancel
}
static void rsBtnEvent(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i == 0) rsShow(2); else if (i == 1) rsShow(3); else rsClose();
}
static void sysHoldEvent(lv_event_t* e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_PRESSED) sysPressMs = millis();
#ifndef REEF_PRO
  else if (c == LV_EVENT_SHORT_CLICKED) { sysPressMs = 0; if (!rsMode) evShow(); }   // tap = event log
#endif
  else if (c == LV_EVENT_PRESSING) {
    if (sysPressMs && !rsMode && millis() - sysPressMs >= 10000) { sysPressMs = 0; rsShow(1); }
  } else sysPressMs = 0;                             // released / lost
}

// ---- event log on the round screen (Lite): tap the System page; tap again (or wait a minute) to close ----
#ifndef REEF_PRO
static lv_obj_t *evPanel = nullptr, *evList = nullptr;
static uint32_t evOpenedMs = 0;
static void evClose() { if (evPanel) lv_obj_add_flag(evPanel, LV_OBJ_FLAG_HIDDEN); evOpenedMs = 0; }
static void evFill() {
  lv_obj_clean(evList);
  std::vector<EvEntry> v = evRecent(25);
  if (v.empty()) { lv_obj_t* l = lv_label_create(evList); lv_obj_set_style_text_font(l, &font_bc17, 0);
    lv_obj_set_style_text_color(l, C_LBL, 0); lv_label_set_text(l, "Nothing logged yet"); return; }
  for (const EvEntry& e : v) {
    lv_obj_t* w = lv_label_create(evList);
    lv_obj_set_width(w, 176);
    lv_obj_set_style_text_font(w, &font_inter10, 0);
    lv_obj_set_style_text_letter_space(w, 1, 0);
    lv_obj_set_style_text_color(w, C_LBL, 0);
    lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_CENTER, 0);
    String top = evTimeText(e.t); if (e.dev.length()) top += "  " + e.dev; top.toUpperCase();
    lv_label_set_text(w, top.c_str());
    lv_obj_t* t = lv_label_create(evList);
    lv_obj_set_width(t, 176);
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(t, &font_bc17, 0);
    bool alarm = e.type == EV_ALERT && e.text.startsWith("ALARM"), warn = e.type == EV_ALERT || e.text.indexOf("switched off") >= 0;
    lv_obj_set_style_text_color(t, alarm ? C_ALARM : warn ? C_WARN : e.type == EV_CLEAR ? C_OK : C_TEXT, 0);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    String txt = e.text; if (e.count > 1) txt += " (x" + String(e.count) + ")";
    lv_label_set_text(t, txt.c_str());
    lv_obj_set_style_pad_bottom(t, 8, 0);
  }
}
static void evPanelEvent(lv_event_t* e) { if (lv_event_get_code(e) == LV_EVENT_SHORT_CLICKED) evClose(); }
static void evShow() {
  if (!evPanel) {
    evPanel = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(evPanel);
    lv_obj_set_size(evPanel, 240, 240); lv_obj_center(evPanel);
    lv_obj_set_style_radius(evPanel, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(evPanel, C_BG_TOP, 0); lv_obj_set_style_bg_grad_color(evPanel, C_BG_BOT, 0);
    lv_obj_set_style_bg_grad_dir(evPanel, LV_GRAD_DIR_VER, 0); lv_obj_set_style_bg_opa(evPanel, LV_OPA_COVER, 0);
    lv_obj_clear_flag(evPanel, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(evPanel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(evPanel, evPanelEvent, LV_EVENT_ALL, nullptr);
    mkLbl(evPanel, &font_inter10, C_SETUP, 30, "EVENT LOG");
    evList = lv_obj_create(evPanel);
    lv_obj_remove_style_all(evList);
    lv_obj_set_size(evList, 190, 172); lv_obj_align(evList, LV_ALIGN_CENTER, 0, 10);
    lv_obj_set_flex_flow(evList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(evList, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_top(evList, 6, 0); lv_obj_set_style_pad_bottom(evList, 40, 0);
    lv_obj_set_scroll_dir(evList, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(evList, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(evList, LV_OBJ_FLAG_EVENT_BUBBLE);             // a tap on the list closes too
    lv_obj_add_event_cb(evList, evPanelEvent, LV_EVENT_ALL, nullptr);
  }
  evFill();
  lv_obj_scroll_to_y(evList, 0, LV_ANIM_OFF);
  lv_obj_clear_flag(evPanel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(evPanel);
  evOpenedMs = millis();
}
static void evTick() { if (evOpenedMs && millis() - displayLastTouchMs() > 60000) evClose(); }
#endif

// ---- trend graph on the round screen (Lite): tap a probe or the Power page -> 24 h, tap -> 7 days, tap -> close
#ifndef REEF_PRO
static lv_obj_t *grPanel = nullptr, *grTitle, *grChartL, *grHi, *grLo, *grSub, *grRng;
static lv_chart_series_t* grSerL = nullptr;
static int grMet = -1, grStep = 0;                    // grStep 0 = closed, 1 = 24 h, 2 = 7 days
static uint32_t grOpenedMs = 0;
static void grCloseL() { if (grPanel) lv_obj_add_flag(grPanel, LV_OBJ_FLAG_HIDDEN); grStep = 0; }
static void grDrawL() {
  int rangeH = grStep == 1 ? 24 : 168;
  HistSeries hs = histSeries((HistMetric)grMet, rangeH, 96);
  int dp = histDecimals((HistMetric)grMet);
  float lo = INFINITY, hi = -INFINITY; double sum = 0; int cnt = 0;
  for (float v : hs.v) if (!isnan(v)) { lo = min(lo, v); hi = max(hi, v); sum += v; cnt++; }
  String t = histName((HistMetric)grMet); t.toUpperCase();
  setTxt(grTitle, t);
  setTxt(grRng, grStep == 1 ? "LAST 24 HOURS" : "LAST 7 DAYS");
  if (!cnt) { setTxt(grHi, ""); setTxt(grLo, ""); setTxt(grSub, "no readings yet"); lv_chart_set_all_value(grChartL, grSerL, LV_CHART_POINT_NONE); return; }
  float pad = max((hi - lo) * 0.1f, 2 * powf(10, -dp)), k = powf(10, dp + 1);
  lv_chart_set_point_count(grChartL, hs.v.size());
  lv_chart_set_range(grChartL, LV_CHART_AXIS_PRIMARY_Y, (lv_coord_t)floorf((lo - pad) * k), (lv_coord_t)ceilf((hi + pad) * k));
  for (size_t i = 0; i < hs.v.size(); i++) grSerL->y_points[i] = isnan(hs.v[i]) ? LV_CHART_POINT_NONE : (lv_coord_t)lroundf(hs.v[i] * k);
  lv_chart_refresh(grChartL);
  setTxt(grHi, "max " + String(hi, dp)); setTxt(grLo, "min " + String(lo, dp));
  setTxt(grSub, "avg " + String(sum / cnt, dp) + " " + histUnit((HistMetric)grMet));
}
static void grPanelEvent(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED) return;
  if (grStep == 1) { grStep = 2; grDrawL(); grOpenedMs = millis(); } else grCloseL();
}
static void grShowL(int metric, lv_color_t col) {
  if (!grPanel) {
    grPanel = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(grPanel);
    lv_obj_set_size(grPanel, 240, 240); lv_obj_center(grPanel);
    lv_obj_set_style_radius(grPanel, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(grPanel, C_BG_TOP, 0); lv_obj_set_style_bg_grad_color(grPanel, C_BG_BOT, 0);
    lv_obj_set_style_bg_grad_dir(grPanel, LV_GRAD_DIR_VER, 0); lv_obj_set_style_bg_opa(grPanel, LV_OPA_COVER, 0);
    lv_obj_clear_flag(grPanel, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(grPanel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(grPanel, grPanelEvent, LV_EVENT_ALL, nullptr);
    grTitle = mkLbl(grPanel, &font_inter10, C_SETUP, 34, "");
    grRng = mkLbl(grPanel, &font_inter10, C_LBL, 50, "");
    grHi = mkLbl(grPanel, &font_inter10, C_LBL, 70, "");
    grChartL = lv_chart_create(grPanel);
    lv_obj_set_size(grChartL, 184, 96); lv_obj_align(grChartL, LV_ALIGN_CENTER, 0, 6);
    lv_obj_set_style_bg_opa(grChartL, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(grChartL, 0, 0);
    lv_obj_set_style_pad_all(grChartL, 0, 0);
    lv_obj_set_style_line_color(grChartL, HEX(0x2A2D33), LV_PART_MAIN);
    lv_obj_set_style_line_width(grChartL, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(grChartL, 0, LV_PART_INDICATOR);
    lv_chart_set_div_line_count(grChartL, 3, 0);
    lv_obj_clear_flag(grChartL, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(grChartL, LV_OBJ_FLAG_EVENT_BUBBLE);
    grSerL = lv_chart_add_series(grChartL, C_SETUP, LV_CHART_AXIS_PRIMARY_Y);
    grLo = mkLbl(grPanel, &font_inter10, C_LBL, 166, "");
    grSub = mkLbl(grPanel, &font_bc17, C_TEXT, 186, "");
  }
  grMet = metric; grStep = 1;
  lv_chart_set_series_color(grChartL, grSerL, col);
  grDrawL();
  lv_obj_clear_flag(grPanel, LV_OBJ_FLAG_HIDDEN); lv_obj_move_foreground(grPanel);
  grOpenedMs = millis();
}
static void grTickL() { if (grStep && millis() - displayLastTouchMs() > 60000) grCloseL(); }
static void onPageTap(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED || rsMode) return;
  int p = (int)(intptr_t)lv_event_get_user_data(e);
  int m = p == P_TEMP ? HM_TEMP : p == P_PH ? HM_PH : p == P_SAL ? HM_SAL : p == P_ORP ? HM_ORP : HM_POWER;
  lv_color_t c = p == P_TEMP ? HEX(0xFF7A59) : p == P_PH ? HEX(0x9B8CFF) : p == P_SAL ? HEX(0x3FC1E8) : p == P_ORP ? HEX(0xB6E35A) : C_PWR;
  grShowL(m, c);
}
#endif
static void rsBuild(lv_obj_t* top) {
  rsPanel = lv_obj_create(top);
  lv_obj_remove_style_all(rsPanel);
  lv_obj_set_size(rsPanel, 240, 240); lv_obj_center(rsPanel);
  lv_obj_set_style_radius(rsPanel, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(rsPanel, C_BG_TOP, 0); lv_obj_set_style_bg_grad_color(rsPanel, C_BG_BOT, 0);
  lv_obj_set_style_bg_grad_dir(rsPanel, LV_GRAD_DIR_VER, 0); lv_obj_set_style_bg_opa(rsPanel, LV_OPA_COVER, 0);
  lv_obj_clear_flag(rsPanel, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(rsPanel, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(rsPanel, rsPanelEvent, LV_EVENT_ALL, nullptr);
  rsArc = lv_arc_create(rsPanel);
  lv_obj_set_size(rsArc, 218, 218); lv_obj_center(rsArc);
  lv_arc_set_rotation(rsArc, 135); lv_arc_set_bg_angles(rsArc, 0, 270);
  lv_arc_set_range(rsArc, 0, 1000); lv_arc_set_value(rsArc, 0);
  lv_obj_remove_style(rsArc, nullptr, LV_PART_KNOB);
  lv_obj_clear_flag(rsArc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(rsArc, 10, LV_PART_MAIN); lv_obj_set_style_arc_width(rsArc, 10, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(rsArc, C_TRACK, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(rsArc, true, LV_PART_INDICATOR);
  rsTitle = mkLbl(rsPanel, &font_inter10, C_SETUP, 52, "RESET");
  rsBig   = mkLbl(rsPanel, &font_bc24, C_TEXT, 104, "");
  rsSub   = mkLbl(rsPanel, &font_bc17, C_SUB, 136, "");
  rsSub2  = mkLbl(rsPanel, &font_bc17, C_SUB, 148, "");
  rsHold  = mkLbl(rsPanel, &font_inter10, C_WARN, 170, "");
  rsHint  = mkLbl(rsPanel, &font_inter10, C_LBL, 200, "");
  const char* bt[3] = {"RESET PASSWORD", "FACTORY RESET", "CANCEL"};
  const lv_color_t bc[3] = {C_WARN, C_ALARM, C_LBL};
  const int by[3] = {92, 136, 180};
  for (int i = 0; i < 3; i++) {
    lv_obj_t* b = lv_btn_create(rsPanel);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, 150, 34); lv_obj_align(b, LV_ALIGN_CENTER, 0, by[i] - 120);
    lv_obj_set_style_radius(b, 17, 0);
    lv_obj_set_style_border_width(b, 2, 0); lv_obj_set_style_border_color(b, bc[i], 0);
    lv_obj_set_style_bg_color(b, bc[i], LV_STATE_PRESSED); lv_obj_set_style_bg_opa(b, LV_OPA_30, LV_STATE_PRESSED);
    lv_obj_t* l = lv_label_create(b);
    lv_obj_set_style_text_font(l, &font_inter10, 0); lv_obj_set_style_text_color(l, bc[i], 0);
    lv_obj_set_style_text_letter_space(l, 1, 0);
    lv_label_set_text(l, bt[i]); lv_obj_center(l);
    lv_obj_add_event_cb(b, rsBtnEvent, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    rsBtn[i] = b;
  }
  lv_obj_add_flag(rsPanel, LV_OBJ_FLAG_HIDDEN);
  lv_timer_create(rsTick, 50, nullptr);
}

void uiInit() {
  lv_obj_t* scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, C_BG_BOT, 0);

#ifdef REEF_PRO
  tv = proShellInit(scr);
  for (int i = 0; i < P_COUNT; i++) { tiles[i] = mkTile(i); proAttachTap(tiles[i], i); }
#else
  tv = lv_tileview_create(scr);
  lv_obj_set_style_bg_color(tv, C_BG_BOT, 0);
  lv_obj_set_scrollbar_mode(tv, LV_SCROLLBAR_MODE_OFF);
  lv_obj_add_event_cb(tv, onTileChanged, LV_EVENT_VALUE_CHANGED, nullptr);
  for (int i = 0; i < P_COUNT; i++) tiles[i] = mkTile(i);
#endif

  // 1 Overview: hour ticks + dotted status ring, date, big temp, pH | SG, ORP/alert
  lv_obj_t* t = tiles[P_HOME];
  homeTicks = mkRing(t, 360, 270, 13);       // 13 = 12 positions (first and last overlap on a full circle)
  homeDash  = mkRing(t, 360, 270, 91);
  lv_meter_set_scale_ticks(homeDash.m, homeDash.sc, 91, 2, 2, C_OK);
  lv_obj_set_style_pad_all(homeDash.m, 7, 0);
  homeDate = mkLbl(t, &font_inter10, C_LBL, 50, "");
  homeTemp = mkLbl(t, &font_bc72, C_TEMP, 96, "--");
  homeTempL = mkLbl(t, &font_inter10, C_TEMP, 136, "WATER TEMP");
  lv_obj_t* hl = lv_obj_create(t); lv_obj_remove_style_all(hl); lv_obj_set_size(hl, 128, 1);
  lv_obj_set_style_bg_color(hl, HEX(0x33363C), 0); lv_obj_set_style_bg_opa(hl, LV_OPA_COVER, 0); lv_obj_align(hl, LV_ALIGN_CENTER, 0, 30);
  lv_obj_t* vl = lv_obj_create(t); lv_obj_remove_style_all(vl); lv_obj_set_size(vl, 1, 44);
  lv_obj_set_style_bg_color(vl, HEX(0x33363C), 0); lv_obj_set_style_bg_opa(vl, LV_OPA_COVER, 0); lv_obj_align(vl, LV_ALIGN_CENTER, 0, 61);
  homePh  = mkLbl(t, &font_bc24, C_PH, 172, "--", -36);
  homePhL = mkLbl(t, &font_inter10, C_LBL, 192, "PH", -36);
  homeSg  = mkLbl(t, &font_bc24, C_SAL, 172, "--", 36);
  homeSgL = mkLbl(t, &font_inter10, C_LBL, 192, "SG", 36);
  homeFoot = mkLbl(t, &font_bc17, C_ORP, 214, "");
  lv_obj_set_width(homeFoot, 110);
  lv_label_set_long_mode(homeFoot, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_align(homeFoot, LV_ALIGN_CENTER, 0, 94);
  pageTitle[P_HOME] = nullptr;

  // 2-5 Probe gauges
  mkGauge(gTemp, P_TEMP, C_TEMP, "TEMPERATURE \xC2\xB0" "C", true, true, 14);
  for (int k = 0; k < 2; k++) {                       // flame (heating) / snowflake (cooling), in the gap row
    lv_obj_t* cv = lv_canvas_create(tiles[P_TEMP]);
    lv_color_t*& buf = k ? snowBuf : flameBuf;
    if (!buf) buf = (lv_color_t*)psAlloc(HC_BUF_N * sizeof(lv_color_t));
    lv_canvas_set_buffer(cv, buf, HC_W, HC_H, LV_IMG_CF_TRUE_COLOR_ALPHA);
    drawHeatIcon(cv, k == 0);
    show(cv, false);
    (k ? coolIcon : heatIcon) = cv;
  }
  heatLbl = mkLbl(tiles[P_TEMP], &font_inter10, C_LBL, 213, "");
  lv_obj_set_width(pageTitle[P_TEMP], 140);    // room for alert titles such as "BACKUP SENSOR"
  lv_obj_align(pageTitle[P_TEMP], LV_ALIGN_CENTER, 0, 64 - 120);
  mkGauge(gPh,   P_PH,   C_PH,   "PH", true, true, 14);
  mkGauge(gSal,  P_SAL,  C_SAL,  "SALINITY SG", true, true, 14);
  mkGauge(gOrp,  P_ORP,  C_ORP,  "ORP MV", true, true, 14);
  static const char kPh[] = "ph", kEc[] = "ec";
  lv_obj_add_event_cb(tiles[P_PH],   onProbeLongPress, LV_EVENT_LONG_PRESSED, (void*)kPh);
  lv_obj_add_event_cb(tiles[P_SAL],  onProbeLongPress, LV_EVENT_LONG_PRESSED, (void*)kEc);

  // 6 ATO: days left with the water-level tank beside them, days of top-off on the arc
  mkGauge(gAto, P_ATO, C_ATO, "REEFATO+", false, false, 12, &font_bc72, 116);
  mkStatus(P_ATO);
  lv_obj_align(gAto.line1, LV_ALIGN_CENTER, 0, 156 - 120);
  lv_obj_align(gAto.line2, LV_ALIGN_CENTER, 0, 176 - 120);
  atoAvg = mkLbl(tiles[P_ATO], &font_inter10, C_LBL, 195, "");
  lv_obj_align(gAto.gap, LV_ALIGN_CENTER, 0, 212 - 120);
  atoTank = lv_canvas_create(tiles[P_ATO]);
  if (!tkBuf) tkBuf = (lv_color_t*)psAlloc(TK_BUF_N * sizeof(lv_color_t));
  lv_canvas_set_buffer(atoTank, tkBuf, TK_W, TK_H, LV_IMG_CF_TRUE_COLOR_ALPHA);
  drawTank(TK_DESIRED, C_LBL);
  show(atoTank, false);

  // 7 / 8 Dose: ring in the heads' colours, one row per head (second page = optional second ReefDose)
  for (int k = 0; k < 2; k++) {
    int pg = k ? P_DOSE2 : P_DOSE;
    t = tiles[pg];
    doseRing[k] = mkRing(t, 360, 273, 0);
    for (int i = 0; i < 4; i++) {                  // each quarter: grey track, then the bottle level in the part's colour
      int q = DOSE_QUARTER[i];
      doseTrk[k][i] = addArc(doseRing[k], 4, C_TRACK, 0, q * 250, q * 250 + 233);
      doseArc[k][i] = addArc(doseRing[k], 4, C_PART[i], 0, q * 250, q * 250 + 233);
    }
    mkTitle(pg, C_TEXT, 46, k ? "REEFDOSE 2" : "REEFDOSE");
    for (int i = 0; i < 4; i++) {
      int y = 80 + i * 26;
      doseName[k][i] = mkLblW(t, &font_bc17, C_PART[i], y, 0, 150, LV_TEXT_ALIGN_LEFT);
      lv_obj_t* bar = doseBar[k][i] = lv_bar_create(t);
      lv_obj_set_size(bar, 86, 8);
      lv_obj_align(bar, LV_ALIGN_CENTER, -15, y - 120);
      lv_bar_set_range(bar, 0, 100);
      lv_obj_set_style_bg_color(bar, HEX(0x3A3E45), LV_PART_MAIN);
      lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
      lv_obj_set_style_bg_color(bar, C_PART[i], LV_PART_INDICATOR);
      lv_obj_set_style_radius(bar, 4, LV_PART_MAIN);
      lv_obj_set_style_radius(bar, 4, LV_PART_INDICATOR);
      doseMl[k][i]   = mkLblW(t, &font_bc17, C_SUB, y, -71, 44, LV_TEXT_ALIGN_RIGHT);    // placed by the update
      doseDays[k][i] = mkLblW(t, &font_bc17, C_TEXT, y, 69, 40, LV_TEXT_ALIGN_RIGHT);
    }
    doseFoot[k] = mkLbl(t, &font_inter10, C_LBL, 186, "");      // only for OFFLINE / SET IP / NO HEAD DATA
  }

  // 8 Mat
  mkGauge(gMat, P_MAT, C_MAT, "REEFMAT", false, false, 12);
  mkStatus(P_MAT);
  matPast = mkLbl(tiles[P_MAT], &font_inter10, C_LBL, 187, "");
  matAvg  = mkLbl(tiles[P_MAT], &font_inter10, C_LBL, 195, "");

  // 14 Feeder (EHEIM autofeeder+, optional): ring = food level, next feed big, icon in a circle like the lights'
  mkGauge(gFeed, P_FEED, C_OK, "FEEDER", false, false, 12, &font_bc44, 122);
  lv_obj_set_width(pageTitle[P_FEED], 170);
  lv_obj_align(pageTitle[P_FEED], LV_ALIGN_CENTER, 0, 88 - 120);
  lv_obj_align(gFeed.line1, LV_ALIGN_CENTER, 0, 153 - 120);
  lv_obj_set_style_text_font(gFeed.line2, &font_bc17, 0); setCol(gFeed.line2, C_SUB);
  lv_obj_align(gFeed.line2, LV_ALIGN_CENTER, 0, 174 - 120);
  fdGlow = mkCircle(tiles[P_FEED], 40, HEX(0x1F3329), 0, 58);
  fdA = lv_canvas_create(tiles[P_FEED]);
  if (!fdBuf) fdBuf = (lv_color_t*)psAlloc(FD_BUF_N * sizeof(lv_color_t));
  lv_canvas_set_buffer(fdA, fdBuf, FD_W, FD_H, LV_IMG_CF_TRUE_COLOR_ALPHA);
  lv_obj_align(fdA, LV_ALIGN_CENTER, 0, 58 - 120);
  drawFeederIcon(0x3DDC97);

  // 9 Pumps: half ring per pump
  t = tiles[P_RUN];
  runRing = mkRing(t, 360, 100, 0);
  runArc[0] = addArc(runRing, 12, C_RUN, -4, 0, 450);      // left half  = return pump
  runArc[1] = addArc(runRing, 12, C_RUN, -4, 500, 950);    // right half = skimmer
  lv_obj_t* sep = lv_obj_create(t); lv_obj_remove_style_all(sep); lv_obj_set_size(sep, 1, 150);
  lv_obj_set_style_bg_color(sep, HEX(0x2C2F35), 0); lv_obj_set_style_bg_opa(sep, LV_OPA_COVER, 0); lv_obj_align(sep, LV_ALIGN_CENTER, 0, 0);
  mkTitle(P_RUN, C_RUN, 44, "PUMPS");
  runVal[0] = mkLbl(t, &font_bc44, C_TEXT, 100, "--", -45);
  runLbl[0] = mkLbl(t, &font_inter10, C_LBL, 130, "RETURN %", -45);
  runVal[1] = mkLbl(t, &font_bc44, C_TEXT, 100, "--", 45);
  runLbl[1] = mkLbl(t, &font_inter10, C_LBL, 130, "SKIMMER %", 45);
  runLine = mkLbl(t, &font_bc17, C_OK, 160, "");
  runFoot = mkLbl(t, &font_inter10, C_LBL, 180, "");

  // 10 Power: arc = now vs. scale, total big, sockets in two lines
  mkGauge(gPwr, P_POWER, C_PWR, "POWER NOW", false, false, 12, &font_bc44, 88);
  lv_obj_align(pageTitle[P_POWER], LV_ALIGN_CENTER, 0, 52 - 120);
  lv_obj_align(gPwr.line1, LV_ALIGN_CENTER, 0, 124 - 120);
  pwOn1 = mkLbl(tiles[P_POWER], &font_bc17, C_TEXT, 150, ""); lv_label_set_recolor(pwOn1, true);
  pwOn2 = mkLbl(tiles[P_POWER], &font_bc17, C_TEXT, 170, ""); lv_label_set_recolor(pwOn2, true);
  lv_obj_align(gPwr.line2, LV_ALIGN_CENTER, 0, 190 - 120);
  lv_obj_set_style_text_font(gPwr.line2, &font_bc17, 0);
  setCol(gPwr.line2, C_IDLE);

  // 11 Lights: arc = intensity, colour temperature big
  mkGauge(gLed, P_LED, C_LED, "LIGHTS", false, false, 12, &font_bc44, 116);
  lv_obj_align(pageTitle[P_LED], LV_ALIGN_CENTER, 0, 56 - 120);
  lv_obj_t* prog = mkLbl(tiles[P_LED], &font_bc17, C_SUB, 82, "");   // program name (scrolls if long)
  lv_obj_set_width(prog, 150); lv_label_set_long_mode(prog, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_align(prog, LV_ALIGN_CENTER, 0, 82 - 120);
  gLed.line2 = prog;                                                  // reuse slot for the program name
  lv_obj_align(gLed.line1, LV_ALIGN_CENTER, 0, 152 - 120);
  setCol(gLed.line1, C_TEXT);
  ledL2 = mkLbl(tiles[P_LED], &font_bc17, C_TEXT, 172, "");
  // moonlight view: stars + glowing moon drawn to tonight's phase (hidden by day)
  {
    const int sx[6] = {-50, 48, 62, -62, 30, -28}, sy[6] = {62, 54, 92, 104, 40, 38};
    for (int i = 0; i < 6; i++) { stars[i] = mkCircle(tiles[P_LED], 2, HEX(0x9AA3B8), sx[i], sy[i]); show(stars[i], false); }
  }
  moonGlow = mkCircle(tiles[P_LED], 44, HEX(0x3A3166), 0, 58);
  lv_obj_set_style_bg_opa(moonGlow, LV_OPA_60, 0);
  moonA = lv_canvas_create(tiles[P_LED]);
  if (!moonBuf) moonBuf = (lv_color_t*)psAlloc(MOON_BUF_N * sizeof(lv_color_t));
  lv_canvas_set_buffer(moonA, moonBuf, MOON_D, MOON_D, LV_IMG_CF_TRUE_COLOR_ALPHA);
  lv_obj_align(moonA, LV_ALIGN_CENTER, 0, 58 - 120);
  drawMoon(0.5f, false);
  for (lv_obj_t* o : {moonGlow, moonA}) show(o, false);
  cloudIcon = lv_obj_create(tiles[P_LED]); lv_obj_remove_style_all(cloudIcon);
  lv_obj_set_size(cloudIcon, 24, 18); lv_obj_clear_flag(cloudIcon, LV_OBJ_FLAG_SCROLLABLE);
  cloudLbl = mkLbl(tiles[P_LED], &font_inter10, C_LBL, 213, "");
  show(cloudIcon, false); show(cloudLbl, false);
#ifdef REEF_PRO
  const int dayY = 50, glowD = 40;              // Pro dial: icon in its circle above the title, clear of the ring
  lv_obj_align(gLed.line1, LV_ALIGN_CENTER, 0, 156 - 120);   // program name kept, so the rows sit a little lower
  lv_obj_align(ledL2, LV_ALIGN_CENTER, 0, 175 - 120);
#else
  const int dayY = 58, glowD = 44;              // Lite: icon where the moon sits, same layout day and night
#endif
  dayGlow = mkCircle(tiles[P_LED], glowD, HEX(0x33301F), 0, dayY);
#ifdef REEF_PRO
  lv_obj_set_style_bg_opa(dayGlow, LV_OPA_COVER, 0); show(dayGlow, false);   // the 7" panel washes out a see-through circle
#else
  lv_obj_set_style_bg_opa(dayGlow, LV_OPA_60, 0); show(dayGlow, false);
#endif
  dayA = lv_canvas_create(tiles[P_LED]);
  if (!dayBuf) dayBuf = (lv_color_t*)psAlloc(DAY_BUF_N * sizeof(lv_color_t));
  lv_canvas_set_buffer(dayA, dayBuf, DAY_W, DAY_H, LV_IMG_CF_TRUE_COLOR_ALPHA);
  lv_obj_align(dayA, LV_ALIGN_CENTER, 0, dayY - 120);
  drawDayIcon(0); show(dayA, false);

  // 12 Flow: arc = progress through the current wave program
  mkGauge(gWave, P_WAVE, C_WAVE, "FLOW", false, false, 12, &font_bc36, 108);
  lv_obj_align(pageTitle[P_WAVE], LV_ALIGN_CENTER, 0, 76 - 120);
  {
    static lv_point_t pts[13];
    for (int i = 0; i < 13; i++) { pts[i].x = i * 4; pts[i].y = (lv_coord_t)(4 + 3 * sinf(i * 0.785f)); }
    lv_obj_t* w = lv_line_create(tiles[P_WAVE]);
    lv_line_set_points(w, pts, 13);
    lv_obj_set_style_line_color(w, C_WAVE, 0); lv_obj_set_style_line_width(w, 2, 0); lv_obj_set_style_line_rounded(w, true, 0);
    lv_obj_align(w, LV_ALIGN_CENTER, 0, 66 - 120);
  }
  // ring = the program's forward (green, clockwise) / reverse (red, anticlockwise) run times
  waveRev = addArc(gWave.r, 12, C_REV, -4, 0, 0);
  for (int i = 0; i < 3; i++) waveArrow[i] = mkArrow(tiles[P_WAVE], i);
  lv_obj_set_width(pageTitle[P_WAVE], 170);
  lv_obj_align(pageTitle[P_WAVE], LV_ALIGN_CENTER, 0, 84 - 120);
  lv_obj_align(gWave.value, LV_ALIGN_CENTER, 0, 110 - 120);
  waveTiming = mkLbl(tiles[P_WAVE], &font_bc17, C_TEXT, 142, ""); lv_label_set_recolor(waveTiming, true);
  lv_obj_align(gWave.line1, LV_ALIGN_CENTER, 0, 162 - 120);         // forward / reverse strength
  show(gWave.line2, false); gWave.line2 = nullptr;
  waveRow = mkLbl(tiles[P_WAVE], &font_inter10, C_LBL, 186, ""); lv_label_set_recolor(waveRow, true);

  // 13 System: one ring segment per device
  t = tiles[P_SYS];
  sysRing = mkRing(t, 360, 270, 0);
  for (int i = 0; i < 12; i++) sysSeg[i] = addArc(sysRing, 10, C_TRACK, -3, 0, 0);   // laid out per configured device
  mkTitle(P_SYS, C_LBL, 60, "SYSTEM");
  sysVer = mkLbl(t, &font_inter10, C_LBL, 76, "V" FW_VERSION);        // firmware version, under the title
  sysCount = mkLbl(t, &font_bc44, C_TEXT, 106, "--");
  sysL1 = mkLbl(t, &font_bc17, C_SUB, 140, "devices online");
  sysL2 = mkLbl(t, &font_inter10, C_LBL, 160, "");                  // IP / network
  sysL3 = mkLbl(t, &font_inter10, C_LBL, 174, "");                  // memory (or the offline list)
  sysL4 = mkLbl(t, &font_inter10, C_LBL, 188, "");                  // uptime
#ifdef REEF_PRO
  // column of labels, centred; rows are names (small) with their countdown underneath
  sysRt = lv_obj_create(t);
  lv_obj_remove_style_all(sysRt);
  lv_obj_set_size(sysRt, 196, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(sysRt, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(sysRt, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(sysRt, 0, 0);
  lv_obj_align(sysRt, LV_ALIGN_CENTER, 0, 2);
  auto rl = [](const lv_font_t* f, lv_color_t c) { lv_obj_t* l = lv_label_create(sysRt); lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_width(l, 190);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP); if (f == &font_inter10) lv_obj_set_style_text_letter_space(l, 1, 0); return l; };
  sysRtTitle = rl(&font_bc17, C_WARN);
  for (int i = 0; i < 3; i++) { sysRtName[i] = rl(&font_inter10, C_LBL); sysRtTime[i] = rl(&font_bc17, C_ATO); }
  sysRtMore = rl(&font_inter10, C_LBL);
  lv_obj_add_flag(sysRt, LV_OBJ_FLAG_HIDDEN);
#endif
  lv_obj_add_event_cb(tiles[P_SYS], sysHoldEvent, LV_EVENT_ALL, nullptr);   // hold 10 s = reset menu
#ifndef REEF_PRO
  for (int p : {P_TEMP, P_PH, P_SAL, P_ORP, P_POWER})                        // tap = trend graph
    lv_obj_add_event_cb(tiles[p], onPageTap, LV_EVENT_SHORT_CLICKED, (void*)(intptr_t)p);
#endif

  // Top layer: page dots, pause ring, setup overlay ----------------------------
  lv_obj_t* top = lv_layer_top();
  for (int i = 0; i < P_COUNT; i++) {
    dots[i] = lv_obj_create(top);
    lv_obj_remove_style_all(dots[i]);
    lv_obj_set_size(dots[i], 3, 3);
    lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dots[i], LV_OPA_COVER, 0);
    lv_obj_align(dots[i], LV_ALIGN_CENTER, (i - P_COUNT / 2) * 7, 228 - 120);
#ifdef REEF_PRO
    lv_obj_add_flag(dots[i], LV_OBJ_FLAG_HIDDEN);
#endif
  }
  pauseRing = lv_arc_create(top);
  lv_obj_set_size(pauseRing, 236, 236);
  lv_obj_center(pauseRing);
  lv_arc_set_bg_angles(pauseRing, 0, 360);
  lv_arc_set_value(pauseRing, 0);
  lv_obj_remove_style(pauseRing, NULL, LV_PART_KNOB);
  lv_obj_remove_style(pauseRing, NULL, LV_PART_INDICATOR);
  lv_obj_clear_flag(pauseRing, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(pauseRing, 4, LV_PART_MAIN);
  lv_obj_set_style_arc_color(pauseRing, C_ALARM, LV_PART_MAIN);
  lv_obj_add_flag(pauseRing, LV_OBJ_FLAG_HIDDEN);

  rsBuild(top);
#ifdef REEF_PRO
  setupBack = lv_obj_create(top);                // the whole 7" screen black behind the round pop-up
  lv_obj_remove_style_all(setupBack);
  lv_obj_set_size(setupBack, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_bg_color(setupBack, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(setupBack, LV_OPA_COVER, 0);
  lv_obj_add_flag(setupBack, LV_OBJ_FLAG_CLICKABLE);   // swallow touches while it is up
  lv_obj_add_flag(setupBack, LV_OBJ_FLAG_HIDDEN);
#endif
  setupPanel = lv_obj_create(top);
  lv_obj_remove_style_all(setupPanel);
  lv_obj_set_size(setupPanel, 240, 240);
  lv_obj_set_style_bg_color(setupPanel, C_BG_TOP, 0);
  lv_obj_set_style_bg_grad_color(setupPanel, C_BG_BOT, 0);
  lv_obj_set_style_bg_grad_dir(setupPanel, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(setupPanel, LV_OPA_COVER, 0);
  { Ring sr = mkRing(setupPanel, 360, 270, 91); lv_meter_set_scale_ticks(sr.m, sr.sc, 91, 2, 2, C_SETUP); }
#ifdef REEF_PRO
  lv_obj_set_style_radius(setupPanel, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_clip_corner(setupPanel, true, 0);
  lv_obj_center(setupPanel);
#endif
  mkLbl(setupPanel, &font_inter10, C_SETUP, 58, upper(PRODUCT_NAME).c_str());
  setupL1 = mkLbl(setupPanel, &font_bc24, C_TEXT, 104, "");
  setupL2 = mkLbl(setupPanel, &font_bc17, C_SUB, 146, "");
  setupL3 = mkLbl(setupPanel, &font_inter10, C_SETUP, 176, "");
  lv_obj_set_style_text_line_space(setupL1, 2, 0);
  lv_obj_add_flag(setupPanel, LV_OBJ_FLAG_HIDDEN);

  applyPages();
  onTileChanged(nullptr);
}

void uiShowSetup(bool show, const String& l1, const String& l2, const String& l3) {
  if (show) {
    setTxt(setupL1, l1); setTxt(setupL2, l2); String u = l3; u.toUpperCase(); setTxt(setupL3, u);
    setCol(setupL1, l1 == "Warning" ? C_WARN : C_TEXT);      // the update's countdown warning in amber
    lv_obj_align(setupL1, LV_ALIGN_CENTER, 0, 104 - 120);
    lv_obj_clear_flag(setupPanel, LV_OBJ_FLAG_HIDDEN);
    if (setupBack) lv_obj_clear_flag(setupBack, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(setupPanel, LV_OBJ_FLAG_HIDDEN);
    if (setupBack) lv_obj_add_flag(setupBack, LV_OBJ_FLAG_HIDDEN);
  }
#ifdef REEF_PRO
  proSetupHook(show, l1);
#endif
}

#ifdef REEF_PRO
// Pro: change the setup/update panel text without going through the update hook (countdown before blanking)
void uiSetupText(const String& l1, const String& l2, const String& l3) {
  setTxt(setupL1, l1); setTxt(setupL2, l2); String u = l3; u.toUpperCase(); setTxt(setupL3, u);
  lv_obj_clear_flag(setupPanel, LV_OBJ_FLAG_HIDDEN);
  if (setupBack) lv_obj_clear_flag(setupBack, LV_OBJ_FLAG_HIDDEN);
}
#endif

void uiGoHome() { uiShowPage(P_HOME); }
bool uiOnHome() { return uiCurrentPage() == P_HOME; }
void uiShowPage(int page) {
#ifdef REEF_PRO
  return;                                        // Pro shows every page at once
#endif
  if (page < 0 || page >= P_COUNT) return;
  Serial.printf("[ui] page %d\n", page);
  if (!pageEnabled(page)) page = P_HOME;
  lv_obj_set_tile(tv, tiles[page], LV_ANIM_ON);
}
int uiCurrentPage() {
#ifdef REEF_PRO
  return proOpenPage() >= 0 ? proOpenPage() : P_HOME;
#endif
  lv_obj_t* act = lv_tileview_get_tile_act(tv);
  for (int i = 0; i < P_COUNT; i++) if (tiles[i] == act) return i;
  return P_HOME;
}

// Pages worth showing in the rotation (skip devices that aren't set up / probes not fitted)
static bool pageAvailable(int p, const ReefState& s) {
  const ControlState& c = s.control;
  auto probe = [&](const ProbeReading& r) { return c.configured && ((r.present && !r.disabled) || !c.online); };
  switch (p) {
    case P_TEMP:  return probe(c.temp);
    case P_PH:    return probe(c.ph);
    case P_SAL:   return probe(c.sal);
    case P_ORP:   return probe(c.orp);
    case P_ATO:   return s.ato.configured;
    case P_DOSE:  return s.dose.configured;
    case P_DOSE2: return s.dose2.configured;
    case P_MAT:   return s.mat.configured;
    case P_RUN:   return s.run.configured;
    case P_POWER: return s.power.configured;
    case P_LED:   return s.led[0].configured || s.led[1].configured;
    case P_WAVE:  return s.wave[0].configured || s.wave[1].configured;
    case P_FEED:  return s.feeder.configured;
    default:      return true;
  }
}

// ---------------------------------------------------------------------------
// Auto-rotate / attention mode. Called once a second.
//  - Someone touched the screen in the last minute: leave them alone.
//  - Anything that needs intervention: stop rotating and show only those page(s)
//    (alarms beat warnings); several such pages take turns. Plain warnings don't stop it.
//  - Otherwise: rotate through all available pages every rotateSec seconds.
// ---------------------------------------------------------------------------
void uiAutoTick(const ReefState& s, Level overall, const std::vector<Alert>& alerts) {
#ifdef REEF_PRO
  proAutoTick(proAlerts(alerts, overall));                           // Pro rotates whole dial screens
  return;
#endif
  static uint32_t lastSwitch = 0;
  uint32_t now = millis();
  if (now - displayLastTouchMs() < UI_RETURN_HOME_MS) { lastSwitch = now; return; }
  int cand[P_COUNT]; int n = 0;
  auto addCand = [&](int p) { for (int i = 0; i < n; i++) if (cand[i] == p) return; cand[n++] = p; };
  Level top = Level::Unknown;
  for (const Alert& a : alerts) if (a.pause && (int)a.level > (int)top) top = a.level;
  if (top != Level::Unknown) {
    for (const Alert& a : alerts) if (a.pause && a.level == top) addCand(pageEnabled(a.page) ? a.page : P_HOME);
  } else if (g_settings.autoRotate) {
    for (int p = 0; p < P_COUNT; p++) if (pageAvailable(p, s) && pageEnabled(p)) addCand(p);
  } else {
    addCand(P_HOME);
  }
  if (n == 0) return;
  int cur = uiCurrentPage(), idx = -1;
  for (int i = 0; i < n; i++) if (cand[i] == cur) idx = i;
  uint32_t dwell = (uint32_t)max<int>(3, g_settings.rotateSec) * 1000UL;
  if (idx < 0)                                 { uiShowPage(cand[0]); lastSwitch = now; }
  else if (n > 1 && now - lastSwitch >= dwell) { uiShowPage(cand[(idx + 1) % n]); lastSwitch = now; }
}

// ---------------------------------------------------------------- update ---
#ifdef REEF_PRO
static void uiUpdateImpl(const ReefState& s, Level overall, const std::vector<Alert>& alerts);
void uiUpdate(const ReefState& s, Level overall, const std::vector<Alert>& alertsIn) {
  const std::vector<Alert>& alerts = proAlerts(alertsIn, overall);   // Pro: Coral feeding adjusts the alerts
  uiUpdateImpl(s, overall, alerts);
}
static void uiUpdateImpl(const ReefState& s, Level overall, const std::vector<Alert>& alerts) {
#else
void uiUpdate(const ReefState& s, Level overall, const std::vector<Alert>& alerts) {
#endif
  const Settings& cfg = g_settings;
  const ControlState& c = s.control;
  applyPages();                                  // pick up page ticks changed on the settings page
#ifdef REEF_PRO
  proShellUpdate(s, overall, alerts);
#endif
  time_t nowUnix = time(nullptr);
  struct tm tmv; bool haveTime = getLocalTime(&tmv, 0);

  // ---- 1 Overview ---------------------------------------------------------
  if (haveTime) { char b[32]; strftime(b, sizeof b, "%a %d %b \xC2\xB7 %H:%M", &tmv); setTxt(homeDate, upper(b)); }
  lv_color_t ringCol = overall == Level::Alarm ? C_ALARM : overall == Level::Warn ? C_WARN : overall == Level::Ok ? C_OK : C_TICK;
  homeDash.sc->tick_color = ringCol; lv_obj_invalidate(homeDash.m);
  {
    float tv_ = c.temp.present ? c.temp.value : NAN;
    Level lt = levelFor(tv_, probeRange(c, PK_TEMP));
    setTxt(homeTemp, fmt(tv_, 1) + "\xC2\xB0");
    setTxt(homeTempL, c.tempFromBackup ? "BACKUP TEMP" : "WATER TEMP");
    setCol(homeTemp, levelColor(lt, C_TEMP));
    float ph = probeValue(c, PK_PH); Level lp = levelFor(ph, probeRange(c, PK_PH));
    setTxt(homePh, fmt(ph, 2)); setCol(homePh, levelColor(lp, C_PH));
    ProbeRange rp = probeRange(c, PK_PH);
    setTxt(homePhL, lp == Level::Ok || lp == Level::Unknown ? String("PH") : (ph < rp.dmin ? String("PH LOW") : String("PH HIGH")));
    setCol(homePhL, lp == Level::Ok || lp == Level::Unknown ? C_LBL : levelColor(lp, C_LBL));
    float sv = probeValue(c, PK_SAL); Level ls = levelFor(sv, probeRange(c, PK_SAL));
    setTxt(homeSg, cfg.salSG ? sgText(sv) : fmt(sv, 1)); setCol(homeSg, levelColor(ls, C_SAL));
    setTxt(homeSgL, cfg.salSG ? "SG" : "PPT");
    // footer: ORP, or the most important non-probe alert
    const Alert* other = nullptr;
    for (const Alert& a : alerts) if (a.page != P_PH && a.page != P_SAL && a.page != P_TEMP) { other = &a; break; }
    if (other) { setTxt(homeFoot, other->text); setCol(homeFoot, levelColor(other->level, C_WARN)); }
    else       { setTxt(homeFoot, c.orp.present ? "ORP " + fmt(c.orp.value, 0) : String("")); setCol(homeFoot, levelColor(levelFor(probeValue(c, PK_ORP), probeRange(c, PK_ORP)), C_ORP)); }
  }

  // ---- page titles: an alert on a page replaces its title ------------------
  for (int p = 1; p < P_COUNT; p++) {
    if (!pageTitle[p]) continue;
    const Alert* here = nullptr;
    for (const Alert& a : alerts) if (a.page == p) { here = &a; break; }
    if (p == P_MAT) { setStatus(p, here ? statusOf(here->text) : String(""), here ? levelColor(here->level, C_WARN) : C_LBL); continue; }
    if (here && p != P_ATO) {
      setTxt(pageTitle[p], upper(offTitle(here->text))); setCol(pageTitle[p], levelColor(here->level, C_WARN));
    }
    else if (p != P_ATO)    { setTxt(pageTitle[p], pageTitleText[p]); setCol(pageTitle[p], pageTitleColor[p]); }
  }
  // ring round the screen while something needs you
  {
    const Alert* pa = nullptr;
    for (const Alert& a : alerts) if (a.pause) { pa = &a; break; }
#ifdef REEF_PRO
    pa = nullptr;                                // Pro: the header bar and the dial's title show it
#endif
    show(pauseRing, pa != nullptr);
    if (pa) lv_obj_set_style_arc_color(pauseRing, levelColor(pa->level, C_WARN), LV_PART_MAIN);
  }

  // ---- 2-5 Probe gauges ----------------------------------------------------
  auto calGap = [&](lv_obj_t* lbl, const ProbeReading& r, uint32_t lastCal) {
    if (!r.present || r.disabled || nowUnix < 1700000000) { setTxt(lbl, ""); return; }
    if (lastCal == 0) { setTxt(lbl, "HOLD TO SET CAL"); setCol(lbl, C_LBL); return; }
    long days = (long)(nowUnix - (time_t)lastCal) / 86400L; if (days < 0) days = 0;
    bool due = days >= cfg.calDays;
    setTxt(lbl, due ? String("CALIBRATION DUE") : "CAL DUE IN " + String(cfg.calDays - days) + " DAYS");
    setCol(lbl, due ? C_WARN : C_LBL);
  };
  float hrs = c.avgHours;
  auto probe = [&](Gauge& g, const ProbeReading& r, ProbeKind k, int dec, float avg, const String& extra) {
    ProbeRange rg = probeRange(c, k);
    float v = probeValue(c, k);
    float lo = isnan(rg.amin) ? rg.dmin : rg.amin, hi = isnan(rg.amax) ? rg.dmax : rg.amax;
    float pad = max((hi - lo) * 0.25f, (rg.dmax - rg.dmin) * 0.5f);
    float s0 = lo - pad, s1 = hi + pad;
    Level l = levelFor(v, rg);
    if (!r.present) {
      setTxt(g.value, "--"); setTxt(g.line1, c.configured ? (c.online ? "no probe" : "ReefControl offline") : "set ReefControl IP");
      setTxt(g.line2, ""); gaugeValue(g, 0, g.color); arcSet(g.r, g.band, 0, 0, tint(g.color)); return;
    }
    if (r.disabled || r.fault) {                 // switched off in ReefBeat, or reporting a sensor error
      setTxt(g.value, "--"); setCol(g.value, C_TEXT);
      bool none = (k == PK_TEMP && c.tempNone);
      setTxt(g.line1, none ? "no temperature reading" : r.disabled ? "no reading" : "probe error");
      setTxt(g.line2, none ? "CHECK THE PROBES" : r.disabled ? "PROBE DISABLED" : "CHECK THE PROBE");
      setCol(g.line2, r.disabled ? C_LBL : C_WARN);
      gaugeValue(g, 0, g.color); arcSet(g.r, g.band, 0, 0, tint(g.color));
      if (g.needle) arcSet(g.r, g.needle, 0, 0, C_TEXT);      // no marker without a reading
      return;
    }
    setCol(g.line2, C_LBL);
    arcSet(g.r, g.band, frac1000(rg.dmin, s0, s1), frac1000(rg.dmax, s0, s1), tint(g.color));
    gaugeValue(g, frac1000(v, s0, s1), levelColor(l, g.color));
    bool sgCut = (k == PK_SAL && cfg.salSG);       // SG: 3 decimals, no rounding
    setTxt(g.value, sgCut ? sgText(v) : fmt(v, dec));
    setCol(g.value, l == Level::Warn || l == Level::Alarm ? levelColor(l, C_TEXT) : C_TEXT);
    String a1 = isnan(avg) ? String("") : "avg " + (sgCut ? sgText(avg) : String(avg, dec)) + (hrs < 23.5f ? " (" + String((int)ceilf(max(hrs, 0.1f))) + "h)" : String(""));
    setTxt(g.line1, a1 + extra);
    setTxt(g.line2, "TARGET " + String(rg.dmin, dec) + " \xE2\x80\x93 " + String(rg.dmax, dec));
  };
  float salAvg = cfg.salSG ? (isnan(c.avgSg) ? (isnan(c.avgSal) ? NAN : pptToSg(c.avgSal)) : c.avgSg) : c.avgSal;
  {
    String src = !c.tempFromBackup ? String("") : c.tempSource == "ec" ? String(DOT) + "salinity probe"
               : c.tempSource == "ato" ? String(DOT) + "ATO sensor" : c.tempSource == "power" ? String(DOT) + "Power probe"
               : String(DOT) + "pH probe";
    probe(gTemp, c.temp, PK_TEMP, 1, c.avgTemp, src);
    // Heating / cooling running: a ReefControl Power socket named heater / cooling (fans, chiller) that is on
    bool heating = false, cooling = false;
    if (s.power.online) for (int i = 0; i < 8; i++) {
      const PowerSocket& so = s.power.sockets[i];
      if (!so.present || !so.isOn()) continue;
      String n = so.name; n.toLowerCase();
      if (n.indexOf("heat") >= 0) heating = true;
      else if (n.indexOf("cool") >= 0 || n.indexOf("fan") >= 0 || n.indexOf("chill") >= 0) cooling = true;
    }
    static int lastHc = -1;
    int hc = (heating ? 1 : 0) | (cooling ? 2 : 0);
    if (hc != lastHc) {
      lastHc = hc;
      String t = heating && cooling ? "HEATING  COOLING" : heating ? "HEATING" : cooling ? "COOLING" : "";
      setTxt(heatLbl, t); setCol(heatLbl, heating && !cooling ? HEX(0xFF8A4C) : cooling && !heating ? HEX(0x7FD3FF) : C_LBL);
      show(heatIcon, heating); show(coolIcon, cooling); show(heatLbl, hc != 0);
      lv_point_t sz; lv_txt_get_size(&sz, t.c_str(), &font_inter10, 1, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
      int icons = (heating ? HC_W + 4 : 0) + (cooling ? HC_W + 4 : 0);
      int total = icons + sz.x, x0 = -total / 2, x = x0;
      if (heating) { lv_obj_align(heatIcon, LV_ALIGN_CENTER, x + HC_W / 2, 211 - 120); x += HC_W + 4; }
      if (cooling) { lv_obj_align(coolIcon, LV_ALIGN_CENTER, x + HC_W / 2, 211 - 120); x += HC_W + 4; }
      lv_obj_align(heatLbl, LV_ALIGN_CENTER, x + sz.x / 2, 213 - 120);
    }
  }
  probe(gPh,   c.ph,   PK_PH,   2, c.avgPh, "");
  lv_obj_set_style_text_font(gSal.value, cfg.salSG ? &font_bc60 : &font_bc72, 0);   // 4-decimal SG needs a little less width
  probe(gSal,  c.sal,  PK_SAL,  cfg.salSG ? 3 : 1, salAvg,
        cfg.salSG && c.sal.live() ? String(DOT) + fmt(c.sal.value, 1) + " ppt" : String(""));
  pageTitleText[P_SAL] = cfg.salSG ? "SALINITY SG" : "SALINITY PPT";
  probe(gOrp,  c.orp,  PK_ORP,  0, c.avgOrp, "");
  if (c.online) {
    setTxt(gTemp.gap, ""); setTxt(gOrp.gap, "");  // only pH and salinity need calibrating
    calGap(gPh.gap,   c.ph,   cfg.calPh);
    calGap(gSal.gap,  c.sal,  cfg.calSal);
  }

  // ---- 6 ATO -----------------------------------------------------------------
  AtoState a = s.ato;
  const int aPrev = (int32_t)(uiPreviewAtoUntil - millis()) > 0 ? uiPreviewAto : 0;    // /api/preview-ato: the dial only, no alarm
  if (aPrev == 1) a.waterLevel = "desired";
  if (aPrev == 2) a.waterLevel = "below";
  if (aPrev == 3) a.waterLevel = "above";
  if (aPrev == 4) { a.daysLeft = 3; a.volumeLeftMl = 7500; }
  if (aPrev == 5) { a.mode = "empty"; a.daysLeft = 0; a.volumeLeftMl = 0; }
  {
    // the ATO's own three levels: below ("low" in it too), desired, above
    String wl = a.waterLevel; wl.toLowerCase();
    bool low = wl.indexOf("low") >= 0, high = wl.indexOf("above") >= 0 || wl.indexOf("high") >= 0, ok = wl.indexOf("desired") >= 0;
    lv_color_t lc = ok ? C_OK : (low || high) ? C_WARN : C_LBL;
    String lvTxt = !a.online || !wl.length() ? String("") : "LEVEL" + String(DOT) + (ok ? String("DESIRED") : low ? String("BELOW") : high ? String("ABOVE") : upper(wl));
    const Alert* here = nullptr;
    for (const Alert& al : alerts) if (al.page == P_ATO) { here = &al; break; }
    if (here) setStatus(P_ATO, statusOf(here->text), levelColor(here->level, C_WARN));
    else      setStatus(P_ATO, a.configured ? lvTxt : String(""), lc);
    if (aPrev) setStatus(P_ATO, aPrev == 4 ? String("3 DAYS LEFT") : aPrev == 5 ? String("RESERVOIR EMPTY") : lvTxt, aPrev == 4 ? C_WARN : aPrev == 5 ? C_ALARM : lc);
    {
      String md = a.mode; md.toLowerCase();
      TankLevel tl = md.indexOf("empty") >= 0 ? TK_EMPTY : low ? TK_BELOW : high ? TK_ABOVE : TK_DESIRED;
      static int drawn = -1;
      int key = tl * 4 + (ok ? 1 : (low || high) ? 2 : 0);
      if (key != drawn) { drawn = key; drawTank(tl, lc); }
    }
    // Days left: the ATO's own figure; just after a reservoir reset the ATO has none (it restarts its
    // averages), so estimate it from Reef Watch's own record of daily top-ups.
    float days = a.daysLeft; bool est = false;
    float rate = !isnan(a.dailyAvgMl) && a.dailyAvgMl > 50 ? a.dailyAvgMl : histAtoRateMl(a);   // ml/day
    if (isnan(days) && !isnan(a.volumeLeftMl) && !isnan(rate) && rate > 50) { days = a.volumeLeftMl / rate; est = true; }
    setTxt(atoAvg, a.configured && a.online && !isnan(rate) && rate > 50 ? "AVG " + fmt(rate / 1000.f, 2) + " L/DAY" : String(""));
    if (a.configured && a.online && !isnan(days)) {
      Level l = (a.mode == "empty" || days < 1) ? Level::Alarm : days < cfg.atoWarnDays ? Level::Warn : Level::Ok;
      // ring: water left as a share of the reservoir size set on the settings page (falls back to 30 days)
      int ringF = g_settings.atoReservoirMl > 0 && !isnan(a.volumeLeftMl) ? frac1000(a.volumeLeftMl, 0, g_settings.atoReservoirMl) : frac1000(days, 0, 30);
      gaugeValue(gAto, ringF, levelColor(l, C_ATO));
      setTxt(gAto.value, fmt(days, 0));
      setTxt(gAto.line1, est ? "estimated days" : "days of top-off");
      setTxt(gAto.line2, isnan(a.volumeLeftMl) ? String("") : fmt(a.volumeLeftMl / 1000.f, 1) + " L LEFT");
      setTxt(gAto.gap, isnan(a.todayMl) ? String("") : fmt(a.todayMl / 1000.f, 2) + " L TODAY");
    } else if (a.configured && a.online && !isnan(a.volumeLeftMl)) {
      // no days figure from the ATO yet and not enough history to estimate: show the litres left
      gaugeValue(gAto, g_settings.atoReservoirMl > 0 ? frac1000(a.volumeLeftMl, 0, g_settings.atoReservoirMl) : 0, C_ATO); setTxt(gAto.value, fmt(a.volumeLeftMl / 1000.f, 1));
      setTxt(gAto.line1, "litres left");
      setTxt(gAto.line2, "DAYS AFTER A DAY OF USE");
      setTxt(gAto.gap, isnan(a.todayMl) ? String("") : fmt(a.todayMl / 1000.f, 2) + " L TODAY");
    } else {
      gaugeValue(gAto, 0, C_ATO); setTxt(gAto.value, "--");
      setTxt(gAto.line1, a.configured ? (a.online ? "no data" : "ReefATO offline") : "set ReefATO IP");
      setTxt(gAto.line2, ""); setTxt(gAto.gap, "");
    }
    // the figure and the tank are centred together; no reading, no tank
    bool tank = a.configured && a.online && (!isnan(days) || !isnan(a.volumeLeftMl));
    lv_point_t sz; lv_txt_get_size(&sz, lv_label_get_text(gAto.value), &font_bc72, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    static int lastW = -1; int w = tank ? sz.x : 0;
    if (w != lastW) {
      lastW = w; show(atoTank, tank);
      const int GAP = 12, ICON = 50;               // the canvas is 2 px wider on each side
      lv_obj_align(gAto.value, LV_ALIGN_CENTER, tank ? -(GAP + ICON) / 2 : 0, 116 - 120);
      lv_obj_align(atoTank, LV_ALIGN_CENTER, (w + GAP) / 2, 116 - 120);
    }
  }

  // ---- 7 / 8 Dose -------------------------------------------------------------
  auto ml = [](float v) -> String {
    if (isnan(v)) return "--";
    return (fabsf(v - roundf(v)) < 0.05f) ? String((int)roundf(v)) : String(v, 1);
  };
  // Shorten a name to fit beside the dose figures, ending in an ellipsis
  auto fitName = [](String nm, int W) -> String {
    lv_point_t sz; lv_txt_get_size(&sz, nm.c_str(), &font_bc17, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (sz.x <= W) return nm;
    while (nm.length() > 1) {
      nm.remove(nm.length() - 1); nm.trim();
      String t = nm + "\xE2\x80\xA6";
      lv_txt_get_size(&sz, t.c_str(), &font_bc17, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
      if (sz.x <= W) return t;
    }
    return nm;
  };
  for (int k = 0; k < 2; k++) {
    const DoseState& d = k ? s.dose2 : s.dose;
    // Each head, in its colour: name on the left and ml today on the right, and under them a bar for today's
    // dosing with the days left beside it. A 2-head ReefDose: the two heads sit in the middle with longer bars, and each
    // has half the ring (head 1 the left half, head 2 the right, filling up from the bottom). 4 heads: a
    // quarter each.
    bool two = d.online && d.headCount == 2;
    const int bw = two ? 130 : 118, rowW = bw + 6 + 26;    // bar, gap, days ("102d"); narrow enough for the lowest row
    {
      static int8_t lastTwo[2] = {-1, -1};
      if (lastTwo[k] != (int8_t)two) {
        lastTwo[k] = two;
        int pg = k ? P_DOSE2 : P_DOSE;
        lv_obj_align(pageTitle[pg], LV_ALIGN_CENTER, 0, (two ? 66 : 42) - 120);
        const int L = -rowW / 2, Rt = rowW / 2;              // left and right edges, from the centre
        for (int i = 0; i < 4; i++) {
          int yn = two ? 100 + i * 48 : 64 + i * 34, yb = yn + 17;
          lv_obj_set_width(doseName[k][i], rowW);  lv_obj_align(doseName[k][i], LV_ALIGN_CENTER, 0, yn - 120);
          lv_obj_set_width(doseMl[k][i], 70);      lv_obj_align(doseMl[k][i], LV_ALIGN_CENTER, Rt - 35, yn - 120);
          lv_obj_set_width(doseBar[k][i], bw);     lv_obj_align(doseBar[k][i], LV_ALIGN_CENTER, L + bw / 2, yb - 120);
          lv_obj_set_width(doseDays[k][i], 40);    lv_obj_align(doseDays[k][i], LV_ALIGN_CENTER, Rt - 20, yb - 120);
          int q = DOSE_QUARTER[i];
          if (two) arcSet(doseRing[k], doseTrk[k][i], i == 0 ? 500 : 0, i == 0 ? 983 : i == 1 ? 483 : 0, C_TRACK);
          else     arcSet(doseRing[k], doseTrk[k][i], q * 250, q * 250 + 233, C_TRACK);
        }
      }
    }
    for (int i = 0; i < 4; i++) {
      const DoseHead& h = d.heads[i];
      bool vis = h.present && d.online;
      for (lv_obj_t* o : {doseName[k][i], doseBar[k][i], doseMl[k][i], doseDays[k][i]}) show(o, vis);
      String nm = h.name.length() ? h.name : String("Head ") + (i + 1);
      lv_color_t col;
      if (cfg.doseRedSea) {                       // Red Sea bottle colour from "Part N", else a neutral colour
        int pi = nm.indexOf("Part "), part = -1;
        if (pi >= 0) { int n = nm.substring(pi + 5, pi + 6).toInt(); if (n >= 1 && n <= 4) part = n - 1; }
        col = part >= 0 ? C_PART[part] : C_DOSE_NEUTRAL[i];
      } else col = lv_color_hex(cfg.doseColor[k * 4 + i]);
      {   // quarter = what's left in the bottle out of its full size (set per head on the settings page)
        int bottle = cfg.doseBottleMl[k * 4 + i];
        float f = vis && bottle > 0 && !isnan(h.containerMl) ? constrain(h.containerMl / bottle, 0.f, 1.f) : 1.f;
        int q = DOSE_QUARTER[i], len = (int)(233 * f), a0 = q * 250, a1 = q * 250 + 233;
        if (two) {                                  // halves: head 1 left (500..983), head 2 right (0..483), from the bottom up
          int hl = (int)(483 * f);
          if (i == 0)      arcSet(doseRing[k], doseArc[k][i], 500, 500 + hl, col);
          else if (i == 1) arcSet(doseRing[k], doseArc[k][i], 483 - hl, 483, col);
          else             arcSet(doseRing[k], doseArc[k][i], 0, 0, C_TRACK);
        }
        // top bars grow upwards and bottom bars downwards from the sides of the ring (3 and 9 o'clock)
        else if (q == 0 || q == 2) arcSet(doseRing[k], doseArc[k][i], a1 - len, a1, vis ? col : C_TRACK);
        else                  arcSet(doseRing[k], doseArc[k][i], a0, a0 + len, vis ? col : C_TRACK);
      }
      if (!vis) continue;
      const String dosed = ml(h.dosedTodayMl) + "/" + ml(h.dailyMl);
      setTxt(doseMl[k][i], dosed); setCol(doseMl[k][i], col);
      lv_point_t ds; lv_txt_get_size(&ds, dosed.c_str(), &font_bc17, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
      const int nameW = rowW - ds.x - 8;                     // what the figures leave for the name
      const String& lbl = cfg.doseLabel[k * 4 + i];
      if (lbl.length()) setTxt(doseName[k][i], fitName(lbl, nameW));
      else { int pi = nm.indexOf(":"); setTxt(doseName[k][i], fitName(pi > 0 ? nm.substring(0, pi) : nm, nameW)); }
      setCol(doseName[k][i], col);
      lv_obj_set_style_bg_color(doseBar[k][i], col, LV_PART_INDICATOR);
      float pct = (!isnan(h.dosedTodayMl) && !isnan(h.dailyMl) && h.dailyMl > 0) ? 100.f * h.dosedTodayMl / h.dailyMl : 0;
      lv_bar_set_value(doseBar[k][i], (int)constrain(pct, 0.f, 100.f), LV_ANIM_OFF);
      float days = h.remainingDays;
      // head switched off in ReefBeat: its schedule is off, which the dashboard reports as "no_auto_dose"
      if ((h.state.length() && h.state != "on") || h.stockLevel == "no_auto_dose") { setTxt(doseDays[k][i], "off"); setCol(doseDays[k][i], C_WARN); continue; }
      Level l = isnan(days) ? Level::Unknown : days < 1 ? Level::Alarm : days < cfg.doseWarnDays ? Level::Warn : Level::Ok;
      setTxt(doseDays[k][i], fmt(days, 0) + "d"); setCol(doseDays[k][i], levelColor(l, C_TEXT));
    }
    lv_obj_invalidate(doseRing[k].m);
    // title by size: REEFDOSE 4 / REEFDOSE 2 (a second unit of the same size adds "· 2")
    String dev;
    {
      auto heads = [](const DoseState& x) { int n = x.headCount; if (!n && x.model.indexOf('2') >= 0) n = 2; if (!n && x.model.indexOf('4') >= 0) n = 4; return n; };
      int n = heads(d), other = heads(k ? s.dose : s.dose2);
      dev = n ? "REEFDOSE " + String(n) : String(k ? "REEFDOSE 2" : "REEFDOSE");
      if (k && n && other == n && s.dose.configured) dev += String(DOT) + "2";
      pageTitleText[k ? P_DOSE2 : P_DOSE] = dev;
    }
    setTxt(doseFoot[k], !d.configured ? "SET " + dev + " IP" : !d.online ? dev + " OFFLINE"
                     : d.headCount == 0 ? String("NO HEAD DATA") : String(""));
  }

  // ---- 8 Mat -------------------------------------------------------------------
  MatState m = s.mat;
  int mPrev = (int32_t)(uiPreviewMatUntil - millis()) > 0 ? uiPreviewMat : 0;     // /api/preview-mat: the dial only, no alarm
  if (mPrev == 1) m.jammed = m.nearEnd = true;
  if (mPrev == 2) { m.finished = true; m.jammed = m.nearlyEmpty = false; }
  if (mPrev == 3) { m.jammed = true; m.finished = m.nearEnd = m.nearlyEmpty = false; m.estRemainingM = 11.f; m.estDaysLeft = 14; }
  if (mPrev == 4) { m.jammed = m.finished = m.nearEnd = m.nearlyEmpty = false; m.estRemainingM = 11.f; m.estDaysLeft = 14; }
  if (mPrev) {
    setStatus(P_MAT, mPrev == 2 ? "ROLL FINISHED" : mPrev == 4 ? "" : "ROLL JAMMED", C_ALARM);
  }
  if (m.configured && m.online && !isnan(m.estDaysLeft)) {
    // red only when the ReefMat itself says the roll has run out; the counter at 0 is amber (an estimate)
    Level l = (m.finished || m.jammed) ? Level::Alarm : (m.nearlyEmpty || m.estDaysLeft < cfg.matWarnDays) ? Level::Warn : Level::Ok;
    // ring: roll left as a share of a new roll (your measured roll length if known, else the settings page length)
    float full = m.learned ? cfg.matRealM : cfg.matRollM;
    gaugeValue(gMat, !isnan(m.estRemainingM) && full > 0 ? frac1000(m.estRemainingM, 0, full) : frac1000(m.estDaysLeft, 0, 60), levelColor(l, C_MAT));
    setTxt(gMat.value, fmt(m.estDaysLeft, 0));
    setTxt(gMat.line1, "days of fleece");
    bool counter0 = m.nearlyEmpty && !m.finished, past = counter0 && m.overrunM >= 0.05f;
    bool fault = m.mode.length() && m.mode != "auto" && m.mode != "off", red = m.finished || m.jammed || fault;
    setTxt(gMat.line2, m.finished ? (isnan(m.totalUsedM) ? String("") : fmt(m.totalUsedM, 1) + " M USED")
                     : counter0 ? String("COUNTER AT 0") : fmt(m.estRemainingM, 1) + " M OF ROLL LEFT");
    setTxt(matPast, past ? fmt(m.overrunM, 1) + " M PAST" : String(""));
    // no room for the average when a red message shares the bottom with the two counter lines
    setTxt(matAvg, isnan(m.dailyAvgCm) || m.dailyAvgCm <= 0 || (past && red) ? String("") : "AVG " + fmt(m.dailyAvgCm, 0) + " CM/DAY");
    setTxt(gMat.gap, m.finished ? String("FIT A NEW ROLL")
                   : m.jammed ? String(m.nearEnd || m.nearlyEmpty ? "ROLL MAY BE OUT" : "CHECK THE FLEECE")
                   : fault ? upper(m.mode) : isnan(m.todayCm) ? String("") : fmt(m.todayCm, 0) + " CM TODAY");
    setCol(gMat.gap, red ? C_ALARM : C_LBL);
    // line positions: closer together while the counter is past 0; red text sits higher, clear of the Lite's red ring
    static int layout = -1;
    int want = (past ? 1 : 0) + (red ? 2 : 0);
    if (want != layout) {
      layout = want;
      auto at = [](lv_obj_t* l, int y) { lv_obj_align(l, LV_ALIGN_CENTER, 0, y - 120); };
      at(gMat.line2, past ? 174 : 175);
      at(matAvg, past ? 203 : red ? 193 : 195);
      at(gMat.gap, past ? (red ? 208 : 216) : red ? 210 : 213);
    }
  } else {
    gaugeValue(gMat, 0, C_MAT); setTxt(gMat.value, "--");
    setTxt(gMat.line1, m.configured ? (m.online ? "no roll data" : "ReefMat offline") : "set ReefMat IP");
    setTxt(gMat.line2, ""); setTxt(gMat.gap, ""); setTxt(matPast, ""); setTxt(matAvg, "");
  }

  // ---- 9 Pumps -------------------------------------------------------------------
  const RunState& rn = s.run;
  {
    String line; lv_color_t lineCol = C_OK; bool allOk = true;
    for (int i = 0; i < 2; i++) {
      const RunPump& p = rn.pumps[i];
      bool ok = rn.online && p.present && !p.missing && p.state == "operational";
      bool overskim = p.type == "skimmer" && p.state.indexOf("skim") >= 0;
      lv_color_t col = !rn.online || !p.present ? C_TRACK : ok || overskim ? C_RUN
                     : (p.type == "return" || p.missing) ? C_ALARM : C_WARN;
      int from = i == 0 ? 0 : 500, span = 450;
      int pct = p.intensity < 0 ? 0 : p.intensity;
      arcSet(runRing, runArc[i], from, from + span * (ok || overskim ? max(pct, 3) : 100) / 100, col);
      setTxt(runVal[i], !rn.online || !p.present ? String("--") : String(pct));
      setCol(runVal[i], ok || overskim ? C_TEXT : col);
      setTxt(runLbl[i], p.type == "skimmer" || i == 1 ? (ok || overskim ? "SKIMMER %" : "SKIMMER") : (ok ? "RETURN %" : "RETURN"));
      setCol(runLbl[i], ok || overskim ? C_LBL : col);
      if (!rn.online || !p.present) continue;
      if (!ok) {
        allOk = false;
        String nm = p.type == "return" ? "Return pump" : "Skimmer";
        String st = p.missing ? nm + " missing" : p.state == "full-cup" ? String("Skimmer cup full")
                  : overskim ? String("Skimmer dialled back") : nm + " " + p.state;
        if (line.isEmpty()) { line = st; lineCol = overskim ? C_WARN : col; }
      }
    }
    if (!rn.configured)     { line = "set ReefRun IP"; lineCol = C_LBL; }
    else if (!rn.online)    { line = "ReefRun offline"; lineCol = C_WARN; }
    else if (allOk) {
      line = "both running";
      if (!isnan(rn.pumps[0].tempC) && rn.pumps[0].tempC > 0) line += String(DOT) + fmt(rn.pumps[0].tempC, 0) + "\xC2\xB0" "C";
      lineCol = C_OK;
    }
    setTxt(runLine, line); setCol(runLine, lineCol);
    setTxt(runFoot, !rn.settingsLoaded ? String("") : rn.overskimActive() ? String("OVERSKIM ACTIVE")
                    : rn.overskimEnabled ? String("OVERSKIM ON") : String("OVERSKIM OFF"));
    setCol(runFoot, rn.overskimActive() ? C_WARN : C_LBL);
  }

  // ---- 10 Power -------------------------------------------------------------------
  const PowerState& pw = s.power;
  if (pw.configured && pw.online) {
    float scaleMax = max(100.f, max(isnan(pw.avgTotalW) ? 0.f : pw.avgTotalW * 1.6f, isnan(pw.totalW) ? 0.f : pw.totalW * 1.15f));
    gaugeValue(gPwr, frac1000(pw.totalW, 0, scaleMax), C_PWR);
    setTxt(gPwr.value, fmt(pw.totalW, 0) + " W");
    String l1 = isnan(pw.avgTotalW) ? String("") : "avg " + fmt(pw.avgTotalW, 0) + " W" + DOT + fmt(pw.avgTotalW * 24.f / 1000.f, 1) + " kWh/day";
    setTxt(gPwr.line1, l1);
    String on[8], offNames; int nOn = 0, nIdle = 0, nOff = 0;
    for (int i = 0; i < pw.count && i < 8; i++) {
      const PowerSocket& so = pw.sockets[i];
      String nm = so.name.length() ? so.name : String("Socket ") + (i + 1);
      if (nm.startsWith("Main ")) nm = nm.substring(5);                 // "Main Kit 1" -> "Kit 1"
      if (nm.length() > 8 && nm.indexOf(" ") > 0) nm = nm.substring(0, nm.indexOf(" "));   // "UV Steriliser" -> "UV"
      if (nm.length() > 8) nm = nm.substring(0, 8);
      if (so.isOn()) on[nOn++] = "#" + hexOf(C_PWR) + " \xE2\x80\xA2# " + nm + " " + fmt(so.watts, 0);
      else if (so.mode == "off" && so.name.length() && !so.name.startsWith("Socket")) {   // switched off (same rule as the alert)
        if (nOff++ < 2) offNames += String(offNames.length() ? ", " : "") + nm;
      }
      else nIdle++;
    }
    String r1, r2;
    for (int i = 0; i < nOn; i++) { String& r = i < 2 ? r1 : r2; if (i < 4) r += String(r.length() ? "   " : "") + on[i]; }
    setTxt(pwOn1, r1); setTxt(pwOn2, r2); setTxt(gPwr.line2, "");
    if (nOff) {                                   // switched off beats idle: "UV, OZONE OFF" in amber
      String t = offNames; t.toUpperCase(); if (nOff > 2) t += " +" + String(nOff - 2);
      setTxt(gPwr.gap, t + " OFF"); setCol(gPwr.gap, C_WARN);
    } else {
      setTxt(gPwr.gap, nIdle ? String(nIdle) + (nIdle == 1 ? " SOCKET IDLE" : " SOCKETS IDLE") : String(""));
      setCol(gPwr.gap, C_LBL);
    }
  } else {
    gaugeValue(gPwr, 0, C_PWR); setTxt(gPwr.value, "--");
    setTxt(gPwr.line1, pw.configured ? "ReefPower offline" : "set ReefPower IP");
    setTxt(pwOn1, ""); setTxt(pwOn2, ""); setTxt(gPwr.line2, ""); setTxt(gPwr.gap, "");
  }

  // ---- 11 Lights -------------------------------------------------------------------
  {
    const LedState* L = s.led[0].online ? &s.led[0] : &s.led[1];
    // Moonlight view only once EVERY online light has finished its (staggered) sunset:
    // all of them must have white+blue at 0, and at least one must have the moon channel on.
    // At sunrise the first light to come on flips the page back to day.
    bool anyOnline = false, allDark = true, anyMoon = false, anyPhase = false;
    for (int i = 0; i < 2; i++) {
      const LedState& l = s.led[i];
      if (!l.online) continue;
      anyOnline = true;
      bool dayOn = (!isnan(l.white) && l.white > 0) || (!isnan(l.blue) && l.blue > 0);
      if (dayOn) allDark = false;
      if (l.moonlight()) anyMoon = true;
      if (l.mode == "auto" && l.moonName.length()) anyPhase = true;   // running its schedule, moon phase on
    }
    // Night look: every light dark and either moonlight on, or (after the moonlight hours, or at new moon,
    // when the moon channel is 0) a light running its own schedule with moon phase on. Lights switched
    // off or set to manual keep the day look (and show SWITCHED OFF), so they never pass for night.
    bool night = (anyOnline && allDark && (anyMoon || anyPhase)) || uiPreviewMoonlight;
    if (night && !L->moonlight() && !L->moonName.length()) for (int i = 0; i < 2; i++) if (s.led[i].online && s.led[i].moonName.length()) { L = &s.led[i]; break; }
    if (night && !L->moonlight()) for (int i = 0; i < 2; i++) if (s.led[i].online && s.led[i].moonlight()) { L = &s.led[i]; break; }
    // Staggered sunrise / sunset (ReefBeat's "staggered sunrise": each light's day starts and ends /offset minutes
    // later). The page reads Sunrise from the first light coming on for twice the stagger, and Sunset for twice the
    // stagger up to the last light going off. Needs two lights running their schedule with different offsets.
    int nowM = haveTime ? tmv.tm_hour * 60 + tmv.tm_min : -1;
    int phase = 0, stagger = 0;                   // 0 none, 2 sunrise, 3 sunset
    float phaseFrac = 0;                          // ring: sunrise fills over its span, sunset empties
    if (!night && nowM >= 0) {
      int n = 0, minO = INT_MAX, maxO = INT_MIN, R = INT_MAX, S = INT_MIN;
      for (int i = 0; i < 2; i++) {
        const LedState& l = s.led[i];
        if (!l.online || l.mode != "auto" || l.riseMin < 0 || l.setMin <= l.riseMin) continue;
        n++; minO = min(minO, l.offsetMin); maxO = max(maxO, l.offsetMin);
        R = min(R, l.riseMin + l.offsetMin); S = max(S, l.setMin + l.offsetMin);
      }
      stagger = n >= 2 ? maxO - minO : 0;
      if (stagger > 0) {
        const float nowS = tmv.tm_hour * 3600 + tmv.tm_min * 60 + tmv.tm_sec, span = 2 * stagger * 60.f;
        if (nowM >= R && nowM < R + 2 * stagger) { phase = 2; phaseFrac = (nowS - R * 60) / span; }
        else if (nowM >= S - 2 * stagger && nowM < S) { phase = 3; phaseFrac = (S * 60 - nowS) / span; }
        phaseFrac = constrain(phaseFrac, 0.f, 1.f);
      }
    }
    auto hhmm = [](int m) -> String { char b[8]; m = ((m % 1440) + 1440) % 1440; snprintf(b, sizeof b, "%02d:%02d", m / 60, m % 60); return String(b); };
    // daytime icon: staggered sunrise/sunset, the program's clouds while they are running, otherwise the sun
    bool cloudsNow = false; int cloudKind = -1;     // cloudKind: today's level (-1 unknown)
    if (!night && L->online) {
      if (L->cloudKind >= 0) {
        cloudKind = L->cloudKind;
        int f = L->cloudFrom + L->offsetMin, t = L->cloudTo + L->offsetMin;
        cloudsNow = cloudKind > 0 && nowM >= 0 && L->cloudFrom >= 0 && nowM >= f && nowM < t;
      } else {                                    // lights without /clouds: level from the program name, all day
        String pg = L->program; pg.toLowerCase();
        cloudKind = pg.indexOf("heavy") >= 0 ? 3 : pg.indexOf("moderate") >= 0 || pg.indexOf("medium") >= 0 ? 2
                  : pg.indexOf("light cloud") >= 0 ? 1 : pg.indexOf("no cloud") >= 0 ? 0 : -1;
      }
    }
    bool lit = false; for (int i = 0; i < 2; i++) { const LedState& l = s.led[i];
      if (l.online && ((!isnan(l.white) && l.white > 0) || (!isnan(l.blue) && l.blue > 0) || l.intensity > 0)) lit = true; }
    int icon = night ? -1 : phase == 2 ? 4 : phase == 3 ? 5
             : !L->online || (L->mode != "auto" && !lit) ? -1
             : cloudsNow ? cloudKind : (L->cloudKind < 0 && cloudKind > 0 ? cloudKind : 0);
    static int lastIcon = -2;
    if (icon != lastIcon) {
      if (icon >= 0) {
        drawDayIcon(icon);
#ifdef REEF_PRO
        if (dayGlow) lv_obj_set_style_bg_color(dayGlow, HEX(icon == 4 ? 0x46341F : icon == 5 ? 0x462A25 : icon == 0 ? 0x3E3821 : 0x323A44), 0);
#else
        if (dayGlow) lv_obj_set_style_bg_color(dayGlow, HEX(icon == 4 ? 0x3A2C1C : icon == 5 ? 0x3A2420 : icon == 0 ? 0x33301F : 0x2B3138), 0);
#endif
      }
      show(dayA, icon >= 0); if (dayGlow) show(dayGlow, icon >= 0);
      lastIcon = icon;
    }
    int look = night ? 1 : phase;                 // 0 day, 1 night, 2 sunrise, 3 sunset
#ifdef REEF_PRO
    const bool compact = night;                   // Pro: program name by day, moon layout at night
#else
    const bool compact = true;                    // Lite: icon on top day and night, so always the moon layout
#endif
    static int wasLook = -1;
    if (look != wasLook) {                        // switch the page between day, sunrise/sunset and moonlight looks
      wasLook = look;
      lv_obj_t* t = tiles[P_LED];
      static const uint32_t BG[4][2] = {{0, 0}, {0x161B2E, 0x0B0D16}, {0x2B2018, 0x0F0D0C}, {0x2E1C1E, 0x100C0E}};
      lv_obj_set_style_bg_color(t, look ? HEX(BG[look][0]) : C_BG_TOP, 0);
      lv_obj_set_style_bg_grad_color(t, look ? HEX(BG[look][1]) : C_BG_BOT, 0);
      for (lv_obj_t* o : stars) show(o, night);
      for (lv_obj_t* o : {moonGlow, moonA}) show(o, night);
      show(cloudIcon, false); show(cloudLbl, false);
      show(gLed.line2, !compact);                 // program name only on the Pro by day
      lv_obj_set_style_text_font(gLed.value, &font_bc36, 0);
      setCol(gLed.value, look ? HEX(0xEDE8D8) : C_TEXT);
      setCol(gLed.line1, night ? C_SUB : C_TEXT); setCol(ledL2, night ? C_SUB : C_TEXT);
      lv_obj_set_width(pageTitle[P_LED], 170);     // wide enough for LIGHTS · SUNRISE without scrolling
      lv_obj_align(pageTitle[P_LED], LV_ALIGN_CENTER, 0, (compact ? 88 : 80) - 120);
      lv_obj_align(gLed.value, LV_ALIGN_CENTER, 0, (compact ? 118 : 127) - 120);
      lv_obj_align(gLed.line2, LV_ALIGN_CENTER, 0, 101 - 120);   // Pro by day: program name under the title
      setCol(gLed.gap, night ? C_MOONP : C_LBL);
    }
    auto row = [&](int i) -> String {
      const LedState& l = s.led[i];
      if (!l.configured) return "";
      if (!l.online) return "LED " + String(i + 1) + DOT + "offline";
      String r = "LED " + String(i + 1);
      if (night) { r += String(DOT) + "moon " + fmt(l.moon, 0) + "%"; return r; }
      bool dark = !((!isnan(l.white) && l.white > 0) || (!isnan(l.blue) && l.blue > 0));
      if (phase == 2 && dark && l.riseMin >= 0 && nowM < l.riseMin + l.offsetMin)
        return r + DOT + "on at " + hhmm(l.riseMin + l.offsetMin);
      if (phase == 3 && dark) r += String(DOT) + "off";
      else if (l.intensity >= 0) r += String(DOT) + String(l.intensity) + "%";
      if (phase == 3 && !dark && l.setMin >= 0) return r + DOT + "off " + hhmm(l.setMin + l.offsetMin);
      if (!isnan(l.tempC))  r += String(DOT) + fmt(l.tempC, 0) + "\xC2\xB0";
      return r;
    };
    setTxt(gLed.line1, row(0)); setTxt(ledL2, row(1));
    if (night) {
      bool moonOn = false; for (int i = 0; i < 2; i++) if (s.led[i].online && s.led[i].moonlight()) moonOn = true;
      pageTitleText[P_LED] = "LIGHTS" + String(DOT) + (moonOn ? "MOONLIGHT" : "NIGHT");
      pageTitleColor[P_LED] = C_MOONP;
      show(gLed.gap, true);
      gaugeValue(gLed, (int)(constrain(L->moon * 10.f, 0.f, 100.f) * 10), C_MOONP);   // moonlight tops out at 10%: 10% = full arc
      bool newMoon = !(L->moon > 0) && L->moonPct >= 0 && L->moonPct <= 2;   // moon channel off: nothing to light
      setTxt(gLed.value, moonOn ? "Moonlight" : newMoon ? "New moon" : "Night");   // moonlight hours over: just night
      // moon drawn to the lights' own phase: illumination % + waxing/waning from the phase name
      int pct = L->moonPct >= 0 ? L->moonPct : 50;
      String nm = L->moonName; nm.toLowerCase();
      bool waning = nm.indexOf("waning") >= 0 || nm.indexOf("last") >= 0;
      static int lastMoon = -1;
      int key = pct * 2 + (waning ? 1 : 0);
      if (key != lastMoon) { drawMoon(pct / 100.f, waning); lastMoon = key; }
      setTxt(gLed.gap, L->moonName.length() ? upper(L->moonName) + (L->moonPct >= 0 ? " " + String(L->moonPct) + "%" : String("")) : String(""));
    } else {
      int k1 = s.led[0].online ? s.led[0].kelvin : -1, k2 = s.led[1].online ? s.led[1].kelvin : -1;
      int kRing = k1 > 0 ? k1 : k2;                        // ring + title follow LED 1's live colour temperature
      lv_color_t kc = kRing > 0 ? kelvinColor(kRing) : C_LED;
      bool accl = s.led[0].acclimation || s.led[1].acclimation;
      setTxt(gLed.line2, L->online ? (L->program.length() ? L->program : L->mode) : (s.led[0].configured ? String("LEDs offline") : String("set LED IPs")));
      show(gLed.gap, true);
      if (phase) {
        lv_color_t pc = HEX(phase == 2 ? C_RISE_HEX : C_SET_HEX);
        pageTitleText[P_LED] = "LIGHTS" + String(DOT) + (phase == 2 ? "SUNRISE" : "SUNSET");
        pageTitleColor[P_LED] = pc;
        gaugeValue(gLed, (int)lroundf(phaseFrac * 1000), pc);   // time through the sunrise / sunset
        setTxt(gLed.value, phase == 2 ? "Sunrise" : "Sunset");
        setTxt(gLed.gap, accl ? String("ACCLIMATION ON") : String("STAGGERED" + String(DOT) + String(stagger) + " MIN"));
        setCol(gLed.gap, accl ? C_LBL : pc);
      } else {
        pageTitleText[P_LED] = "LIGHTS" + (L->online && L->mode.length() ? String(DOT) + (cloudsNow ? String("CLOUDS") : upper(L->mode)) : String(""));
        pageTitleColor[P_LED] = kc;
        gaugeValue(gLed, L->online && L->intensity >= 0 ? L->intensity * 10 : 0, kc);
        auto kfmt = [](int k) -> String { char b[16]; snprintf(b, sizeof b, k >= 1000 ? "%d,%03d K" : "%d K", k >= 1000 ? k / 1000 : k, k % 1000); return String(b); };
        setTxt(gLed.value, k1 > 0 ? kfmt(k1) : k2 > 0 ? kfmt(k2) : String("--"));
        // gap: acclimation notice wins; otherwise today's clouds (times from the light's schedule when it has them)
        static const char* KN[4] = {"NO CLOUDS", "LIGHT CLOUDS", "MEDIUM CLOUDS", "HEAVY CLOUDS"};
        String gap; lv_color_t gc = C_LBL;
        if (accl) gap = "ACCLIMATION ON";
        else if (!L->online || L->mode != "auto" || cloudKind < 0) gap = "";
        else if (cloudKind == 0) gap = KN[0];
        else if (L->cloudKind < 0 || L->cloudFrom < 0) gap = KN[cloudKind];
        else if (cloudsNow) { gap = "CLOUDS UNTIL " + hhmm(L->cloudTo + L->offsetMin); gc = C_SUB; }
        else gap = "CLOUDS " + hhmm(L->cloudFrom + L->offsetMin) + "\xE2\x80\x93" + hhmm(L->cloudTo + L->offsetMin);
        setTxt(gLed.gap, gap); setCol(gLed.gap, gc);
      }
    }
  }

  // ---- 14 Feeder (EHEIM autofeeder+) -----------------------------------------------
  if (s.feeder.configured) {
    const FeederState& f = s.feeder;
    int st = f.online ? f.levelState : -1;
    lv_color_t c = st == 2 ? C_ALARM : st == 1 ? C_WARN : st < 0 ? C_LBL : C_OK;
    uint32_t ch = st == 2 ? 0xFF4D4F : st == 1 ? 0xFFB020 : st < 0 ? 0x9A9FA8 : 0x3DDC97;
    static uint32_t lastCh = 0;
    if (ch != lastCh) { drawFeederIcon(ch); lv_obj_set_style_bg_color(fdGlow, lv_color_mix(c, HEX(0x161A1E), 60), 0); lastCh = ch; }
    String pct = f.online && f.levelPct >= 0 ? String(constrain(f.levelPct, 0, 100)) + "%" : String("");   // level above the time
    pageTitleText[P_FEED] = "FEEDER" + String(DOT) + (!f.online ? String("OFFLINE") : st == 2 ? String("EMPTY") : st == 5 ? String("MEASURING")
                          : st == 1 ? "LOW" + String(DOT) + pct : pct.length() ? pct : String("LEVEL OK"));
    pageTitleColor[P_FEED] = c;
    gaugeValue(gFeed, f.online && f.levelPct >= 0 ? constrain(f.levelPct, 0, 100) * 10 : 0, c);
    auto hm = [](int m) { char b[8]; snprintf(b, sizeof b, "%02d:%02d", (m / 60) % 24, m % 60); return String(b); };
    int nx = -1, inDays = 0, turns = 1, last = -1;
    bool any = haveTime && f.online && feederNext(f, tmv, nx, inDays, turns, last);
    static const char* WD[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    if (any) {
      setTxt(gFeed.value, hm(nx));
      setTxt(gFeed.line1, String(inDays == 0 ? "next feed" : inDays == 1 ? "tomorrow" : WD[(tmv.tm_wday + inDays) % 7]) + DOT + turns + (turns == 1 ? " turn" : " turns"));
    } else { setTxt(gFeed.value, "--"); setTxt(gFeed.line1, !f.online ? String("feeder offline") : String("no feeds set")); }
    setTxt(gFeed.line2, !f.online ? String("") : f.breakDay ? String("fasting day today") : last >= 0 ? "fed " + hm(last) + " today" : String("no feed yet today"));
    String times;
    for (int i = 0; i < f.nFeeds; i++) times += (i == 0 ? "" : i == f.nFeeds - 1 ? " & " : ", ") + hm(f.feedMin[i]);
    setTxt(gFeed.gap, f.online ? times + (times.length() ? " " : "") + feederDaysText(f.days) : String(""));
  }

  // ---- 12 Flow -----------------------------------------------------------------------
  {
    const WaveState* ws = s.wave[0].online && s.wave[0].schedCount ? &s.wave[0] : &s.wave[1];
    int minsNow = haveTime ? tmv.tm_hour * 60 + tmv.tm_min : -1;
    int nxt = -1, cur = (minsNow >= 0 && ws->schedCount) ? waveCurrentIndex(*ws, minsNow, &nxt) : -1;
    for (lv_obj_t* o : waveArrow) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    auto typeName = [](const String& t) -> String {
      if (t == "ra") return "RANDOM"; if (t == "un") return "CONSTANT"; if (t == "su") return "SURFACE";
      if (t == "st") return "STEP";   if (t == "gy") return "GYRE";     return upper(t);
    };
    if (cur >= 0) {
      const WaveInterval& wi = ws->sched[cur];
      pageTitleText[P_WAVE] = "FLOW" + String(DOT) + typeName(wi.type);
      setTxt(gWave.value, wi.name);
      bool fwdOnly = wi.direction == "fw" || wi.direction == "forward";
      bool revOnly = wi.direction == "bw" || wi.direction == "rw" || wi.direction == "reverse";
      bool split = !fwdOnly && !revOnly && wi.frt > 0 && wi.rrt > 0;
      auto deg = [](int f1000) { return -135.f + 270.f * f1000 / 1000.f; };
      if (split) {
        int sp = (int)lroundf(1000.f * wi.frt / (wi.frt + wi.rrt));
        arcSet(gWave.r, gWave.val, 0, sp - 11, C_FWD);           // small gap either side of the split
        arcSet(gWave.r, waveRev, sp + 11, 1000, C_REV);
        placeArrow(waveArrow[0], deg((sp - 11) / 2), true);
        placeArrow(waveArrow[1], deg((sp + 11 + 1000) / 2), false);
        setTxt(waveTiming, "#" + hexOf(C_FWD) + " " + String(wi.frt) + " min fwd#" + DOT + "#" + hexOf(C_REV) + " " + String(wi.rrt) + " min rev#");
        setTxt(gWave.line1, "fwd " + String(wi.fti) + "%" + DOT + "rev " + String(wi.rti) + "%");
      } else if (revOnly) {
        arcSet(gWave.r, gWave.val, 0, 0, C_FWD); arcSet(gWave.r, waveRev, 0, 1000, C_REV);
        for (int i = 0; i < 3; i++) placeArrow(waveArrow[i], deg(90 + i * 410), false);
        setTxt(waveTiming, "#" + hexOf(C_REV) + " reverse only#");
        setTxt(gWave.line1, "rev " + String(wi.rti >= 0 ? wi.rti : wi.fti) + "%");
      } else {                                                    // forward only (e.g. Feeding)
        arcSet(gWave.r, gWave.val, 0, 1000, C_FWD); arcSet(gWave.r, waveRev, 0, 0, C_REV);
        for (int i = 0; i < 3; i++) placeArrow(waveArrow[i], deg(90 + i * 410), true);
        setTxt(waveTiming, "#" + hexOf(C_FWD) + (fwdOnly ? String(" forward only#") : String(" alternating#")));
        setTxt(gWave.line1, "fwd " + String(wi.fti) + "%" + (fwdOnly || wi.rti < 0 ? String("") : String(DOT) + "rev " + String(wi.rti) + "%"));
      }
      if (nxt >= 0) { char b[40]; snprintf(b, sizeof b, "%s %02d:%02d", ws->sched[nxt].name.c_str(), ws->sched[nxt].st / 60, ws->sched[nxt].st % 60); setTxt(gWave.gap, upper(b)); }
      else setTxt(gWave.gap, "");
    } else {
      pageTitleText[P_WAVE] = "FLOW";
      setTxt(gWave.value, "--");
      arcSet(gWave.r, gWave.val, 0, 0, C_FWD); arcSet(gWave.r, waveRev, 0, 0, C_REV);
      setTxt(waveTiming, ws->online ? "waiting for schedule" : (s.wave[0].configured ? "offline" : "set ReefWave IPs"));
      setTxt(gWave.line1, ""); setTxt(gWave.gap, "");
    }
    String wr;
    bool both = s.wave[0].online && s.wave[1].online && s.wave[0].mode == "auto" && s.wave[1].mode == "auto";
    if (both) wr = "BOTH WAVES #" + hexOf(C_OK) + " AUTO#";
    else for (int i = 0; i < 2; i++) {
      const WaveState& w = s.wave[i];
      if (!w.configured) continue;
      if (wr.length()) wr += "  ";
      wr += "WAVE " + String(i + 1) + " " + (!w.online ? "#" + hexOf(C_ALARM) + " OFF#" : w.mode == "auto" ? "#" + hexOf(C_OK) + " AUTO#" : "#" + hexOf(C_WARN) + " " + upper(w.mode) + "#");
    }
    setTxt(waveRow, wr);
  }

  // ---- 13 System ----------------------------------------------------------------------
  {
    const DeviceMeta* devs[] = {&c, &a, &s.dose, &s.dose2, &m, &s.run, &s.power, &s.led[0], &s.led[1], &s.wave[0], &s.wave[1], &s.feeder};
    const char* names[] = {"CONTROL", "ATO", "DOSE", "DOSE 2", "MAT", "RUN", "POWER", "LED 1", "LED 2", "WAVE 1", "WAVE 2", "FEEDER"};
    const int ND = sizeof devs / sizeof devs[0];
    int cfgN = 0, onN = 0; String bad;
    for (int i = 0; i < ND; i++) if (devs[i]->configured) cfgN++;
    int segW = cfgN ? 1000 / cfgN : 1000, k = 0;
    for (int i = 0; i < ND; i++) {               // one ring segment per configured device
      bool cf = devs[i]->configured, on = devs[i]->online;
      if (!cf) { arcSet(sysRing, sysSeg[i], 0, 0, C_TRACK); continue; }
      arcSet(sysRing, sysSeg[i], k * segW + 6, (k + 1) * segW - 6, on ? C_OK : C_ALARM); k++;
      if (on) onN++; else bad += String(bad.length() ? ", " : "") + names[i];
    }
    setTxt(sysCount, String(onN) + "/" + String(cfgN));
    // firmware version under the title; when a newer one is published: "V2.0.30 Â· UPDATE 2.0.31" in green
    if (fwUpdateAvailable()) { setTxt(sysVer, "V" FW_VERSION " \xC2\xB7 UPDATE " + fwInfo().latest); setCol(sysVer, C_OK); }
    else { setTxt(sysVer, "V" FW_VERSION); setCol(sysVer, C_LBL); }
    setCol(sysCount, onN == cfgN ? C_TEXT : C_WARN);
    setCol(sysL2, s.internet >= 2 ? C_WARN : C_LBL);
    String rbOff = s.internet == 3 ? upper(s.cloudOffNames()) : String();
    setTxt(sysL2, !WiFi.isConnected() ? String("WI-FI NOT CONNECTED")
                : s.internet == 2 ? String("REEFBEAT CLOUD OFFLINE")
                : s.internet == 3 ? (rbOff.length() <= 9 ? "REEFBEAT OFF: " + rbOff : "REEFBEAT: " + String(s.cloudOffCount()) + " OFFLINE")
                : vpnUp() ? String("VPN HOME") + DOT + WiFi.SSID() + DOT + String(WiFi.RSSI()) + " DBM"
                : WiFi.localIP().toString() + DOT + String(WiFi.RSSI()) + " DBM");
    if (bad.length()) { setTxt(sysL3, "OFFLINE: " + bad); setCol(sysL3, C_ALARM); }
    else {
      uint32_t memK = heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024;      // fast memory Wi-Fi depends on
      setTxt(sysL3, "MEM " + String(memK) + "K");
      setCol(sysL3, memK < MEM_WARN_KB ? C_WARN : C_LBL);
    }
    {
      uint32_t h = millis() / 3600000UL;
      setTxt(sysL4, "UPTIME " + (h >= 24 ? String(h / 24) + "D " + String(h % 24) + "H" : String(h) + "H"));
      setCol(sysL4, C_LBL);
    }
#ifdef REEF_PRO
    // (Pro) a maintenance reminder due: its name and MAINTENANCE DUE in yellow, in place of memory and uptime
    if (!bad.length()) {
      std::vector<MaintItem> mv = maintSorted();
      int due = 0; for (const MaintItem& mi : mv) if (mi.dueIn <= 0) due++;
      if (due && maintClockOk()) {
        setTxt(sysL3, upper(mv[0].name)); setCol(sysL3, C_MAINT);
        setTxt(sysL4, due > 1 ? String(due) + " MAINTENANCE DUE" : String("MAINTENANCE DUE")); setCol(sysL4, C_MAINT);
      }
    }
#endif
#ifdef REEF_PRO
    {   // a routine is running: its countdowns take the place of the device count (back once it has ended)
      RoutineStatus rs = routineStatus();
      bool on = rs.active && !rs.timers.empty();
      show(sysCount, !on); show(sysL1, !on); show(sysL2, !on); show(sysVer, !on); show(sysRt, on);
      if (!on) { setTxt(sysL1, "devices online"); setCol(sysL1, C_SUB); }
      if (on) {
        auto clock = [](long s) -> String { char b[16]; if (s >= 3600) snprintf(b, sizeof b, "%ld:%02ld:%02ld", s / 3600, (s / 60) % 60, s % 60);
                                            else snprintf(b, sizeof b, "%ld:%02ld", s / 60, s % 60); return b; };
        setTxt(sysRtTitle, upper(rs.name));
        int row = 0; bool rest = false;
        for (const RoutineTimer& tm : rs.timers) {
          if (tm.kind == 1) { rest = true; continue; }       // no timer: covered by the line below
          if (row == 3) { rest = true; continue; }
          setTxt(sysRtName[row], upper(tm.names));
          setTxt(sysRtTime[row], tm.secs <= 0 ? String("coming back") : clock(tm.secs));
          row++;
        }
        for (int i = 0; i < 3; i++) { show(sysRtName[i], i < row); show(sysRtTime[i], i < row); }
        String fin = rs.hasReturn ? "FINISHED" : "RESUME";
        if (!row) {                                           // nothing timed (e.g. Water change): laid out like the normal dial -
          show(sysRt, false); show(sysCount, true); show(sysL1, true);   // big time running, routine name, what ends it
          setTxt(sysCount, clock(rs.runningS)); setCol(sysCount, C_TEXT);
          setTxt(sysL1, (rs.name.length() ? rs.name : String("Routine")) + " running"); setCol(sysL1, C_WARN);
          show(sysL2, false);                                  // (Finished is on the System controls, not on the dial)
        } else { setCol(sysRtTime[0], C_ATO); setCol(sysL1, C_SUB); }
        setTxt(sysRtMore, row && rest ? "REST UNTIL " + fin : String(""));
        show(sysRtMore, row && rest);
      }
    }
#endif
  }
}

bool uiSnapshot(int page, uint8_t* buf, uint32_t size) {
#ifdef REEF_PRO
  { lv_img_dsc_t d; return lv_snapshot_take_to_buf(lv_scr_act(), LV_IMG_CF_TRUE_COLOR, &d, buf, size) == LV_RES_OK; }
#endif
  if (page < 0 || page >= P_COUNT || size < 240 * 240 * 2) return false;
  lv_img_dsc_t dsc;
  return lv_snapshot_take_to_buf(tiles[page], LV_IMG_CF_TRUE_COLOR, &dsc, buf, size) == LV_RES_OK;
}
