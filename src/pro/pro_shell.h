#pragma once
// Reef Watch Pro shell around the Lite's own pages: header bar, grid of round dials
// (the Lite pages, scaled), and a full-size view when a dial is tapped.
#include <lvgl.h>
#include <vector>
#include "reef_data.h"

lv_obj_t* proShellInit(lv_obj_t* scr);                         // header + grid; returns the grid (parent for the pages)
void      proLayout(lv_obj_t* const* pages, int count, uint32_t enabledMask);   // place enabled pages as dials
void      proAttachTap(lv_obj_t* page, int index);             // tap a dial -> full-size view
void      proShellUpdate(const ReefState& s, Level overall, const std::vector<Alert>& alerts);
int       proOpenPage();                                       // page shown full size, or -1
String    proUiCommand(const String& cmd, int arg);            // screenshots: screen / open / close / sched / refill / events / whatsnew / graph
void      proSetupHook(bool show, const String& l1);           // firmware update: notice, then dark screen
void      proAutoTick(const std::vector<Alert>& alerts);         // rotate dial screens / hold on problems
const std::vector<Alert>& proAlerts(const std::vector<Alert>& in, Level& overall);   // Pro view of the alerts
