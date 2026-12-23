// Reef Watch Pro shell: header, dial screens and full-size view around the Lite pages (see src/lite/ui.cpp).
// The Lite pages stay parked just off-screen (they keep updating there). Each dial is an image of its page,
// refreshed with lv_snapshot and drawn scaled with lv_img. The round buttons at the screen edges change dial screen (no swiping).
#include "maint.h"
#include "pro_shell.h"
#include "config.h"
#include "display.h"
#include "settings.h"
#include "reef_actions.h"
#include "routines.h"
void uiSetupText(const String& l1, const String& l2, const String& l3);   // src/lite/ui.cpp (Pro)
#include "controls.h"
#include "fw_update.h"
#include "feeder.h"
bool webUpdating();
#include "eventlog.h"
#include "history.h"
#include <WiFi.h>
#include <time.h>

LV_FONT_DECLARE(font_bc24);
LV_FONT_DECLARE(font_bc17);
LV_FONT_DECLARE(font_inter10);
LV_FONT_DECLARE(font_bc44);

#define HEX(h) lv_color_hex(h)
static const lv_color_t C_BG = HEX(0x0E1013), C_TEXT = HEX(0xF3F1EE), C_SUB = HEX(0xC9C5BE), C_LBL = HEX(0x9A9FA8);
static const lv_color_t C_OK = HEX(0x3DDC97), C_WARN = HEX(0xFFB020), C_ALARM = HEX(0xFF4D4F), C_PRO = HEX(0x2EC4B6);
static const lv_color_t C_DOT = HEX(0x4A4E56);

// ---- layout ----------------------------------------------------------------
#ifndef PRO_COLS
  #define PRO_COLS 3
  #define PRO_ROWS 2
#endif
static constexpr int HDR = 30, PAGE = 240, PARK_X = PRO_W + 20, MAXP = 16, MAXS = 4;
static constexpr int PER_SCREEN = PRO_COLS * PRO_ROWS;
// UiPage order: 0 Home, 1 Temp, 2 pH, 3 Sal, 4 ORP, 5 ATO, 6 Dose, 7 Dose2, 8 Mat, 9 Run, 10 Power, 11 Lights, 12 Flow, 13 System
// Screen 1 = water (probes and dosing), screen 2 = equipment. The System dial isn't in the grid: the
// SYSTEM button at the top right opens its view (routines, event log, version).
static const uint8_t ORDER1[] = { 1, 2, 3, 4, 6, 7 };              // temp, pH, salinity, ORP, ReefDose, (ReefDose 2)
static const uint8_t ORDER2[] = { 10, 11, 12, 9, 5, 8 };           // power, lights, flow, pumps, ATO, ReefMat
static const char* PAGE_NAME[] = { "Overview", "Temperature", "pH", "Salinity", "ORP", "ReefATO+", "ReefDose",
                                   "ReefDose 2", "ReefMat", "Pumps \xC2\xB7 ReefRun", "Power",
                                   "Lights \xC2\xB7 ReefLED", "Flow \xC2\xB7 ReefWave", "System", "Feeder" };

static lv_obj_t *grid, *hdrTime, *pill, *pillDot, *pillTxt, *hdrDev, *sysBtn, *sysArrow;
static lv_obj_t *backdrop, *fvTitle, *fvNote, *fvClose;
static lv_obj_t *evBtn, *evBtnTxt, *evBox;      // System view: Event log button and the list it shows
static lv_obj_t *refBtn;                        // ReefDose view: Refill button (4-part kits)
static bool s_evView = false;
// System view: Maintenance (the owner's reminders): button beside Event log, a scrolling list, a dial on the left
static lv_obj_t *mtBtn, *mtBtnTxt, *mtBox, *mtDial, *mtArc, *mtTop, *mtBig, *mtL1, *mtL2, *mtL3;
static bool s_mtView = false, s_pillMaint = false, s_mtFired = false;
static int s_mtHold = -1; static uint32_t s_mtHoldMs = 0, s_mtFilled = 0; static String s_mtSig;
static const lv_color_t C_MAINT = HEX(0xFFE04D);   // maintenance: yellow, so it isn't taken for a warning
static void mtSetView(bool on);
static lv_obj_t *wnBtn, *wnBox, *wnLbl;          // System view: What's new (release notes of a waiting update)
static bool s_wnView = false;
// Feeder (EHEIM autofeeder+): FEEDER button in the top bar, and its schedule view (days, up to 4 feeds, save)
static lv_obj_t *fdBtn, *fdIco, *fdTxt, *schBox, *schDay[7], *schRow[4], *schTime[4], *schTurn[4], *schAdd, *schSave, *schSaveTxt, *schWarn;
static bool s_schView = false;
static String s_fdFull = "FEEDER", s_fdShort;
static int s_schN = 0; static int16_t s_schMin[4]; static uint8_t s_schTurns[4]; static uint8_t s_schDays = 0x7F;
static uint32_t s_schHold = 0; static bool s_schFired = false;
static void schSetView(bool on);
static void schBuild(lv_obj_t* par);
static void fdBuild(lv_obj_t* scr);
static String s_wnShown;
static void sysHdr();
static uint32_t s_evFilled = 0;
// graph view (probe, power, ATO and dosing dials)
static lv_obj_t *grBox, *grChart, *grRange[3], *grRangeTxt[3], *grY[3], *grX[2], *grStat;
static lv_chart_series_t* grSer[8];
static int s_grRange = 24, s_grPage = -1;
static bool s_grView = false;
static uint32_t s_grFilled = 0;
static lv_obj_t* dotsUi[MAXS];
static lv_obj_t* navBtn[2];                          // screen buttons: [0] previous (left edge), [1] next (right edge)
static lv_obj_t* const* s_pages = nullptr;
static int s_count = 0, s_open = -1, s_screen = 0, s_screens = 1, s_rr = 0, s_alertScreen = -1;
static int8_t s_scr[MAXP];                       // screen each page is on (-1 = not shown)
static lv_obj_t* s_img[MAXP];
static lv_img_dsc_t s_dsc[MAXP];
static uint8_t* s_buf[MAXP];
static uint16_t s_zoom = 256;
static int16_t s_hx[MAXP], s_hy[MAXP];             // each dial's place on its own screen
// Alarms screen: shown only while something red needs you, after the normal screens (index s_screens).
// It holds just the dials with a red alarm; the same dial images are moved there and put back after.
static bool s_almOn = false;
static int8_t s_almPg[PRO_COLS * PRO_ROWS]; static int s_nAlm = 0;
static lv_obj_t* almLbl = nullptr;                  // ALARMS · 2 NEED YOU (above the dots)
static int totalScreens() { return s_screens + (s_almOn ? 1 : 0); }
static bool onAlarms() { return s_almOn && s_screen == s_screens; }
static bool inAlm(int p) { for (int i = 0; i < s_nAlm; i++) if (s_almPg[i] == p) return true; return false; }
static bool shown(int p) { return onAlarms() ? inAlm(p) : s_scr[p] == s_screen; }
static bool s_swiped = false;

static lv_obj_t* mkLabel(lv_obj_t* p, const lv_font_t* f, lv_color_t c, const char* t = "") {
  lv_obj_t* l = lv_label_create(p);
  lv_obj_set_style_text_font(l, f, 0); lv_obj_set_style_text_color(l, c, 0); lv_label_set_text(l, t);
  return l;
}
static void setTxt(lv_obj_t* l, const String& s) { if (strcmp(lv_label_get_text(l), s.c_str())) lv_label_set_text(l, s.c_str()); }
static String upper(String s) { s.toUpperCase(); return s; }

static void closeFull();

// ---- controls (full-size view, right-hand side) --------------------------------
// Up to 6 rows per page (see controls.cpp). Each row: name, state line and a pill button that has to
// be held (2 s, heater 5 s); the row fills up while it is held.
static constexpr int PG_SYS_ = 13, ROW_X = 420, ROW_W = 350, ROW_H = 54, ROW_Y0 = 64, ROW_GAP = 8;
struct RowUi { lv_obj_t *box, *fill, *name, *state, *pill, *pillTxt, *minus, *plus, *val, *chk, *chkBox, *chkMark; };
static RowUi s_row[CTL_MAX];
static CtlRow s_rows[CTL_MAX];
static int s_nRows = 0, s_holdRow = -1;
static bool s_fired = false;
static uint32_t s_holdStart = 0;
static lv_obj_t* actMsg;
static const ReefState* s_lastState = nullptr;

