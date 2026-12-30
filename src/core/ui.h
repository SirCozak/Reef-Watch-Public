#pragma once
#include <Arduino.h>
#include <vector>
#include "reef_data.h"

void uiInit();
void uiUpdate(const ReefState& s, Level overall, const std::vector<Alert>& alerts);
void uiShowSetup(bool show, const String& line1, const String& line2, const String& line3);
void uiGoHome();
void uiShowPage(int page);
int  uiCurrentPage();
void uiAutoTick(const ReefState& s, Level overall, const std::vector<Alert>& alerts);
bool uiOnHome();
extern int uiPreviewMat; extern uint32_t uiPreviewMatUntil;   // preview the ReefMat dial states (drawing only)
extern int uiPreviewAto; extern uint32_t uiPreviewAtoUntil;   // same for the ReefATO+ dial
extern bool uiPreviewMoonlight;   // preview the Lights page moonlight look (from the settings site)
#ifdef REEF_PRO
  #define UI_W 800
  #define UI_H 480
#else
  #define UI_W 240
  #define UI_H 240
#endif
// Render a page into an RGB565 buffer of UI_W*UI_H*2 bytes (for /api/screenshot)
bool uiSnapshot(int page, uint8_t* buf, uint32_t size);