static lv_color_t toneCol(Tone t) {
  switch (t) { case Tone::Off: return C_WARN; case Tone::On: return C_OK; case Tone::Info: return HEX(0x5B8CFF);
               case Tone::Warn: return C_WARN; case Tone::Danger: return C_ALARM; default: return HEX(0x4A4E56); }
}
static void drawRow(int i) {
  RowUi& u = s_row[i]; const CtlRow& r = s_rows[i];
  setTxt(u.name, r.name); setTxt(u.state, r.state); setTxt(u.pillTxt, r.btn);
  // row shape: plain, with - amount + (narrow name, narrow pill), or with a tick box before the name
  bool step = r.kind == 1, chk = r.kind == 2;
  int nx = chk ? 50 : 14, nw = step ? 112 : ROW_W - 120 - (chk ? 36 : 0);
  lv_obj_set_pos(u.name, nx, 2); lv_obj_set_width(u.name, nw);
  lv_obj_set_pos(u.state, nx, 31); lv_obj_set_width(u.state, step ? 112 : nw);
  lv_obj_set_width(u.pill, step ? 70 : 92); lv_obj_align(u.pill, LV_ALIGN_RIGHT_MID, -10, 0);
  if (r.btn.length()) lv_obj_clear_flag(u.pill, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(u.pill, LV_OBJ_FLAG_HIDDEN);
  for (lv_obj_t* o : {u.minus, u.plus, u.val}) { if (step) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
  if (chk) lv_obj_clear_flag(u.chk, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(u.chk, LV_OBJ_FLAG_HIDDEN);
  if (step) setTxt(u.val, r.value);
  if (chk) {
    lv_obj_set_style_bg_opa(u.chkBox, r.checked ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    if (r.checked) lv_obj_clear_flag(u.chkMark, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(u.chkMark, LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_set_style_text_color(u.state, r.caution ? C_WARN : r.good ? C_OK : C_LBL, 0);
  lv_color_t c = r.enabled ? toneCol(r.tone) : HEX(0x4A4E56);
  lv_obj_set_style_border_color(u.pill, c, 0);
  lv_obj_set_style_text_color(u.pillTxt, c, 0);
  lv_obj_set_style_bg_color(u.fill, lv_color_mix(c, HEX(0x1D2026), 90), 0);
  if (i != s_holdRow) lv_obj_set_width(u.fill, 0);
}
static void refreshRows() {
  if (s_open < 0 || !s_lastState) return;
  s_nRows = controlsRows(s_open, *s_lastState, s_rows);
  for (int i = 0; i < CTL_MAX; i++) {
    if (i < (s_wnView ? min(s_nRows, 1) : s_nRows) && !s_evView && !s_grView && !s_schView && !s_mtView) { lv_obj_clear_flag(s_row[i].box, LV_OBJ_FLAG_HIDDEN); drawRow(i); }
    else lv_obj_add_flag(s_row[i].box, LV_OBJ_FLAG_HIDDEN);
  }
}
static void rowEvt(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  lv_event_code_t code = lv_event_get_code(e);
  if (i >= s_nRows) return;
  const CtlRow& r = s_rows[i];
  if (code == LV_EVENT_PRESSED) {
    if (!r.enabled || actionStatus().state == ActionState::Sending) return;
    s_holdRow = i; s_fired = false; s_holdStart = millis();
    setTxt(s_row[i].state, "Keep holding \xC2\xB7 release to cancel");
  } else if (code == LV_EVENT_PRESSING && s_holdRow == i && !s_fired) {
    uint32_t t = millis() - s_holdStart;
    lv_obj_set_width(s_row[i].fill, (lv_coord_t)min<uint32_t>(ROW_W, ROW_W * t / r.holdMs));
    if (t >= r.holdMs) {
      s_fired = true;
      bool ok = controlsFire(r.key);
      setTxt(s_row[i].state, ok ? String("Sending...") : "Not sent: " + controlsLastError());
    }
  } else if ((code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) && s_holdRow == i) {
    s_holdRow = -1;
    lv_obj_set_width(s_row[i].fill, 0);
    if (!s_fired) drawRow(i);
  }
}
// ---- event log view (System dial): newest first, scrolls ----------------------------------------
static void evFillPro() {
  lv_obj_clean(evBox);
  std::vector<EvEntry> v = evRecent(40);
  if (v.empty()) { lv_obj_t* l = mkLabel(evBox, &font_bc17, C_LBL, "Nothing logged yet"); (void)l; }
  for (const EvEntry& e : v) {
    lv_obj_t* r = lv_obj_create(evBox);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, ROW_W - 8, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_ver(r, 5, 0);
    lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(r, 1, 0); lv_obj_set_style_border_color(r, HEX(0x2A2D33), 0);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_flag(r, LV_OBJ_FLAG_EVENT_BUBBLE);
    String top = evTimeText(e.t); if (e.dev.length()) top += "  \xC2\xB7  " + e.dev; if (e.src) top += "  \xC2\xB7  Reef Watch";
    lv_obj_t* a = mkLabel(r, &font_bc17, C_LBL, top.c_str()); lv_obj_set_pos(a, 4, 0);
    String txt = e.text; if (e.count > 1) txt += "  (x" + String(e.count) + ")";
    lv_obj_t* b = mkLabel(r, &font_bc17, C_TEXT, txt.c_str());
    bool alarm = e.type == EV_ALERT && e.text.startsWith("ALARM"), warn = e.type == EV_ALERT || e.text.indexOf("switched off") >= 0 || e.text.indexOf("FAILED") >= 0;
    lv_obj_set_style_text_color(b, alarm ? C_ALARM : warn ? C_WARN : e.type == EV_CLEAR ? C_OK : C_TEXT, 0);
    lv_obj_set_width(b, ROW_W - 16); lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(b, 4, 22);
  }
  s_evFilled = millis();
}
static void evSetView(bool on) {
  if (on && s_mtView) mtSetView(false);
  s_evView = on;
  if (on && s_wnView) { s_wnView = false; lv_obj_add_flag(wnBox, LV_OBJ_FLAG_HIDDEN); }
  setTxt(evBtnTxt, on ? "Controls" : "Event log");
  if (on) { lv_obj_clear_flag(evBox, LV_OBJ_FLAG_HIDDEN); evFillPro(); lv_obj_scroll_to_y(evBox, 0, LV_ANIM_OFF);
            setTxt(actMsg, ""); setTxt(fvNote, "Newest first \xC2\xB7 scroll for more \xC2\xB7 full log on the settings page"); }
  else    { lv_obj_add_flag(evBox, LV_OBJ_FLAG_HIDDEN); setTxt(fvNote, "Hold a button to confirm \xC2\xB7 tap outside to go back"); }
  sysHdr(); refreshRows();
}

// ---- What's new (System view, while an update is waiting): the notes of every newer version -------------
static void wnFill() {
  const FwInfo& f = fwInfo();
  if (f.notes == s_wnShown) return;
  s_wnShown = f.notes;
  String out, n = f.notes; n.replace("#", "");
  int a = 0;
  while (a <= (int)n.length()) {                    // "Version x.y.z" lines in green, the rest as they are
    int b = n.indexOf('\n', a); if (b < 0) b = n.length();
    String line = n.substring(a, b);
    if (line.startsWith("Version ")) out += (out.length() ? "\n\n" : "") + String("#3DDC97 ") + line + "#";
    else out += "\n" + line;
    a = b + 1;
  }
  lv_label_set_text(wnLbl, out.length() ? out.c_str() : "No notes for this version");
  lv_obj_scroll_to_y(wnBox, 0, LV_ANIM_OFF);
}
static void wnSetView(bool on) {
  s_wnView = on;
  if (on) { s_evView = false; lv_obj_add_flag(evBox, LV_OBJ_FLAG_HIDDEN); s_wnShown = "\x01"; wnFill();
            lv_obj_clear_flag(wnBox, LV_OBJ_FLAG_HIDDEN); setTxt(actMsg, "");
            setTxt(fvNote, "Hold Update firmware to install \xC2\xB7 Routines to go back"); }
  else    { lv_obj_add_flag(wnBox, LV_OBJ_FLAG_HIDDEN); setTxt(fvNote, "Hold a button to confirm \xC2\xB7 tap outside to go back"); }
  sysHdr(); refreshRows();
}
static void wnBtnEvt(lv_event_t*) { if (s_holdRow < 0) wnSetView(true); }
// System view header: title and buttons for the view showing (What's new / controls / event log)
static void sysHdr() {
  if (s_open != PG_SYS_) { lv_obj_add_flag(wnBtn, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(mtBtn, LV_OBJ_FLAG_HIDDEN); lv_obj_set_width(fvTitle, 196); return; }
  bool upd = fwUpdateAvailable() || fwInfo().state == FwState::Downloading || fwInfo().state == FwState::Preparing;
  setTxt(fvTitle, s_wnView ? "WHAT'S NEW" : s_evView ? "EVENT LOG" : s_mtView ? "MAINTENANCE" : "SYSTEM");
  if (s_wnView || s_evView || s_mtView || !upd) lv_obj_add_flag(wnBtn, LV_OBJ_FLAG_HIDDEN); else lv_obj_clear_flag(wnBtn, LV_OBJ_FLAG_HIDDEN);
  bool shortLog = !s_wnView && !s_evView && !s_mtView && upd;   // room for What's new beside it
  // Maintenance button: on the routines page only, and not while What's new needs the room
  bool mt = !s_wnView && !s_evView && !s_mtView && !upd;
  if (mt) {
    int due = maintDueCount();
    lv_color_t c = due ? C_MAINT : HEX(0x5B8CFF);
    setTxt(mtBtnTxt, due ? "Maintenance \xC2\xB7 " + String(due) : String("Maintenance"));
    lv_obj_set_style_text_color(mtBtnTxt, c, 0); lv_obj_set_style_border_color(mtBtn, c, 0);
    lv_obj_clear_flag(mtBtn, LV_OBJ_FLAG_HIDDEN);
  } else lv_obj_add_flag(mtBtn, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_width(fvTitle, mt ? 72 : 196);
  setTxt(evBtnTxt, s_wnView ? "Routines" : (s_evView || s_mtView) ? "Controls" : shortLog ? "Log" : "Event log");
  lv_obj_set_width(evBtn, shortLog ? 64 : 104); lv_obj_set_x(evBtn, shortLog ? 660 : 620);
}


// ---- Maintenance view (System): the reminders, soonest due first; hold a row 2 s when the job is done ----
static std::vector<int> s_mtIdx;                 // row -> stored index
static void mtRowEvt(lv_event_t* e) {
  int row = (int)(intptr_t)lv_event_get_user_data(e);
  lv_obj_t* box = lv_event_get_current_target(e);
  lv_obj_t* fill = lv_obj_get_child(box, 0);
  lv_obj_t* state = lv_obj_get_child(box, 2);
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_PRESSED) {
    if (!maintClockOk()) { setTxt(state, "Clock not set yet - try again shortly"); return; }
    s_mtHold = row; s_mtFired = false; s_mtHoldMs = millis();
    setTxt(state, "Keep holding \xC2\xB7 release to cancel");
  } else if (code == LV_EVENT_PRESSING && s_mtHold == row && !s_mtFired) {
    uint32_t t = millis() - s_mtHoldMs;
    lv_obj_set_width(fill, (lv_coord_t)min<uint32_t>(ROW_W - 8, (ROW_W - 8) * t / 2000));
    if (t >= 2000) {
      s_mtFired = true;
      bool ok = row < (int)s_mtIdx.size() && maintDone(s_mtIdx[row]);
      setTxt(state, ok ? String("Done \xC2\xB7 countdown restarted") : String("Not saved"));
    }
  } else if ((code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) && s_mtHold == row) {
    s_mtHold = -1;
    lv_obj_set_width(fill, 0);
    if (s_mtFired) s_mtSig = "";                  // re-sort on the next refresh (it has moved down the list)
    s_mtFilled = s_mtFired ? millis() - 58000 : 0; // refresh in 2 s so "Done" can be read, or now
  }
}
static void mtFill() {
  if (s_mtHold >= 0) return;                       // never rebuild under a finger
  std::vector<int> idx; std::vector<MaintItem> v = maintSorted(&idx);
  bool clk = maintClockOk();
  int due = 0; for (const MaintItem& m : v) if (clk && m.dueIn <= 0) due++;
  // the dial on the left
  lv_color_t dc = due ? C_MAINT : v.empty() ? C_LBL : C_OK;
  lv_obj_set_style_arc_color(mtArc, dc, LV_PART_INDICATOR);
  lv_arc_set_value(mtArc, v.empty() ? 0 : 1000);
  lv_obj_set_style_text_color(mtTop, dc, 0);
  if (v.empty())   { setTxt(mtBig, "--"); setTxt(mtL1, "no reminders yet"); setTxt(mtL2, "add them on the settings page"); }
  else if (!clk)   { setTxt(mtBig, "--"); setTxt(mtL1, "clock not set yet"); setTxt(mtL2, ""); }
  else if (due)    { setTxt(mtBig, String(due) + " due"); setTxt(mtL1, v[0].name);
                     setTxt(mtL2, due < (int)v.size() ? "next: " + v[due].name + " \xC2\xB7 " + String(v[due].dueIn) + " d" : String("")); }
  else             { setTxt(mtBig, String(v[0].dueIn) + " d"); setTxt(mtL1, "next: " + v[0].name); setTxt(mtL2, "nothing due"); }
  setTxt(mtL3, String(v.size()) + (v.size() == 1 ? " REMINDER" : " REMINDERS"));
  // the list: rebuilt when something changed, otherwise just the texts
  String sig; for (size_t k = 0; k < v.size(); k++) sig += String(idx[k]) + v[k].name + "|" + String(v[k].dueIn) + "|" + maintEveryText(v[k]) + ";";
  s_mtFilled = millis();
  if (sig == s_mtSig) return;
  s_mtSig = sig; s_mtIdx = idx;
  lv_obj_clean(mtBox);
  if (v.empty()) {
    lv_obj_t* l = mkLabel(mtBox, &font_bc17, C_LBL, "No maintenance reminders yet.\nAdd your own on the settings page\n(Alerts \xC2\xB7 Maintenance reminders), for example\ncleaning a pump every 6 months.");
    lv_obj_set_width(l, ROW_W - 8); lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    return;
  }
  for (size_t k = 0; k < v.size(); k++) {
    bool isDue = clk && v[k].dueIn <= 0;
    lv_color_t c = isDue ? C_MAINT : C_OK;
    lv_obj_t* b = lv_obj_create(mtBox);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, ROW_W - 8, ROW_H);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_bg_color(b, HEX(0x1D2026), 0); lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, 1, 0); lv_obj_set_style_border_color(b, HEX(0x2A2D33), 0);
    lv_obj_set_style_clip_corner(b, true, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(b, mtRowEvt, LV_EVENT_ALL, (void*)(intptr_t)k);
    lv_obj_t* fill = lv_obj_create(b);            // child 0: the hold progress
    lv_obj_remove_style_all(fill);
    lv_obj_set_size(fill, 0, ROW_H);
    lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(fill, lv_color_mix(c, HEX(0x1D2026), 90), 0);
    lv_obj_clear_flag(fill, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* nm = mkLabel(b, &font_bc24, C_TEXT, v[k].name.c_str());   // child 1
    lv_obj_set_width(nm, ROW_W - 150); lv_label_set_long_mode(nm, LV_LABEL_LONG_DOT); lv_obj_set_pos(nm, 14, 2);
    String st = clk ? maintDueText(v[k].dueIn) + " \xC2\xB7 " + maintEveryText(v[k]) : maintEveryText(v[k]);
    lv_obj_t* sl = mkLabel(b, &font_bc17, isDue ? C_MAINT : C_LBL, st.c_str());   // child 2
    lv_obj_set_width(sl, ROW_W - 150); lv_label_set_long_mode(sl, LV_LABEL_LONG_DOT); lv_obj_set_pos(sl, 14, 31);
    lv_obj_t* pl = lv_obj_create(b);
    lv_obj_remove_style_all(pl);
    lv_obj_set_size(pl, 120, 30); lv_obj_align(pl, LV_ALIGN_RIGHT_MID, -10, 0);
    lv_obj_set_style_radius(pl, 15, 0); lv_obj_set_style_border_width(pl, 2, 0); lv_obj_set_style_border_color(pl, c, 0);
    lv_obj_clear_flag(pl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* pt = mkLabel(pl, &font_bc17, c, "Hold to reset"); lv_obj_center(pt);
  }
}
static void mtSetView(bool on) {
  s_mtView = on;
  if (on) {
    s_evView = false; lv_obj_add_flag(evBox, LV_OBJ_FLAG_HIDDEN);
    s_wnView = false; lv_obj_add_flag(wnBox, LV_OBJ_FLAG_HIDDEN);
    s_mtSig = ""; mtFill();
    lv_obj_clear_flag(mtBox, LV_OBJ_FLAG_HIDDEN); lv_obj_scroll_to_y(mtBox, 0, LV_ANIM_OFF);
    lv_obj_clear_flag(mtDial, LV_OBJ_FLAG_HIDDEN); lv_obj_move_foreground(mtDial);
    setTxt(actMsg, "");
    setTxt(fvNote, "Hold a row 2 s once the job is done \xC2\xB7 swipe up for more");
  } else {
    lv_obj_add_flag(mtBox, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(mtDial, LV_OBJ_FLAG_HIDDEN);
    s_mtHold = -1;
    setTxt(fvNote, "Hold a button to confirm \xC2\xB7 tap outside to go back");
  }
  sysHdr(); refreshRows();
}
static void mtBtnEvt(lv_event_t*) { if (s_holdRow < 0) mtSetView(true); }
static void mtBuild(lv_obj_t* par) {
  mtBtn = lv_obj_create(par);                       // left of Event log, on the System view
  lv_obj_remove_style_all(mtBtn);
  lv_obj_set_size(mtBtn, 118, 30); lv_obj_set_pos(mtBtn, 498, 22);
  lv_obj_set_style_radius(mtBtn, 15, 0);
  lv_obj_set_style_border_width(mtBtn, 2, 0); lv_obj_set_style_border_color(mtBtn, HEX(0x5B8CFF), 0);
  lv_obj_add_flag(mtBtn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(mtBtn, mtBtnEvt, LV_EVENT_CLICKED, nullptr);
  mtBtnTxt = mkLabel(mtBtn, &font_bc17, HEX(0x5B8CFF), "Maintenance"); lv_obj_center(mtBtnTxt);
  lv_obj_add_flag(mtBtn, LV_OBJ_FLAG_HIDDEN);
  mtBox = lv_obj_create(par);                       // the list: one row per reminder, scrolls
  lv_obj_remove_style_all(mtBox);
  lv_obj_set_size(mtBox, ROW_W + 6, 380); lv_obj_set_pos(mtBox, ROW_X, ROW_Y0);
  lv_obj_set_flex_flow(mtBox, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(mtBox, ROW_GAP, 0);
  lv_obj_set_scroll_dir(mtBox, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(mtBox, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_bg_color(mtBox, HEX(0x5A6268), LV_PART_SCROLLBAR); lv_obj_set_style_bg_opa(mtBox, LV_OPA_COVER, LV_PART_SCROLLBAR);
  lv_obj_set_style_width(mtBox, 4, LV_PART_SCROLLBAR);
  lv_obj_add_flag(mtBox, LV_OBJ_FLAG_HIDDEN);
  // the dial: laid over the System dial while the list shows
  mtDial = lv_obj_create(par);
  lv_obj_remove_style_all(mtDial);
  lv_obj_set_size(mtDial, PAGE, PAGE); lv_obj_set_pos(mtDial, 200 - PAGE / 2, HDR + (PRO_H - HDR) / 2 - PAGE / 2);
  lv_obj_set_style_radius(mtDial, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(mtDial, HEX(0x16191D), 0); lv_obj_set_style_bg_opa(mtDial, LV_OPA_COVER, 0);
  lv_obj_clear_flag(mtDial, LV_OBJ_FLAG_SCROLLABLE); lv_obj_clear_flag(mtDial, LV_OBJ_FLAG_CLICKABLE);
  mtArc = lv_arc_create(mtDial);
  lv_obj_set_size(mtArc, PAGE - 24, PAGE - 24); lv_obj_center(mtArc);
  lv_arc_set_bg_angles(mtArc, 135, 45); lv_arc_set_range(mtArc, 0, 1000); lv_arc_set_value(mtArc, 0);
  lv_obj_remove_style(mtArc, nullptr, LV_PART_KNOB); lv_obj_clear_flag(mtArc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(mtArc, 12, LV_PART_MAIN); lv_obj_set_style_arc_width(mtArc, 12, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(mtArc, HEX(0x2A2D33), LV_PART_MAIN);
  auto lbl = [&](const lv_font_t* f, lv_color_t c, int y) { lv_obj_t* l = mkLabel(mtDial, f, c, "");
    lv_obj_set_width(l, PAGE - 50); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y); return l; };
  mtTop = lbl(&font_inter10, C_MAINT, 64); lv_obj_set_style_text_letter_space(mtTop, 1, 0); setTxt(mtTop, "MAINTENANCE");
  mtBig = lbl(&font_bc44, C_TEXT, 82);
  mtL1  = lbl(&font_bc17, C_SUB, 134);
  mtL2  = lbl(&font_bc17, C_SUB, 156);
  mtL3  = lbl(&font_inter10, C_LBL, 188); lv_obj_set_style_text_letter_space(mtL3, 1, 0);
  lv_obj_add_flag(mtDial, LV_OBJ_FLAG_HIDDEN);
}

// ---- graph view: the dial's history next to it -------------------------------------------------------
static int grMetric(int p) {                    // page -> line metric, -1 = daily bars, -2 = no graph
  switch (p) { case 1: return HM_TEMP; case 2: return HM_PH; case 3: return HM_SAL; case 4: return HM_ORP; case 10: return HM_POWER;
               case 5: case 6: case 7: return -1; default: return -2; }
}
static const uint32_t HEAD_COL[8] = {0x3FC1E8, 0x62D26F, 0xC86BD6, 0xFF5A6E, 0xF2C14E, 0x9B8CFF, 0xFF7A59, 0xB6E35A};
static String fmtF(float v, int dp) { return isnan(v) ? String("--") : String(v, dp); }
static void grFill() {
  int p = s_grPage, m = grMetric(p);
  for (int i = 0; i < 8; i++) if (grSer[i]) { lv_chart_remove_series(grChart, grSer[i]); grSer[i] = nullptr; }
  for (int i = 0; i < 3; i++) {
    bool on = (m >= 0 && ((i == 0 && s_grRange == 24) || (i == 1 && s_grRange == 168) || (i == 2 && s_grRange == 720)));
    lv_obj_set_style_bg_opa(grRange[i], on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_color(grRangeTxt[i], on ? HEX(0x0B1012) : C_LBL, 0);
    if (m >= 0) lv_obj_clear_flag(grRange[i], LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(grRange[i], LV_OBJ_FLAG_HIDDEN);
  }
  float lo = INFINITY, hi = -INFINITY; double sum = 0; int cnt = 0;
  int dp = 0; float k = 1;
  std::vector<HistSeries> sets; std::vector<uint32_t> cols;
  if (m >= 0) {
    sets.push_back(histSeries((HistMetric)m, s_grRange, 120));
    static const uint32_t MC[5] = {0xFF7A59, 0x9B8CFF, 0x3FC1E8, 0xB6E35A, 0xF2C14E};
    cols.push_back(MC[m]); dp = histDecimals((HistMetric)m);
    lv_chart_set_type(grChart, LV_CHART_TYPE_LINE);
  } else {
    lv_chart_set_type(grChart, LV_CHART_TYPE_BAR);
    if (p == 5) { HistSeries a = histDaily(0, 14); for (float& v : a.v) v /= 1000.f; sets.push_back(a); cols.push_back(0x5B8CFF); dp = 1; }
    else { int base = p == 7 ? 5 : 1; const DoseState& ds = p == 7 ? s_lastState->dose2 : s_lastState->dose;
           for (int h = 0; h < 4; h++) if (ds.heads[h].present) { sets.push_back(histDaily(base + h, 14)); cols.push_back(HEAD_COL[(base - 1) + h]); }
           dp = 1; }
  }
  for (auto& hs : sets) for (float v : hs.v) if (!isnan(v)) { lo = min(lo, v); hi = max(hi, v); sum += v; cnt++; }
  if (!cnt) { lo = 0; hi = 1; }
  if (m < 0) lo = 0;
  float minSpan = 4 * powf(10, -dp);                        // e.g. 0.004 SG, 0.4 C: small wobbles stay small
  if (hi - lo < minSpan) { if (m >= 0) { float c = (hi + lo) / 2; lo = c - minSpan / 2; hi = c + minSpan / 2; } else hi = lo + minSpan; }
  float pad = (hi - lo) * 0.1f; if (m >= 0) lo -= pad; hi += pad;
  k = powf(10, dp + 1);                                     // chart works in whole numbers
  int n = sets.empty() ? 0 : sets[0].v.size();
  lv_chart_set_point_count(grChart, max(n, 2));
  lv_chart_set_range(grChart, LV_CHART_AXIS_PRIMARY_Y, (lv_coord_t)floorf(lo * k), (lv_coord_t)ceilf(hi * k));
  for (size_t si = 0; si < sets.size() && si < 8; si++) {
    grSer[si] = lv_chart_add_series(grChart, lv_color_hex(cols[si]), LV_CHART_AXIS_PRIMARY_Y);
    for (int i = 0; i < n; i++) { float v = sets[si].v[i]; grSer[si]->y_points[i] = isnan(v) ? LV_CHART_POINT_NONE : (lv_coord_t)lroundf(v * k); }
  }
  lv_chart_refresh(grChart);
  for (int i = 0; i < 3; i++) setTxt(grY[i], fmtF(hi - (hi - lo) * i / 2, dp));
  if (m >= 0) { setTxt(grX[0], s_grRange == 24 ? "24 h ago" : s_grRange == 168 ? "7 days ago" : "30 days ago"); setTxt(grX[1], "now"); }
  else { setTxt(grX[0], "14 days ago"); setTxt(grX[1], "today"); }
  String st;
  if (m >= 0) st = cnt ? "min " + fmtF(lo + pad, dp) + "  \xC2\xB7  avg " + fmtF(sum / cnt, dp) + "  \xC2\xB7  max " + fmtF(hi - pad, dp) + "  " + histUnit((HistMetric)m) : String("No readings yet - the graph fills as readings come in");
  else if (p == 5) st = cnt ? "Top-up per day (litres)  \xC2\xB7  avg " + fmtF(sum / cnt, 1) + " L" : String("No data yet - one bar is added each day");
  else { st = "Dosed per day (ml): "; const DoseState& ds = p == 7 ? s_lastState->dose2 : s_lastState->dose; bool f = true;
         int base = p == 7 ? 4 : 0; char hx[8];
         for (int h = 0; h < 4; h++) if (ds.heads[h].present) { snprintf(hx, sizeof hx, "%06X", (unsigned)HEAD_COL[base + h]);
           st += String(f ? "" : "  ") + "#" + hx + " " + (ds.heads[h].name.length() ? ds.heads[h].name : "Head " + String(h + 1)) + "#"; f = false; } }
  setTxt(grStat, st);
  s_grFilled = millis();
}
static void grSetView(bool on) {
  s_grView = on;
  setTxt(evBtnTxt, on ? "Controls" : "Graph");
  if (on) { s_grPage = s_open; lv_obj_clear_flag(grBox, LV_OBJ_FLAG_HIDDEN); grFill(); setTxt(actMsg, "");
            setTxt(fvNote, grMetric(s_open) >= 0 ? "Tap 24 h / 7 days / 30 days \xC2\xB7 more on the settings page (Graphs)" : "Last 14 days \xC2\xB7 30 days on the settings page (Graphs)"); }
  else    { lv_obj_add_flag(grBox, LV_OBJ_FLAG_HIDDEN); setTxt(fvNote, "Hold a button to confirm \xC2\xB7 tap outside to go back"); }
  refreshRows();
}
static void grRangeEvt(lv_event_t* e) { int i = (int)(intptr_t)lv_event_get_user_data(e); s_grRange = i == 0 ? 24 : i == 1 ? 168 : 720; grFill(); }
static void grBuild(lv_obj_t* parent) {
  grBox = lv_obj_create(parent);
  lv_obj_remove_style_all(grBox);
  lv_obj_set_size(grBox, ROW_W, 372); lv_obj_set_pos(grBox, ROW_X, ROW_Y0);
  lv_obj_clear_flag(grBox, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(grBox, LV_OBJ_FLAG_CLICKABLE);              // taps on the graph don't close the view
  static const char* RT[3] = {"24 h", "7 days", "30 days"};
  for (int i = 0; i < 3; i++) {
    grRange[i] = lv_obj_create(grBox);
    lv_obj_remove_style_all(grRange[i]);
    lv_obj_set_size(grRange[i], 100, 32); lv_obj_set_pos(grRange[i], 8 + i * 112, 0);
    lv_obj_set_style_radius(grRange[i], 16, 0);
    lv_obj_set_style_bg_color(grRange[i], C_OK, 0);
    lv_obj_set_style_border_width(grRange[i], 1, 0); lv_obj_set_style_border_color(grRange[i], HEX(0x2A2D33), 0);
    lv_obj_add_flag(grRange[i], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(grRange[i], grRangeEvt, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    grRangeTxt[i] = mkLabel(grRange[i], &font_bc17, C_LBL, RT[i]); lv_obj_center(grRangeTxt[i]);
  }
  grChart = lv_chart_create(grBox);
  lv_obj_set_size(grChart, ROW_W - 60, 250); lv_obj_set_pos(grChart, 56, 48);
  lv_obj_set_style_bg_opa(grChart, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(grChart, 0, 0);
  lv_obj_set_style_pad_all(grChart, 0, 0);
  lv_obj_set_style_line_color(grChart, HEX(0x2A2D33), LV_PART_MAIN);
  lv_obj_set_style_line_width(grChart, 2, LV_PART_ITEMS);
  lv_obj_set_style_size(grChart, 0, LV_PART_INDICATOR);       // no dots on the line
  lv_obj_set_style_pad_column(grChart, 4, LV_PART_MAIN);     // gap between days
  lv_obj_set_style_pad_column(grChart, 0, LV_PART_ITEMS);    // bars of one day side by side
  lv_chart_set_div_line_count(grChart, 3, 0);
  lv_obj_clear_flag(grChart, LV_OBJ_FLAG_CLICKABLE);
  for (int i = 0; i < 8; i++) grSer[i] = nullptr;
  for (int i = 0; i < 3; i++) { grY[i] = mkLabel(grBox, &font_bc17, C_LBL, ""); lv_obj_set_pos(grY[i], 0, 48 + i * 125 - (i ? (i == 2 ? 20 : 10) : 0)); }
  grX[0] = mkLabel(grBox, &font_bc17, C_LBL, ""); lv_obj_set_pos(grX[0], 56, 302);
  grX[1] = mkLabel(grBox, &font_bc17, C_LBL, ""); lv_obj_align(grX[1], LV_ALIGN_TOP_RIGHT, -4, 302);
  grStat = mkLabel(grBox, &font_bc17, C_TEXT, ""); lv_obj_set_width(grStat, ROW_W - 8);
  lv_label_set_long_mode(grStat, LV_LABEL_LONG_WRAP); lv_obj_set_pos(grStat, 4, 330);
  lv_label_set_recolor(grStat, true);
  lv_obj_add_flag(grBox, LV_OBJ_FLAG_HIDDEN);
}
// Refill (ReefDose on the 4-part program): the kit rows replace the dose rows, the Graph button becomes Back
static void refShow() {
  bool has = s_open >= 0 && s_lastState && controlsHasRefill(s_open, *s_lastState) && !s_grView && !controlsRefill();
  if (has) lv_obj_clear_flag(refBtn, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(refBtn, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_width(fvTitle, has ? 98 : 196);
}
static void refSetView(bool on) {
  controlsSetRefill(on);
  setTxt(fvTitle, on ? String("REFILL") : upper(PAGE_NAME[s_open < 15 ? s_open : 0]));
  setTxt(evBtnTxt, on ? "Back" : "Graph");
  setTxt(actMsg, ""); setTxt(fvNote, "Hold a button to confirm \xC2\xB7 tap outside to go back");
  refShow(); refreshRows();
}
static void refBtnEvt(lv_event_t*) { if (s_holdRow < 0) refSetView(true); }
static void evBtnEvt(lv_event_t*) {
  if (controlsRefill()) { refSetView(false); return; }
  if (s_open == PG_FEED) { schSetView(!s_schView); return; }
  if (s_open == PG_SYS_ && s_mtView) mtSetView(false);
  else if (s_open == PG_SYS_ && s_wnView) wnSetView(false);
  else if (s_open == PG_SYS_) evSetView(!s_evView); else { grSetView(!s_grView); refShow(); }
}

// - / + and the tick box: change the amount / ratio on the Pro itself, no hold needed
static void stepEvt(lv_event_t* e) {
  int v = (int)(intptr_t)lv_event_get_user_data(e); int i = v / 10, dir = (v % 10) ? 1 : -1;
  if (i >= s_nRows || s_holdRow >= 0) return;
  controlsStep(s_rows[i].key, dir); refreshRows();
}
static void chkEvt(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i >= s_nRows || s_holdRow >= 0) return;
  controlsToggle(s_rows[i].key); refreshRows();
}
static lv_obj_t* mkStepBtn(lv_obj_t* box, int x, const char* txt, int ud) {
  lv_obj_t* b = lv_obj_create(box);
  lv_obj_remove_style_all(b);
  lv_obj_set_size(b, 34, 34);
  lv_obj_set_pos(b, x, (ROW_H - 34) / 2);
  lv_obj_set_style_radius(b, 17, 0);
  lv_obj_set_style_bg_color(b, HEX(0x2A2D33), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(b, HEX(0x3A3E46), LV_STATE_PRESSED);
  lv_obj_set_ext_click_area(b, 6);
  lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(b, stepEvt, LV_EVENT_CLICKED, (void*)(intptr_t)ud);
  lv_obj_t* l = mkLabel(b, &font_bc24, C_TEXT, txt); lv_obj_center(l);
  return b;
}
static void buildActions(lv_obj_t* parent) {
  for (int i = 0; i < CTL_MAX; i++) {
    RowUi& u = s_row[i];
    u.box = lv_obj_create(parent);
    lv_obj_remove_style_all(u.box);
    lv_obj_set_size(u.box, ROW_W, ROW_H);
    lv_obj_set_pos(u.box, ROW_X, ROW_Y0 + i * (ROW_H + ROW_GAP));
    lv_obj_set_style_radius(u.box, 10, 0);
    lv_obj_set_style_bg_color(u.box, HEX(0x1D2026), 0);
    lv_obj_set_style_bg_opa(u.box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(u.box, 1, 0);
    lv_obj_set_style_border_color(u.box, HEX(0x2A2D33), 0);
    lv_obj_set_style_clip_corner(u.box, true, 0);
    lv_obj_clear_flag(u.box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(u.box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(u.box, rowEvt, LV_EVENT_ALL, (void*)(intptr_t)i);
    u.fill = lv_obj_create(u.box);
    lv_obj_remove_style_all(u.fill);
    lv_obj_set_size(u.fill, 0, ROW_H);
    lv_obj_set_style_bg_opa(u.fill, LV_OPA_COVER, 0);
    lv_obj_clear_flag(u.fill, LV_OBJ_FLAG_CLICKABLE);
    u.name = mkLabel(u.box, &font_bc24, C_TEXT, "");
    lv_obj_set_width(u.name, ROW_W - 120);           // stops short of the button
    lv_label_set_long_mode(u.name, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(u.name, 14, 2);
    u.state = mkLabel(u.box, &font_bc17, C_LBL, "");
    lv_obj_set_width(u.state, ROW_W - 120);          // stops short of the button
    lv_label_set_long_mode(u.state, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(u.state, 14, 31);
    u.pill = lv_obj_create(u.box);
    lv_obj_remove_style_all(u.pill);
    lv_obj_set_size(u.pill, 92, 30);
    lv_obj_align(u.pill, LV_ALIGN_RIGHT_MID, -10, 0);
    lv_obj_set_style_radius(u.pill, 15, 0);
    lv_obj_set_style_border_width(u.pill, 2, 0);
    lv_obj_clear_flag(u.pill, LV_OBJ_FLAG_CLICKABLE);
    u.pillTxt = mkLabel(u.pill, &font_bc17, C_SUB, "");
    lv_obj_center(u.pillTxt);
    // amount row: [-] 1.5 ml [+] between the name and the pill
    u.minus = mkStepBtn(u.box, 128, "-", i * 10 + 0);
    u.val = mkLabel(u.box, &font_bc17, C_TEXT, "");
    lv_obj_set_width(u.val, 58); lv_obj_set_style_text_align(u.val, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(u.val, 164, (ROW_H - 20) / 2);
    u.plus = mkStepBtn(u.box, 224, "+", i * 10 + 1);
    // tick box row: a tap area over the left side with the box in it
    u.chk = lv_obj_create(u.box);
    lv_obj_remove_style_all(u.chk);
    lv_obj_set_size(u.chk, 200, ROW_H); lv_obj_set_pos(u.chk, 0, 0);
    lv_obj_add_flag(u.chk, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(u.chk, chkEvt, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    u.chkBox = lv_obj_create(u.chk);
    lv_obj_remove_style_all(u.chkBox);
    lv_obj_set_size(u.chkBox, 26, 26); lv_obj_set_pos(u.chkBox, 14, (ROW_H - 26) / 2);
    lv_obj_set_style_radius(u.chkBox, 6, 0);
    lv_obj_set_style_border_width(u.chkBox, 2, 0);
    lv_obj_set_style_border_color(u.chkBox, C_OK, 0);
    lv_obj_set_style_bg_color(u.chkBox, C_OK, 0);
    lv_obj_clear_flag(u.chkBox, LV_OBJ_FLAG_CLICKABLE);
    u.chkMark = mkLabel(u.chkBox, &lv_font_montserrat_16, HEX(0x0B1012), LV_SYMBOL_OK);   // built-in LVGL symbol font has the tick
    lv_obj_center(u.chkMark);
    for (lv_obj_t* o : {u.minus, u.plus, u.val, u.chk}) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(u.box, LV_OBJ_FLAG_HIDDEN);
  }
  actMsg = mkLabel(parent, &font_bc17, C_LBL, "");
  lv_obj_set_width(actMsg, ROW_W);
  lv_label_set_long_mode(actMsg, LV_LABEL_LONG_WRAP);
  lv_obj_set_pos(actMsg, ROW_X, ROW_Y0 + 2 * (ROW_H + ROW_GAP));
}
static void showScreen(int sc);

static void snap(int p) {
  if (!s_buf[p] || !s_pages) return;
  uint32_t sz = lv_snapshot_buf_size_needed(s_pages[p], LV_IMG_CF_TRUE_COLOR_ALPHA);
  if (lv_snapshot_take_to_buf(s_pages[p], LV_IMG_CF_TRUE_COLOR_ALPHA, &s_dsc[p], s_buf[p], sz) == LV_RES_OK) {
    lv_img_cache_invalidate_src(&s_dsc[p]);
    lv_img_set_src(s_img[p], &s_dsc[p]);
    lv_obj_invalidate(s_img[p]);
  }
}

// ---- touch -----------------------------------------------------------------
static void backdropEvt(lv_event_t*) { closeFull(); }
static void pressEvt(lv_event_t*) { s_swiped = false; }
// Swiping no longer changes screen (the screen buttons do). A swipe still counts as "not a tap", so a
// finger dragged across a dial doesn't open it.
static void gestureEvt(lv_event_t*) { s_swiped = true; }
static void openFull(int p);
static void tapEvt(lv_event_t*) {
  if (s_swiped || s_open >= 0) return;               // the finger was swiping, not tapping
  // Only the round dial itself opens: find the visible dial whose circle holds the tap (the dial images
  // are square, so their corners - and where neighbouring squares overlap - don't count).
  lv_point_t pt; lv_indev_get_point(lv_indev_get_act(), &pt);
  int r = PAGE / 2 * s_zoom / 256;
  for (int p = 0; p < s_count; p++) {
    if (!s_img[p] || !shown(p)) continue;
    lv_area_t a; lv_obj_get_coords(s_img[p], &a);
    int dx = pt.x - (a.x1 + a.x2) / 2, dy = pt.y - (a.y1 + a.y2) / 2;
    if (dx * dx + dy * dy <= r * r) { openFull(p); return; }
  }
}
static void navEvt(lv_event_t* e) {
  if (s_open >= 0) return;
  int dir = (int)(intptr_t)lv_event_get_user_data(e);
  int to = s_screen + dir;
  if (to < 0 || to >= totalScreens()) return;
  showScreen(to);
}
static void openFull(int p);
static void fdBtnEvt(lv_event_t*) { if (s_open < 0 && s_pages && PG_FEED < s_count) openFull(PG_FEED); }
static void sysBtnEvt(lv_event_t*) {
  if (s_open < 0 && s_pages && PG_SYS_ < s_count) { openFull(PG_SYS_); if (fwUpdateAvailable()) wnSetView(true); }
}
static void pillEvt(lv_event_t*) {
  if (s_pillMaint && s_open < 0 && s_pages && PG_SYS_ < s_count) { openFull(PG_SYS_); mtSetView(true); return; }
  if (s_alertScreen >= 0 && s_alertScreen != s_screen && s_open < 0) showScreen(s_alertScreen);
}

// Alerts as the Pro shows them: Coral feeding hides the alerts it causes on purpose and adds its own
const std::vector<Alert>& proAlerts(const std::vector<Alert>& in, Level& overall) {
  static std::vector<Alert> v;
  RoutineStatus r = routineStatus();
  bool rt = r.active || r.starting, notes = controlsHasNotes();
  if (!rt && !notes) return in;
  v = in;
  if (rt) routinesFilterAlerts(v);
  if (notes) controlsAddNotes(v);
  Level o = Level::Ok;
  for (const Alert& a : v) if (a.level > o) o = a.level;
  overall = o;
  return v;
}

lv_obj_t* proShellInit(lv_obj_t* scr) {
  routinesStart();                                   // resumes a routine that was running before a restart
  controlsStart();                                   // and manual doses that were waiting
  lv_obj_set_style_bg_color(scr, C_BG, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* t1 = mkLabel(scr, &font_bc24, C_TEXT, "REEF WATCH");
  lv_obj_set_pos(t1, 14, 3);
  lv_obj_t* t2 = mkLabel(scr, &font_bc24, C_PRO, "PRO");
  lv_obj_align_to(t2, t1, LV_ALIGN_OUT_RIGHT_MID, 6, 0);
  hdrTime = mkLabel(scr, &font_bc17, C_LBL, "");
  lv_obj_align_to(hdrTime, t2, LV_ALIGN_OUT_RIGHT_BOTTOM, 12, -2);


  grid = lv_obj_create(scr);
  lv_obj_remove_style_all(grid);
  lv_obj_set_size(grid, PRO_W, PRO_H);
  lv_obj_set_pos(grid, 0, 0);
  lv_obj_clear_flag(grid, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(grid, LV_OBJ_FLAG_CLICKABLE);              // a drag on empty space is ignored too
  lv_obj_clear_flag(grid, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(grid, gestureEvt, LV_EVENT_GESTURE, nullptr);
  lv_obj_add_event_cb(grid, pressEvt, LV_EVENT_PRESSED, nullptr);

  // status banner (on top of the grid so it can be tapped)
  pill = lv_obj_create(scr);
  lv_obj_remove_style_all(pill);
  lv_obj_set_size(pill, LV_SIZE_CONTENT, 22);
  lv_obj_set_style_pad_hor(pill, 12, 0);
  lv_obj_set_style_radius(pill, 11, 0);
  lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(pill, 1, 0);
  lv_obj_set_flex_flow(pill, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(pill, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(pill, 7, 0);
  lv_obj_align(pill, LV_ALIGN_TOP_MID, 40, 4);
  lv_obj_clear_flag(pill, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(pill, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(pill, 10);
  lv_obj_add_event_cb(pill, pillEvt, LV_EVENT_CLICKED, nullptr);
  pillDot = lv_obj_create(pill);
  lv_obj_remove_style_all(pillDot);
  lv_obj_set_size(pillDot, 8, 8);
  lv_obj_set_style_radius(pillDot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(pillDot, LV_OPA_COVER, 0);
  lv_obj_add_flag(pillDot, LV_OBJ_FLAG_HIDDEN);              // no dot: the colour says it
  pillTxt = mkLabel(pill, &font_bc17, C_OK, "STARTING");
  lv_obj_set_style_text_letter_space(pillTxt, 2, 0);
  lv_label_set_long_mode(pillTxt, LV_LABEL_LONG_DOT);    // too long for the space: ends in "..."

  // SYSTEM button, top right (the System dial left the grid): device count, tap for the System view
  sysBtn = lv_obj_create(scr);
  lv_obj_remove_style_all(sysBtn);
  lv_obj_set_size(sysBtn, LV_SIZE_CONTENT, 24);
  lv_obj_set_style_pad_left(sysBtn, 12, 0); lv_obj_set_style_pad_right(sysBtn, 9, 0);
  lv_obj_set_style_radius(sysBtn, 12, 0);
  lv_obj_set_style_border_width(sysBtn, 2, 0); lv_obj_set_style_border_color(sysBtn, C_PRO, 0);
  lv_obj_set_style_bg_color(sysBtn, HEX(0x2A3038), LV_STATE_PRESSED); lv_obj_set_style_bg_opa(sysBtn, LV_OPA_COVER, LV_STATE_PRESSED);
  lv_obj_set_flex_flow(sysBtn, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(sysBtn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(sysBtn, 6, 0);
  lv_obj_align(sysBtn, LV_ALIGN_TOP_RIGHT, -8, 3);
  lv_obj_clear_flag(sysBtn, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(sysBtn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(sysBtn, 8);
  lv_obj_add_event_cb(sysBtn, sysBtnEvt, LV_EVENT_CLICKED, nullptr);
  hdrDev = mkLabel(sysBtn, &font_bc17, C_SUB, "SYSTEM");
  lv_label_set_recolor(hdrDev, true);                    // "UPDATE" in green when there is new firmware
  sysArrow = mkLabel(sysBtn, &font_bc17, C_PRO, ">");
  fdBuild(scr);

  // screen dots along the bottom
  for (int i = 0; i < MAXS; i++) {
    dotsUi[i] = lv_obj_create(scr);
    lv_obj_remove_style_all(dotsUi[i]);
    lv_obj_set_size(dotsUi[i], 8, 8);
    lv_obj_set_style_radius(dotsUi[i], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dotsUi[i], LV_OPA_COVER, 0);
    lv_obj_clear_flag(dotsUi[i], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(dotsUi[i], LV_OBJ_FLAG_HIDDEN);
  }

  almLbl = mkLabel(scr, &font_bc17, C_ALARM, "");
  lv_obj_set_style_text_letter_space(almLbl, 2, 0);
  lv_obj_align(almLbl, LV_ALIGN_BOTTOM_MID, 0, -20);
  lv_obj_add_flag(almLbl, LV_OBJ_FLAG_HIDDEN);

  // screen buttons: round, at the left and right edges between the two rows of dials, in the gap the
  // round dials leave there (48 px, clear of the dials' circles; created after the dial grid so they take the tap)
  for (int i = 0; i < 2; i++) {
    lv_obj_t* b = lv_obj_create(scr);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, 48, 48);
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(b, HEX(0x1B1F25), 0); lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, HEX(0x2A3038), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b, 2, 0); lv_obj_set_style_border_color(b, C_PRO, 0);
    lv_obj_align(b, i ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, i ? -6 : 6, HDR / 2 - 5);   // y 250: centred between the two rows of dials
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(b, 8);
    lv_obj_add_event_cb(b, navEvt, LV_EVENT_CLICKED, (void*)(intptr_t)(i ? 1 : -1));
    static lv_point_t chev[2][3] = {{{29, 13}, {18, 24}, {29, 35}}, {{19, 13}, {30, 24}, {19, 35}}};   // < and >
    lv_obj_t* l = lv_line_create(b);
    lv_line_set_points(l, chev[i], 3);
    lv_obj_set_style_line_width(l, 4, 0); lv_obj_set_style_line_rounded(l, true, 0);
    lv_obj_set_style_line_color(l, C_PRO, 0);
    lv_obj_set_pos(l, 0, 0);
    navBtn[i] = b;
  }

  // full-size view: dark backdrop over everything, live page on the left, info on the right
  backdrop = lv_obj_create(scr);
  lv_obj_remove_style_all(backdrop);
  lv_obj_set_size(backdrop, PRO_W, PRO_H);
  lv_obj_set_style_bg_color(backdrop, C_BG, 0);
  lv_obj_set_style_bg_opa(backdrop, LV_OPA_COVER, 0);
  lv_obj_add_flag(backdrop, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(backdrop, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(backdrop, backdropEvt, LV_EVENT_CLICKED, nullptr);
  fvTitle = mkLabel(backdrop, &font_bc24, C_TEXT, "");
  lv_obj_set_pos(fvTitle, 420, 24);
  lv_obj_set_width(fvTitle, 196); lv_label_set_long_mode(fvTitle, LV_LABEL_LONG_DOT);   // never runs under the buttons
  fvNote = mkLabel(backdrop, &font_bc17, C_LBL, "");
  lv_obj_set_pos(fvNote, ROW_X, 448);
  buildActions(backdrop);
  evBox = lv_obj_create(backdrop);
  lv_obj_remove_style_all(evBox);
  lv_obj_set_size(evBox, ROW_W, 372); lv_obj_set_pos(evBox, ROW_X, ROW_Y0);
  lv_obj_set_flex_flow(evBox, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scroll_dir(evBox, LV_DIR_VER);
  lv_obj_add_flag(evBox, LV_OBJ_FLAG_HIDDEN);
  grBuild(backdrop);
  evBtn = lv_obj_create(backdrop);
  lv_obj_remove_style_all(evBtn);
  lv_obj_set_size(evBtn, 104, 30); lv_obj_set_pos(evBtn, 620, 22);
  lv_obj_set_style_radius(evBtn, 15, 0);
  lv_obj_set_style_border_width(evBtn, 2, 0); lv_obj_set_style_border_color(evBtn, HEX(0x5B8CFF), 0);
  lv_obj_add_flag(evBtn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(evBtn, evBtnEvt, LV_EVENT_CLICKED, nullptr);
  evBtnTxt = mkLabel(evBtn, &font_bc17, HEX(0x5B8CFF), "Event log"); lv_obj_center(evBtnTxt);
  lv_obj_add_flag(evBtn, LV_OBJ_FLAG_HIDDEN);
  wnBtn = lv_obj_create(backdrop);                  // What's new, green, left of Log (System view, update waiting)
  lv_obj_remove_style_all(wnBtn);
  lv_obj_set_size(wnBtn, 104, 30); lv_obj_set_pos(wnBtn, 546, 22);
  lv_obj_set_style_radius(wnBtn, 15, 0);
  lv_obj_set_style_border_width(wnBtn, 2, 0); lv_obj_set_style_border_color(wnBtn, C_OK, 0);
  lv_obj_add_flag(wnBtn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(wnBtn, wnBtnEvt, LV_EVENT_CLICKED, nullptr);
  { lv_obj_t* t = mkLabel(wnBtn, &font_bc17, C_OK, "What's new"); lv_obj_center(t); }
  lv_obj_add_flag(wnBtn, LV_OBJ_FLAG_HIDDEN);
  wnBox = lv_obj_create(backdrop);                  // notes under the Update firmware row, scrolls
  lv_obj_remove_style_all(wnBox);
  lv_obj_set_size(wnBox, ROW_W, 372 - (ROW_H + ROW_GAP)); lv_obj_set_pos(wnBox, ROW_X, ROW_Y0 + ROW_H + ROW_GAP);
  lv_obj_set_style_bg_color(wnBox, HEX(0x161B1F), 0); lv_obj_set_style_bg_opa(wnBox, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(wnBox, 8, 0); lv_obj_set_style_pad_all(wnBox, 12, 0);
  lv_obj_set_scroll_dir(wnBox, LV_DIR_VER);
  wnLbl = mkLabel(wnBox, &font_bc17, C_SUB, "");
  lv_label_set_recolor(wnLbl, true);
  lv_obj_set_width(wnLbl, ROW_W - 24); lv_label_set_long_mode(wnLbl, LV_LABEL_LONG_WRAP);
  lv_obj_add_flag(wnBox, LV_OBJ_FLAG_HIDDEN);
  schBuild(backdrop);
  mtBuild(backdrop);
  refBtn = lv_obj_create(backdrop);                 // left of Graph, in amber like the other refill buttons
  lv_obj_remove_style_all(refBtn);
  lv_obj_set_size(refBtn, 88, 30); lv_obj_set_pos(refBtn, 520, 22);
  lv_obj_set_style_radius(refBtn, 15, 0);
  lv_obj_set_style_border_width(refBtn, 2, 0); lv_obj_set_style_border_color(refBtn, C_WARN, 0);
  lv_obj_add_flag(refBtn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(refBtn, refBtnEvt, LV_EVENT_CLICKED, nullptr);
  { lv_obj_t* t = mkLabel(refBtn, &font_bc17, C_WARN, "Refill"); lv_obj_center(t); }
  lv_obj_add_flag(refBtn, LV_OBJ_FLAG_HIDDEN);
  fvClose = mkLabel(backdrop, &font_bc24, C_SUB, "X");
  lv_obj_align(fvClose, LV_ALIGN_TOP_RIGHT, -24, 20);
  lv_obj_add_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
  return grid;
}

static void placeDots() {
  int tot = totalScreens();
  for (int i = 0; i < MAXS; i++) {
    bool on = tot > 1 && i < tot;
    if (!on) { lv_obj_add_flag(dotsUi[i], LV_OBJ_FLAG_HIDDEN); continue; }
    lv_obj_clear_flag(dotsUi[i], LV_OBJ_FLAG_HIDDEN);
    bool alm = s_almOn && i == s_screens;                // the Alarms screen's dot is always red
    int sz = alm && i == s_screen ? 10 : 8;
    lv_obj_set_size(dotsUi[i], sz, sz);
    lv_obj_align(dotsUi[i], LV_ALIGN_BOTTOM_MID, (i * 2 - (tot - 1)) * 9, -4 + (8 - sz) / 2);
    lv_obj_set_style_bg_color(dotsUi[i], alm ? C_ALARM : i == s_screen ? C_TEXT : C_DOT, 0);
  }
  // screen buttons: only with more than one screen; the one with nowhere to go is dimmed and does nothing
  for (int i = 0; i < 2; i++) {
    if (!navBtn[i]) continue;
    if (tot < 2) { lv_obj_add_flag(navBtn[i], LV_OBJ_FLAG_HIDDEN); continue; }
    lv_obj_clear_flag(navBtn[i], LV_OBJ_FLAG_HIDDEN);
    bool can = i ? s_screen < tot - 1 : s_screen > 0;
    lv_obj_set_style_opa(navBtn[i], can ? LV_OPA_COVER : LV_OPA_30, 0);
    if (can) lv_obj_add_flag(navBtn[i], LV_OBJ_FLAG_CLICKABLE); else lv_obj_clear_flag(navBtn[i], LV_OBJ_FLAG_CLICKABLE);
  }
}

static void showScreen(int sc) {
  s_screen = constrain(sc, 0, totalScreens() - 1);
  bool alm = onAlarms();
  int cw = PRO_W / PRO_COLS, ch = (PRO_H - HDR - 10) / PRO_ROWS;
  for (int p = 0; p < s_count; p++) {
    if (!s_img[p]) continue;
    if (!shown(p)) { lv_obj_add_flag(s_img[p], LV_OBJ_FLAG_HIDDEN); continue; }
    int x = s_hx[p], y = s_hy[p];
    if (alm) {                                          // 1-3 dials: one centred row; 4-6: two rows
      int k = 0; while (k < s_nAlm && s_almPg[k] != p) k++;
      int top = s_nAlm <= PRO_COLS ? s_nAlm : PRO_COLS, row = k < top ? 0 : 1, inRow = row ? s_nAlm - top : top, col = row ? k - top : k;
      int cx = PRO_W / 2 + (2 * col - (inRow - 1)) * cw / 2;
      int cy = s_nAlm <= PRO_COLS ? HDR + (PRO_H - HDR - 10) / 2 : HDR + row * ch + ch / 2;
      x = cx - PAGE / 2; y = cy - PAGE / 2;
    }
    lv_obj_set_pos(s_img[p], x, y);
    lv_obj_clear_flag(s_img[p], LV_OBJ_FLAG_HIDDEN); snap(p);
  }
  if (almLbl) { if (alm) lv_obj_clear_flag(almLbl, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(almLbl, LV_OBJ_FLAG_HIDDEN); }
  placeDots();
}

void proLayout(lv_obj_t* const* pages, int count, uint32_t mask) {
  s_pages = pages; s_count = min(count, MAXP);
  for (int p = 0; p < MAXP; p++) s_scr[p] = -1;
  // screen 1 list first, then screen 2; a screen that overflows spills onto the next one
  int sc = 0, slot = 0, slotOf[MAXP];
  auto place = [&](const uint8_t* list, int n, int startScreen) {
    if (sc < startScreen) { sc = startScreen; slot = 0; }
    for (int i = 0; i < n; i++) {
      int p = list[i];
      if (p >= s_count || !((mask >> p) & 1)) continue;
      if (slot >= PER_SCREEN) { sc++; slot = 0; }
      s_scr[p] = sc; slotOf[p] = slot++;
    }
  };
  place(ORDER1, sizeof ORDER1, 0);
  bool any1 = false; for (uint8_t p : ORDER1) if (p < s_count && s_scr[p] >= 0) any1 = true;
  // screen 2 list starts a new screen, unless screen 1 already spilled over (then it fills up the spill screen)
  place(ORDER2, sizeof ORDER2, (any1 && sc == 0) ? 1 : sc);
  s_screens = max(1, sc + 1);

  int perScr[MAXS] = {0};
  for (int p = 0; p < s_count; p++) if (s_scr[p] >= 0 && s_scr[p] < MAXS) perScr[s_scr[p]]++;
  int cw = PRO_W / PRO_COLS, ch = (PRO_H - HDR - 10) / PRO_ROWS;
  int d = min(min(cw, ch) - 2, PAGE);
  s_zoom = (uint16_t)(d * 256 / PAGE);
  for (int p = 0; p < s_count; p++) {
    if (p != s_open) lv_obj_set_pos(pages[p], PARK_X, 0);
    // the feeder has no place in the grid (it has its button in the top bar), but its dial comes up on the
    // Alarms screen when the feeder raises an alarm
    bool almOnly = s_scr[p] < 0 && p == PG_FEED && ((mask >> p) & 1);
    if (s_scr[p] < 0 && !almOnly) { if (s_img[p]) lv_obj_add_flag(s_img[p], LV_OBJ_FLAG_HIDDEN); continue; }
    if (!s_img[p]) {
      s_buf[p] = (uint8_t*)ps_malloc(PAGE * PAGE * LV_IMG_PX_SIZE_ALPHA_BYTE);
      s_img[p] = lv_img_create(grid);
      lv_img_set_pivot(s_img[p], PAGE / 2, PAGE / 2);
      lv_img_set_antialias(s_img[p], true);
      lv_obj_add_flag(s_img[p], LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_flag(s_img[p], LV_OBJ_FLAG_GESTURE_BUBBLE);
      lv_obj_add_flag(s_img[p], LV_OBJ_FLAG_EVENT_BUBBLE);
      lv_obj_add_event_cb(s_img[p], tapEvt, LV_EVENT_CLICKED, (void*)(intptr_t)p);
    }
    if (almOnly) { lv_obj_set_size(s_img[p], PAGE, PAGE); lv_img_set_zoom(s_img[p], s_zoom); lv_obj_add_flag(s_img[p], LV_OBJ_FLAG_HIDDEN); continue; }
    // a short row (e.g. five dials: three on top, two below) is centred; three or fewer sit mid-screen
    int k = slotOf[p], n = perScr[s_scr[p]];
    int row = k / PRO_COLS, col = k % PRO_COLS, inRow = min(PRO_COLS, n - row * PRO_COLS);
    int cx = PRO_W / 2 + (2 * col - (inRow - 1)) * cw / 2;
    int cy = n <= PRO_COLS ? HDR + (PRO_H - HDR - 10) / 2 : HDR + row * ch + ch / 2;
    lv_obj_set_size(s_img[p], PAGE, PAGE);
    s_hx[p] = cx - PAGE / 2; s_hy[p] = cy - PAGE / 2;
    lv_obj_set_pos(s_img[p], s_hx[p], s_hy[p]);
    lv_img_set_zoom(s_img[p], s_zoom);
  }
  showScreen(s_screen);
}

// ---- Feeder schedule view: days and up to 4 feeds; nothing is sent until Save is held ------------------
static lv_obj_t* schMkBtn(lv_obj_t* par, int x, int y, int w, int h, const char* txt, lv_color_t c, lv_event_cb_t cb, int ud) {
  lv_obj_t* b = lv_obj_create(par);
  lv_obj_remove_style_all(b);
  lv_obj_set_size(b, w, h); lv_obj_set_pos(b, x, y);
  lv_obj_set_style_radius(b, h / 2, 0);
  lv_obj_set_style_border_width(b, 2, 0); lv_obj_set_style_border_color(b, c, 0);
  lv_obj_set_style_bg_color(b, HEX(0x2A3038), LV_STATE_PRESSED); lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_PRESSED);
  lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* l = mkLabel(b, &font_bc17, c, txt); lv_obj_center(l);
  lv_obj_add_event_cb(b, cb, LV_EVENT_ALL, (void*)(intptr_t)ud);   // after the label: adding a child sends an event
  return b;
}
static void schBtnCol(lv_obj_t* b, lv_color_t c, bool fill) {
  lv_obj_set_style_border_color(b, c, 0);
  lv_obj_set_style_bg_color(b, lv_color_mix(c, HEX(0x0E1013), 60), 0);
  lv_obj_set_style_bg_opa(b, fill ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
  lv_obj_set_style_text_color(lv_obj_get_child(b, 0), c, 0);
}
static void schDraw() {
  for (int d = 0; d < 7; d++) schBtnCol(schDay[d], (s_schDays >> d) & 1 ? C_OK : C_DOT, (s_schDays >> d) & 1);
  for (int i = 0; i < 4; i++) {
    if (i < s_schN) {
      lv_obj_clear_flag(schRow[i], LV_OBJ_FLAG_HIDDEN);
      char b[8]; snprintf(b, sizeof b, "%02d:%02d", s_schMin[i] / 60, s_schMin[i] % 60);
      setTxt(schTime[i], b);
      setTxt(lv_obj_get_child(schTurn[i], 0), String(s_schTurns[i]) + (s_schTurns[i] == 1 ? " turn" : " turns"));
    } else lv_obj_add_flag(schRow[i], LV_OBJ_FLAG_HIDDEN);
  }
  int y = 46 + s_schN * 62 + 4;
  lv_obj_set_y(schAdd, y); lv_obj_set_y(schSave, y);
  lv_obj_set_y(schWarn, y + 50);
  schBtnCol(schAdd, s_schN < 4 ? C_OK : C_DOT, false);
  schBtnCol(schSave, s_schN > 0 ? C_OK : C_DOT, true);
}
static void schSetView(bool on) {
  s_schView = on && s_lastState;
  if (s_schView) {
    const FeederState& f = s_lastState->feeder;
    s_schN = f.nFeeds; s_schDays = f.days;
    for (int i = 0; i < 4; i++) { s_schMin[i] = i < f.nFeeds ? f.feedMin[i] : 720; s_schTurns[i] = i < f.nFeeds ? constrain((int)f.feedTurns[i], 1, 2) : 1; }
    if (!s_schN) { s_schN = 1; s_schMin[0] = 720; s_schTurns[0] = 1; }
    schDraw(); setTxt(lv_obj_get_child(schSave, 0), "Save \xC2\xB7 hold 2 s");
    lv_obj_clear_flag(schBox, LV_OBJ_FLAG_HIDDEN); setTxt(actMsg, "");
    setTxt(fvNote, "- / + moves a feed 15 min \xC2\xB7 tap turns for 1 or 2");
  } else {
    lv_obj_add_flag(schBox, LV_OBJ_FLAG_HIDDEN);
    setTxt(fvNote, "Hold a button to confirm \xC2\xB7 tap outside to go back");
  }
  setTxt(fvTitle, s_schView ? "SCHEDULE" : "FEEDER");
  setTxt(evBtnTxt, s_schView ? "Back" : "Schedule");
  refreshRows();
}
static void schDayEvt(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  int d = (int)(intptr_t)lv_event_get_user_data(e);
  s_schDays ^= 1 << d; schDraw();
}
static void schRowEvt(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  int v = (int)(intptr_t)lv_event_get_user_data(e), i = v / 10, k = v % 10;
  if (i >= s_schN) return;
  if (k == 0) s_schMin[i] = (s_schMin[i] + 1440 - 15) % 1440;
  else if (k == 1) s_schMin[i] = (s_schMin[i] + 15) % 1440;
  else if (k == 2) s_schTurns[i] = s_schTurns[i] % 2 + 1;           // the feeder takes 1 or 2 turns a feed
  else if (k == 3 && s_schN > 1) {
    for (int j = i; j < s_schN - 1; j++) { s_schMin[j] = s_schMin[j + 1]; s_schTurns[j] = s_schTurns[j + 1]; }
    s_schN--;
  }
  schDraw();
}
static void schAddEvt(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || s_schN >= 4) return;
  int last = s_schN ? s_schMin[s_schN - 1] : 720;
  s_schMin[s_schN] = min(last + 120, 1425); s_schTurns[s_schN] = 1; s_schN++;
  schDraw();
}
static void schSaveEvt(lv_event_t* e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (!schSave || (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING && code != LV_EVENT_RELEASED && code != LV_EVENT_PRESS_LOST)) return;
  lv_obj_t* l = lv_obj_get_child(schSave, 0);
  if (code == LV_EVENT_PRESSED) { s_schHold = millis(); s_schFired = false; setTxt(l, "Keep holding..."); }
  else if (code == LV_EVENT_PRESSING && !s_schFired && millis() - s_schHold >= 2000) {
    s_schFired = true;
    if (feederSchedule(s_schN, s_schMin, s_schTurns, s_schDays)) {
      evLog(EV_COMMAND, "Autofeeder", "Schedule saved", 1);
      schSetView(false); setTxt(fvNote, "Saving the schedule to the feeder...");
    } else setTxt(l, "Not sent: " + feederLastError());
  } else if ((code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) && !s_schFired) setTxt(l, "Save \xC2\xB7 hold 2 s");
}
static void schBuild(lv_obj_t* par) {
  schBox = lv_obj_create(par);
  lv_obj_remove_style_all(schBox);
  lv_obj_set_size(schBox, ROW_W, 378); lv_obj_set_pos(schBox, ROW_X, ROW_Y0);
  lv_obj_clear_flag(schBox, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(schBox, LV_OBJ_FLAG_CLICKABLE);              // a tap between the buttons doesn't close the view
  static const char* DL[7] = {"M", "T", "W", "T", "F", "S", "S"};
  for (int d = 0; d < 7; d++) schDay[d] = schMkBtn(schBox, d * 50, 0, 42, 38, DL[d], C_OK, schDayEvt, d);
  for (int i = 0; i < 4; i++) {
    schRow[i] = lv_obj_create(schBox);
    lv_obj_remove_style_all(schRow[i]);
    lv_obj_set_size(schRow[i], ROW_W, ROW_H); lv_obj_set_pos(schRow[i], 0, 46 + i * 62);
    lv_obj_set_style_radius(schRow[i], 8, 0);
    lv_obj_set_style_bg_color(schRow[i], HEX(0x1B2124), 0); lv_obj_set_style_bg_opa(schRow[i], LV_OPA_COVER, 0);
    lv_obj_clear_flag(schRow[i], LV_OBJ_FLAG_SCROLLABLE);
    schMkBtn(schRow[i], 10, 11, 32, 32, "-", C_SUB, schRowEvt, i * 10 + 0);
    schTime[i] = mkLabel(schRow[i], &font_bc24, C_TEXT, "12:00"); lv_obj_align(schTime[i], LV_ALIGN_LEFT_MID, 60, 0);
    schMkBtn(schRow[i], 130, 11, 32, 32, "+", C_SUB, schRowEvt, i * 10 + 1);
    schTurn[i] = schMkBtn(schRow[i], 174, 11, 90, 32, "1 turn", C_OK, schRowEvt, i * 10 + 2);
    schMkBtn(schRow[i], 272, 11, 68, 32, "Remove", C_ALARM, schRowEvt, i * 10 + 3);
  }
  schAdd = schMkBtn(schBox, 0, 0, 170, 40, "+ Add feed", C_OK, schAddEvt, 0);
  schSave = schMkBtn(schBox, 180, 0, 170, 40, "Save \xC2\xB7 hold 2 s", C_OK, schSaveEvt, 0);
  schWarn = mkLabel(schBox, &font_bc17, C_WARN, "Warning: saving resets food level to 100%");
  lv_obj_set_x(schWarn, 0);
  lv_obj_add_flag(schBox, LV_OBJ_FLAG_HIDDEN);
}

// ---- FEEDER button in the top bar (only when a feeder is set up) -----------------------------------------
static lv_obj_t* fdIcoPart[3];
static void fdBtnEvt(lv_event_t*);
static void fdBuild(lv_obj_t* scr) {
  fdBtn = lv_obj_create(scr);
  lv_obj_remove_style_all(fdBtn);
  lv_obj_set_size(fdBtn, LV_SIZE_CONTENT, 24);
  lv_obj_set_style_pad_left(fdBtn, 9, 0); lv_obj_set_style_pad_right(fdBtn, 9, 0);
  lv_obj_set_style_radius(fdBtn, 12, 0);
  lv_obj_set_style_border_width(fdBtn, 2, 0); lv_obj_set_style_border_color(fdBtn, C_OK, 0);
  lv_obj_set_style_bg_color(fdBtn, HEX(0x2A3038), LV_STATE_PRESSED); lv_obj_set_style_bg_opa(fdBtn, LV_OPA_COVER, LV_STATE_PRESSED);
  lv_obj_set_flex_flow(fdBtn, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(fdBtn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(fdBtn, 6, 0);
  lv_obj_clear_flag(fdBtn, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(fdBtn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(fdBtn, 8);
  lv_obj_add_event_cb(fdBtn, fdBtnEvt, LV_EVENT_CLICKED, nullptr);
  fdIco = lv_obj_create(fdBtn);                                 // small feeder: hopper, drum, a grain
  lv_obj_remove_style_all(fdIco); lv_obj_set_size(fdIco, 13, 16); lv_obj_clear_flag(fdIco, LV_OBJ_FLAG_CLICKABLE);
  for (int i = 0; i < 3; i++) { fdIcoPart[i] = lv_obj_create(fdIco); lv_obj_remove_style_all(fdIcoPart[i]); }
  lv_obj_set_size(fdIcoPart[0], 13, 8); lv_obj_set_pos(fdIcoPart[0], 0, 0);
  lv_obj_set_style_radius(fdIcoPart[0], 2, 0); lv_obj_set_style_border_width(fdIcoPart[0], 2, 0);
  lv_obj_set_size(fdIcoPart[1], 6, 6); lv_obj_set_pos(fdIcoPart[1], 3, 8);
  lv_obj_set_style_radius(fdIcoPart[1], LV_RADIUS_CIRCLE, 0); lv_obj_set_style_border_width(fdIcoPart[1], 2, 0);
  lv_obj_set_size(fdIcoPart[2], 2, 2); lv_obj_set_pos(fdIcoPart[2], 5, 14); lv_obj_set_style_bg_opa(fdIcoPart[2], LV_OPA_COVER, 0);
  lv_obj_add_flag(fdIco, LV_OBJ_FLAG_HIDDEN);                 // word and level only
  fdTxt = mkLabel(fdBtn, &font_bc17, C_OK, "FEEDER");
  lv_obj_add_flag(fdBtn, LV_OBJ_FLAG_HIDDEN);
}
static void fdBtnColour(lv_color_t c) {
  lv_obj_set_style_border_color(fdBtn, c, 0); lv_obj_set_style_text_color(fdTxt, c, 0);
  lv_obj_set_style_border_color(fdIcoPart[0], c, 0); lv_obj_set_style_border_color(fdIcoPart[1], c, 0);
  lv_obj_set_style_bg_color(fdIcoPart[2], c, 0);
}

// full-size view: the live page itself, at its own size, on the left of a dark backdrop
static void openFull(int p) {
  if (!s_pages || p < 0 || p >= s_count) return;
  s_open = p;
  controlsSetRefill(false);
  s_evView = false; lv_obj_add_flag(evBox, LV_OBJ_FLAG_HIDDEN);
  s_wnView = false; lv_obj_add_flag(wnBox, LV_OBJ_FLAG_HIDDEN); lv_obj_set_width(evBtn, 104); lv_obj_set_x(evBtn, 620);
  s_mtView = false; s_mtHold = -1; lv_obj_add_flag(mtBox, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(mtDial, LV_OBJ_FLAG_HIDDEN);
  s_schView = false; lv_obj_add_flag(schBox, LV_OBJ_FLAG_HIDDEN);
  s_grView = false; lv_obj_add_flag(grBox, LV_OBJ_FLAG_HIDDEN);
  setTxt(evBtnTxt, p == PG_SYS_ ? "Event log" : "Graph");
  if (p == PG_SYS_ || p == PG_FEED || grMetric(p) != -2) lv_obj_clear_flag(evBtn, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(evBtn, LV_OBJ_FLAG_HIDDEN);
  if (p == PG_FEED) setTxt(evBtnTxt, "Schedule");
  setTxt(fvTitle, upper(PAGE_NAME[p < 15 ? p : 0]));
  s_holdRow = -1;
  refShow();
  refreshRows();
  setTxt(actMsg, "");
  setTxt(fvNote, s_nRows ? "Hold a button to confirm \xC2\xB7 tap outside to go back" : "Nothing to switch here \xC2\xB7 tap to go back");
  sysHdr();
  lv_obj_clear_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(backdrop);
  lv_obj_t* t = s_pages[p];
  lv_obj_set_parent(t, backdrop);
  lv_obj_set_pos(t, 200 - PAGE / 2, HDR + (PRO_H - HDR) / 2 - PAGE / 2);
}
static void closeFull() {
  if (s_open < 0) return;
  lv_obj_t* t = s_pages[s_open];
  lv_obj_set_parent(t, grid);
  lv_obj_set_pos(t, PARK_X, 0);
  lv_obj_add_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
  int p = s_open; s_open = -1;
  controlsSetRefill(false); lv_obj_add_flag(refBtn, LV_OBJ_FLAG_HIDDEN);
  snap(p);
}
void proAttachTap(lv_obj_t* page, int index) { (void)page; (void)index; }
int proOpenPage() { return s_open; }

// For screenshots (manual pictures): show a screen, open a dial, or switch the full-size view's mode.
// Same as the matching taps; nothing is sent to any device. Runs on the UI loop (the web server's).
String proUiCommand(const String& cmd, int arg) {
  displayPoke();                                   // counts as a touch, so the view stays open for the picture
  if (cmd == "close")  { closeFull(); return "closed"; }
  if (cmd == "screen") { closeFull(); showScreen(arg); return "screen " + String(s_screen + 1); }
  if (cmd == "open") {
    if (arg < 0 || arg >= s_count) return "no such page";
    if (s_open >= 0) closeFull();
    openFull(arg); return s_open == arg ? "opened " + String(arg) : String("not shown");
  }
  if (s_open < 0) return "open a dial first";
  if (cmd == "sched")    { if (s_open != PG_FEED) return "feeder only"; schSetView(arg != 0); return "schedule"; }
  if (cmd == "refill")   { if (!s_lastState || !controlsHasRefill(s_open, *s_lastState)) return "no refill here"; refSetView(arg != 0); return "refill"; }
  if (cmd == "events")   { if (s_open != PG_SYS_) return "system only"; evSetView(arg != 0); return "events"; }
  if (cmd == "maint")    { if (s_open != PG_SYS_) return "system only"; mtSetView(arg != 0); return "maintenance"; }
  if (cmd == "whatsnew") { if (s_open != PG_SYS_) return "system only"; wnSetView(arg != 0); return "whats new"; }
  if (cmd == "graph")    { grSetView(arg != 0); refShow(); return "graph"; }
  return "unknown";
}

// The Alarms screen follows the red alerts: on while there is one, holding one dial per page with a red
// alarm (a page hidden in settings is named on the label instead). A new alarm goes straight there.
static void almUpdate(const std::vector<Alert>& alerts) {
  int8_t pg[PRO_COLS * PRO_ROWS]; int n = 0, red = 0; String hidden;
  for (const Alert& a : alerts) {
    if (a.level != Level::Alarm) continue;
    red++;
    int p = a.page;
    bool has = p >= 0 && p < s_count && p < MAXP && s_img[p] && (s_scr[p] >= 0 || p == PG_FEED);
    if (!has) { if (hidden.isEmpty()) hidden = a.text; continue; }
    bool dup = false; for (int i = 0; i < n; i++) if (pg[i] == p) dup = true;
    if (!dup && n < PRO_COLS * PRO_ROWS) pg[n++] = (int8_t)p;
  }
  bool on = red > 0, was = s_almOn;
  if (almLbl) setTxt(almLbl, on ? "ALARMS  \xC2\xB7  " + String(red) + (red == 1 ? " NEEDS YOU" : " NEED YOU")
                                   + (hidden.length() ? "  \xC2\xB7  " + upper(hidden) : String("")) : String(""));
  bool changed = on != was || n != s_nAlm;
  for (int i = 0; !changed && i < n; i++) if (pg[i] != s_almPg[i]) changed = true;
  if (!changed) return;
  bool wasOnAlm = onAlarms();
  s_almOn = on; s_nAlm = n; for (int i = 0; i < n; i++) s_almPg[i] = pg[i];
  if (on && !was)    { if (s_open < 0) showScreen(s_screens); else placeDots(); }   // a new alarm: go there
  else if (!on)      { if (wasOnAlm) showScreen(0); else placeDots(); }           // all clear: back to normal
  else if (wasOnAlm) showScreen(s_screens);                                     // different dials now
  else placeDots();
}

// The banner sits right-aligned next to the FEEDER / SYSTEM buttons (8 px, the same gap as between them).
// When the top bar is short of room only the date steps aside: the time always stays.
static String s_dateFull, s_timeOnly;
static void placePill() {
  lv_obj_update_layout(lv_obj_get_parent(pill));
  auto tw = [](const char* t) { lv_point_t sz; lv_txt_get_size(&sz, t, &font_bc17, 2, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE); return (int)sz.x; };
  int need = tw(lv_label_get_text(pillTxt)) + 24 + 4;               // pill padding 12 + 12
  bool fd = !lv_obj_has_flag(fdBtn, LV_OBJ_FLAG_HIDDEN);
  int sysX = lv_obj_get_x(sysBtn), dateL = lv_obj_get_x(hdrTime);
  int right = sysX - 8;
  if (fd) {
    setTxt(fdTxt, s_fdFull);
    lv_obj_update_layout(fdBtn);
    lv_obj_align_to(fdBtn, sysBtn, LV_ALIGN_OUT_LEFT_MID, -8, 0);
    lv_obj_update_layout(fdBtn);
    right = lv_obj_get_x(fdBtn) - 8;
  }
  if (s_dateFull.length()) {
    bool full = right - (dateL + tw(s_dateFull.c_str()) + 12) >= need;
    setTxt(hdrTime, full ? s_dateFull : s_timeOnly);
  }
  int left = dateL + tw(lv_label_get_text(hdrTime)) + 12;
  int room = max(140, right - left), maxw = room - 24;
  lv_obj_set_style_max_width(pillTxt, maxw, 0);
  lv_obj_update_layout(pill);
  lv_obj_align(pill, LV_ALIGN_TOP_LEFT, max(left, right - (int)lv_obj_get_width(pill)), 4);
}

void proShellUpdate(const ReefState& s, Level overall, const std::vector<Alert>& alerts) {
  controlsGuard(s);                                // put back things that switched off after a network drop
  // A routine running: its countdown is in the System view, so that view comes up when the routine starts
  // and stays until it ends. Another dial can still be opened meanwhile; after a minute without a touch the
  // System view comes back. 15 s after the routine ends, back to the dials as usual.
  {
    static bool wasActive = false;
    static uint32_t endedMs = 0;
    bool active = routineStatus().active;
    bool idle = millis() - displayLastTouchMs() > UI_RETURN_HOME_MS;
    bool inSys = s_open == PG_SYS_ && !s_evView && !s_wnView && !s_grView && !controlsRefill();
    if (active && s_pages && PG_SYS_ < s_count && !fwInstalling() && !webUpdating()) {
      if (!wasActive || (idle && !inSys)) {
        if (s_open >= 0) closeFull();
        openFull(PG_SYS_);
        if (s_wnView) wnSetView(false);              // the routines, not What's new
      }
    } else {
      if (wasActive) endedMs = millis();
      if (s_open >= 0 && idle && (!endedMs || millis() - endedMs > 15000)) closeFull();   // back to the dials after a minute
    }
    wasActive = active;
  }
  // refresh 4 dial images of the screen on show each second
  // while an update downloads or installs the pop-up covers everything: don't redraw the dials behind it
  // (it only loads the memory bus the 7" panel reads its picture from, which makes the picture flicker)
  bool updating = fwInstalling() || webUpdating();
  if (s_pages && s_open < 0 && !updating) for (int done = 0, tries = 0; done < 4 && tries < s_count; tries++) {
    s_rr = (s_rr + 1) % s_count;
    if (s_img[s_rr] && shown(s_rr)) { snap(s_rr); done++; }
  }
  // controls in the full-size view
  s_lastState = &s;
  if (s_open >= 0 && s_holdRow < 0) refreshRows();
  if (s_grView && s_open >= 0) {                  // graph: refresh every 30 s
    if (millis() - s_grFilled > 30000) grFill();
  } else if (s_open == PG_SYS_ && s_mtView) {     // maintenance list: refresh each minute (days left, done)
    if (millis() - s_mtFilled > 60000) mtFill();
  } else if (s_open == PG_SYS_ && s_evView) {     // event list: refresh every 5 s
    if (millis() - s_evFilled > 5000 && lv_obj_get_scroll_y(evBox) < 5) evFillPro();
  } else if (s_open == PG_SYS_ && s_wnView) {     // What's new: leave it once there is nothing to install
    if (!fwUpdateAvailable() && fwInfo().state != FwState::Downloading && fwInfo().state != FwState::Preparing) wnSetView(false);
    else wnFill();
  } else if (s_open == PG_SYS_) {                 // routine progress under the buttons
    { static bool lastUpd = false; static uint32_t lastHdr = 0; bool u = fwUpdateAvailable();
      if (u != lastUpd || millis() - lastHdr > 30000) { lastUpd = u; lastHdr = millis(); sysHdr(); } }   // (also the Maintenance count)
    RoutineStatus r = routineStatus();
    String m = r.active ? (r.test ? String("TEST RUN\n") : String("")) + r.items
                        : (s_nRows <= 4 ? String("The return pump always comes back first; every other item waits its own time after it is running.\nRoutines are edited on the settings page.") : String(""));
    if (r.problem.length()) m = r.problem + "\n" + m;
    setTxt(actMsg, m);
    lv_obj_set_style_text_color(actMsg, r.fault ? C_ALARM : C_LBL, 0);
    lv_obj_set_pos(actMsg, ROW_X, ROW_Y0 + max(s_nRows, 1) * (ROW_H + ROW_GAP) + 4);   // always below the buttons
  } else if (s_open >= 0) setTxt(actMsg, "");
  struct tm tmv;
  if (getLocalTime(&tmv, 0)) {
    char a[8], m[8], b[40]; strftime(a, sizeof a, "%a", &tmv); strftime(m, sizeof m, "%b", &tmv);
    snprintf(b, sizeof b, "%s %d %s \xC2\xB7 %02d:%02d", a, tmv.tm_mday, m, tmv.tm_hour, tmv.tm_min);
    s_dateFull = b;
    snprintf(b, sizeof b, "%02d:%02d", tmv.tm_hour, tmv.tm_min);
    s_timeOnly = b;                                // placePill shows the date too when there is room
  }
  almUpdate(alerts);
  // banner: ALL OK, ATTENTION REQUIRED (red) or WARNING (amber); tap it to go to the alert
  lv_color_t pc = overall == Level::Alarm ? C_ALARM : overall == Level::Warn ? C_WARN : C_OK;
  String pt = "ALL OK";
  s_alertScreen = -1;
  if (!alerts.empty()) {
    const Alert& a = alerts[0];
    // the details are on the alarms screen / the SYSTEM and FEEDER buttons: the banner just says how serious
    pt = overall == Level::Alarm ? "ATTENTION REQUIRED" : "WARNING";
    int pg = (a.page < MAXP) ? a.page : 0;
    bool toAlm = s_almOn && a.level == Level::Alarm;
    s_alertScreen = toAlm ? s_screens : s_scr[pg];
  }
  // nothing wrong but something was switched off from the Pro: say so, so it isn't forgotten
  String offList = controlsOffList(s);
  if (alerts.empty() && offList.length()) { pt = "SWITCHED OFF: " + upper(offList); pc = C_WARN; }
  // nothing else: a maintenance reminder due shows in yellow (tap: the Maintenance list)
  s_pillMaint = alerts.empty() && !offList.length() && maintDueCount() > 0;
  if (s_pillMaint) { pt = "MAINTENANCE DUE"; pc = C_MAINT; }
  setTxt(pillTxt, pt);
  lv_obj_set_style_text_color(pillTxt, pc, 0);
  lv_obj_set_style_bg_color(pillDot, pc, 0);
  lv_obj_set_style_border_color(pill, pc, 0);
  lv_obj_set_style_bg_color(pill, lv_color_mix(pc, C_BG, 40), 0);
  // the other screen's dot turns amber/red while something there needs you
  for (int i = 0; i < s_screens && i < MAXS; i++) {
    Level worst = Level::Ok;
    for (const Alert& a : alerts) if (a.page < MAXP && s_scr[a.page] == i && a.level > worst) worst = a.level;
    lv_color_t dc = i == s_screen ? C_TEXT : C_DOT;
    if (i != s_screen && worst == Level::Warn) dc = C_WARN;
    if (i != s_screen && worst == Level::Alarm) dc = C_ALARM;
    lv_obj_set_style_bg_color(dotsUi[i], dc, 0);
  }
  const DeviceMeta* devs[] = { &s.control, &s.ato, &s.dose, &s.dose2, &s.mat, &s.run, &s.power,
                               &s.led[0], &s.led[1], &s.wave[0], &s.wave[1], &s.feeder };
  int on = 0, nc = 0;
  for (auto* d : devs) if (d->configured) { nc++; if (d->online) on++; }
  // SYSTEM button: ONLINE 10/10 (green), DEVICE OFFLINE 7/10 = devices answering (amber; red when none answer),
  // REEFBEAT OFFLINE 7/10 = devices still on the ReefBeat cloud (amber). A device not answering comes first.
  {
    const char* dot = "  \xC2\xB7  ";
    String st; lv_color_t sc; int n = on;
    if (on < nc)                { st = "DEVICE OFFLINE"; sc = on == 0 ? C_ALARM : C_WARN; }
    else if (s.internet >= 2)   { st = "REEFBEAT OFFLINE"; sc = C_WARN; n = max(0, nc - s.cloudOffCount()); }
    else                        { st = "ONLINE"; sc = C_OK; }
    setTxt(hdrDev, "SYSTEM" + String(dot) + st + dot + String(n) + "/" + String(nc)
                   + (fwUpdateAvailable() ? String(dot) + "#3DDC97 UPDATE FIRMWARE#" : String("")));
    lv_obj_set_style_text_color(hdrDev, sc, 0);
    lv_obj_set_style_text_color(sysArrow, sc, 0);
    lv_obj_set_style_border_color(sysBtn, sc, 0);
  }
  {   // FEEDER button: food left (98%); amber when low, EMPTY (red), OFFLINE (amber)
    const FeederState& f = s.feeder;
    if (!f.configured) lv_obj_add_flag(fdBtn, LV_OBJ_FLAG_HIDDEN);
    else {
      lv_obj_clear_flag(fdBtn, LV_OBJ_FLAG_HIDDEN);
      int st = f.online ? f.levelState : -1;
      String t;
      if (!f.online) t = "OFFLINE";
      else if (st == 2) t = "EMPTY";
      else if (f.levelPct >= 0) t = String((int)f.levelPct) + "%";   // food left; the next feed time is on the feeder dial
      s_fdShort = t;                                     // placePill picks the long or short text
      s_fdFull = t.length() ? "FEEDER  \xC2\xB7  " + t : String("FEEDER");
      fdBtnColour(!f.online || st == 1 ? C_WARN : st == 2 ? C_ALARM : C_OK);
    }
  }
  placePill();
}

// Auto-rotate between dial screens (Seconds per page on the settings page, 20 s by default).
// A touch pauses it for a minute. Something that needs you holds the screen it is on.
void proAutoTick(const std::vector<Alert>& alerts) {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (s_almOn) {          // red alarm: the Alarms screen, no rotation; the buttons still work, back here after a minute
    if (s_open < 0 && now - displayLastTouchMs() >= UI_RETURN_HOME_MS && !onAlarms()) showScreen(s_screens);
    last = now; return;
  }
  if (s_open >= 0 || now - displayLastTouchMs() < UI_RETURN_HOME_MS || s_screens < 2) { last = now; return; }
  Level top = Level::Unknown;
  for (const Alert& a : alerts) if (a.pause && a.page < MAXP && s_scr[a.page] >= 0 && a.level > top) top = a.level;
  bool want[MAXS] = {false}; int nWant = 0;
  if (top != Level::Unknown) {
    for (const Alert& a : alerts) if (a.pause && a.level == top && a.page < MAXP && s_scr[a.page] >= 0 && !want[s_scr[a.page]]) { want[s_scr[a.page]] = true; nWant++; }
  } else if (g_settings.autoRotate) {
    for (int i = 0; i < s_screens; i++) want[i] = true;
    nWant = s_screens;
  } else return;
  uint32_t dwell = (uint32_t)max<int>(3, g_settings.rotateSec) * 1000UL;
  if (!want[s_screen]) { for (int i = 0; i < s_screens; i++) if (want[i]) { showScreen(i); break; } last = now; return; }
  if (nWant > 1 && now - last >= dwell) {
    for (int k = 1; k <= s_screens; k++) { int i = (s_screen + k) % s_screens; if (want[i]) { showScreen(i); break; } }
    last = now;
  }
}

// Updates: the pop-up stays on (on a black screen, see ui.cpp) with the progress, so a stall can be seen.
// (Up to 1.0.41 the backlight went off after a 20 s countdown, to hide the picture breaking up while
// flash is written; with the screen black around the pop-up there is little left to break up.)
void proSetupHook(bool show, const String& l1) { (void)show; (void)l1; }
